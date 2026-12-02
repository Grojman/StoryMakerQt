#include "ManuscriptImporter.h"

#include <quazip/quazip.h>
#include <quazip/quazipfile.h>

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStringDecoder>
#include <QXmlStreamReader>

namespace {

const QRegularExpression &chapterHeadingPattern()
{
    static const QRegularExpression pattern(
        QStringLiteral("^\\s*(?:(?:chapter|cap[ií]tulo|chapitre|kapitel|capitolo|part|parte|partie|teil|الفصل)"
                       "\\s+[\\p{L}\\p{N}]+(?:\\s*[:.\\-–—]\\s*.{0,80})?"
                       "|prologue|epilogue|pr[oó]logo|ep[ií]logo|épilogue)\\s*$"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    return pattern;
}

// Text typed as prose, made safe to store as Markdown: anything Markdown
// would read as markup is escaped so it shows up literally.
QString escapeForMarkdown(const QString &text)
{
    QString out;
    out.reserve(text.size() + 8);
    for (int i = 0; i < text.size(); ++i) {
        const QChar c = text.at(i);
        if (c == QLatin1Char('\\') || c == QLatin1Char('*') || c == QLatin1Char('_')
            || c == QLatin1Char('`') || c == QLatin1Char('<') || c == QLatin1Char('[')) {
            out += QLatin1Char('\\');
        }
        out += c;
    }
    // A paragraph that happens to start like a heading, quote or list item.
    static const QRegularExpression blockStart(QStringLiteral("^(\\s*)(#{1,6}\\s|>|[-+]\\s|\\d+[.)]\\s)"));
    const auto match = blockStart.match(out);
    if (match.hasMatch())
        out.insert(match.capturedEnd(1), QLatin1Char('\\'));
    return out;
}

QString decodeText(const QByteArray &bytes)
{
    // Honors a UTF-8/UTF-16 byte-order mark; without one, UTF-8 if the bytes
    // are valid UTF-8, otherwise the Windows/Latin-1 encoding old plain-text
    // manuscripts are usually in.
    if (const auto encoding = QStringConverter::encodingForData(bytes)) {
        QStringDecoder decoder(*encoding);
        return decoder.decode(bytes);
    }
    QStringDecoder utf8(QStringConverter::Utf8);
    const QString text = utf8.decode(bytes);
    return utf8.hasError() ? QString::fromLatin1(bytes) : text;
}

struct ChapterBuilder
{
    QVector<ManuscriptImporter::ImportedChapter> chapters;
    QString title;
    QStringList paragraphs;
    bool started = false;

    void flush()
    {
        if (started || !paragraphs.isEmpty())
            chapters.append({ title, paragraphs.join(QStringLiteral("\n\n")) });
        title.clear();
        paragraphs.clear();
        started = false;
    }

    void startChapter(const QString &newTitle)
    {
        flush();
        title = newTitle.trimmed();
        started = true;
    }

    QVector<ManuscriptImporter::ImportedChapter> finish(const QString &fallbackTitle)
    {
        flush();
        for (auto &chapter : chapters) {
            if (chapter.title.isEmpty())
                chapter.title = fallbackTitle;
        }
        return chapters;
    }
};

// One formatted stretch of text inside a .docx paragraph.
struct Span
{
    QString text;
    bool bold = false;
    bool italic = false;
    bool underline = false;
};

QString markdownFromSpans(QVector<Span> spans)
{
    // Word splits a sentence into runs for reasons unrelated to formatting
    // (spell-check state, revision ids) -- merge neighbours that look the
    // same first, or every other word would get its own "**...**".
    QVector<Span> merged;
    for (const Span &span : spans) {
        if (span.text.isEmpty())
            continue;
        if (!merged.isEmpty() && merged.last().bold == span.bold && merged.last().italic == span.italic
            && merged.last().underline == span.underline) {
            merged.last().text += span.text;
        } else {
            merged.append(span);
        }
    }

    QString out;
    for (const Span &span : merged) {
        QString marker;
        if (span.bold)
            marker += QStringLiteral("**");
        if (span.italic)
            marker += QStringLiteral("*");

        // Emphasis markers must hug the text: "** word**" is not bold.
        int start = 0;
        int end = span.text.size();
        while (start < end && span.text.at(start).isSpace())
            ++start;
        while (end > start && span.text.at(end - 1).isSpace())
            --end;
        if (start == end || (marker.isEmpty() && !span.underline)) {
            out += escapeForMarkdown(span.text);
            continue;
        }

        QString core = escapeForMarkdown(span.text.mid(start, end - start));
        // Qt's Markdown dialect reads _text_ as underline (and *text* as italic).
        if (span.underline)
            core = QLatin1Char('_') + core + QLatin1Char('_');
        out += span.text.left(start) + marker + core + marker + span.text.mid(end);
    }
    return out.trimmed();
}

// True unless the property element switches itself off (<w:b w:val="0"/>).
bool toggleValue(const QXmlStreamReader &xml)
{
    const auto value = xml.attributes().value(QStringLiteral("w:val"));
    return value != QLatin1String("0") && value != QLatin1String("false") && value != QLatin1String("none");
}

// 1-6 for a heading paragraph style ("Heading1", "Ttulo2", "berschrift3",
// "Titre1" -- Word localizes style ids), 1 for "Title", 0 otherwise.
int headingLevelForStyle(const QString &styleId)
{
    if (styleId.compare(QLatin1String("Title"), Qt::CaseInsensitive) == 0)
        return 1;
    static const QRegularExpression pattern(
        QStringLiteral("^(?:heading|t[ií]?tulo|titre|.?berschrift|titolo|kop|rubrik|overskrift)\\s*([1-6])$"),
        QRegularExpression::CaseInsensitiveOption);
    const auto match = pattern.match(styleId);
    return match.hasMatch() ? match.captured(1).toInt() : 0;
}

ManuscriptImporter::Result chaptersFromDocx(const QString &path, const QString &fallbackTitle)
{
    ManuscriptImporter::Result result;

    QuaZip zip(path);
    if (!zip.open(QuaZip::mdUnzip) || !zip.setCurrentFile(QStringLiteral("word/document.xml"))) {
        result.errorMessage = QCoreApplication::translate("ManuscriptImporter", "This file is not a Word document that StoryMaker can read.");
        return result;
    }
    QuaZipFile file(&zip);
    if (!file.open(QIODevice::ReadOnly)) {
        result.errorMessage = QCoreApplication::translate("ManuscriptImporter", "The Word document could not be read.");
        return result;
    }
    const QByteArray documentXml = file.readAll();
    file.close();
    zip.close();

    ChapterBuilder builder;
    QXmlStreamReader xml(documentXml);
    xml.setNamespaceProcessing(false); // element names keep their "w:" prefix

    QVector<Span> spans;
    Span current;
    QString styleId;
    bool inRunProperties = false;
    int skipDepth = 0; // inside deleted (tracked-change) text or a text box

    while (!xml.atEnd()) {
        xml.readNext();
        const auto name = xml.qualifiedName();

        if (xml.isStartElement()) {
            if (name == QLatin1String("w:del") || name == QLatin1String("w:txbxContent")
                || name == QLatin1String("mc:Fallback") || skipDepth > 0) {
                ++skipDepth;
            } else if (name == QLatin1String("w:p")) {
                spans.clear();
                styleId.clear();
            } else if (name == QLatin1String("w:pStyle")) {
                styleId = xml.attributes().value(QStringLiteral("w:val")).toString();
            } else if (name == QLatin1String("w:r")) {
                current = Span();
            } else if (name == QLatin1String("w:rPr")) {
                inRunProperties = true;
            } else if (inRunProperties && name == QLatin1String("w:b")) {
                current.bold = toggleValue(xml);
            } else if (inRunProperties && name == QLatin1String("w:i")) {
                current.italic = toggleValue(xml);
            } else if (inRunProperties && name == QLatin1String("w:u")) {
                current.underline = toggleValue(xml);
            } else if (name == QLatin1String("w:t")) {
                current.text += xml.readElementText();
            } else if (name == QLatin1String("w:tab") || name == QLatin1String("w:br")
                       || name == QLatin1String("w:cr")) {
                current.text += QLatin1Char(' ');
            }
        } else if (xml.isEndElement()) {
            if (skipDepth > 0) {
                --skipDepth;
            } else if (name == QLatin1String("w:rPr")) {
                inRunProperties = false;
            } else if (name == QLatin1String("w:r")) {
                spans.append(current);
                current = Span();
            } else if (name == QLatin1String("w:p")) {
                QString plain;
                for (const Span &span : spans)
                    plain += span.text;
                plain = plain.trimmed();
                if (plain.isEmpty())
                    continue;

                const int level = headingLevelForStyle(styleId);
                if (level == 1 || chapterHeadingPattern().match(plain).hasMatch()) {
                    builder.startChapter(plain);
                } else if (level > 1) {
                    builder.paragraphs.append(QString(qMin(level - 1, 6), QLatin1Char('#')) + QLatin1Char(' ')
                                              + escapeForMarkdown(plain));
                } else {
                    builder.paragraphs.append(markdownFromSpans(spans));
                }
            }
        }
    }

    if (xml.hasError()) {
        result.errorMessage = QCoreApplication::translate("ManuscriptImporter", "The Word document is damaged and could not be read completely.");
        return result;
    }

    result.chapters = builder.finish(fallbackTitle);
    result.ok = true;
    return result;
}

}

namespace ManuscriptImporter {

QString fileDialogFilter()
{
    return QCoreApplication::translate("ManuscriptImporter", "Manuscripts (*.docx *.md *.markdown *.txt);;Word Documents (*.docx);;"
              "Markdown (*.md *.markdown);;Plain Text (*.txt)");
}

QVector<ImportedChapter> chaptersFromPlainText(const QString &text, const QString &fallbackTitle)
{
    QString normalized = text;
    normalized.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(QLatin1Char('\r'), QLatin1Char('\n'));
    const QStringList lines = normalized.split(QLatin1Char('\n'));

    // Blank-line-separated files have one paragraph per block of lines
    // (hard-wrapped text); files with no blank lines have one per line.
    const bool blankLineSeparated = normalized.contains(QStringLiteral("\n\n"));

    ChapterBuilder builder;
    QStringList pending;
    auto flushParagraph = [&] {
        if (!pending.isEmpty())
            builder.paragraphs.append(escapeForMarkdown(pending.join(QLatin1Char(' '))));
        pending.clear();
    };

    for (const QString &rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty()) {
            flushParagraph();
            continue;
        }
        if (chapterHeadingPattern().match(line).hasMatch()) {
            flushParagraph();
            builder.startChapter(line);
            continue;
        }
        pending.append(line);
        if (!blankLineSeparated)
            flushParagraph();
    }
    flushParagraph();

    return builder.finish(fallbackTitle);
}

QVector<ImportedChapter> chaptersFromMarkdown(const QString &markdown, const QString &fallbackTitle)
{
    QString normalized = markdown;
    normalized.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(QLatin1Char('\r'), QLatin1Char('\n'));
    const QStringList lines = normalized.split(QLatin1Char('\n'));

    static const QRegularExpression h1(QStringLiteral("^#\\s+(.+?)\\s*#*$"));
    static const QRegularExpression h2(QStringLiteral("^##\\s+(.+?)\\s*#*$"));
    bool hasH1 = false;
    for (const QString &line : lines) {
        if (h1.match(line).hasMatch()) {
            hasH1 = true;
            break;
        }
    }
    const QRegularExpression &heading = hasH1 ? h1 : h2;

    ChapterBuilder builder;
    QStringList body;
    auto flushBody = [&] {
        const QString text = body.join(QLatin1Char('\n')).trimmed();
        if (!text.isEmpty())
            builder.paragraphs.append(text);
        body.clear();
    };

    for (const QString &line : lines) {
        const auto match = heading.match(line);
        if (match.hasMatch()) {
            flushBody();
            builder.startChapter(match.captured(1));
        } else if (chapterHeadingPattern().match(line).hasMatch()) {
            flushBody();
            builder.startChapter(line);
        } else {
            body.append(line);
        }
    }
    flushBody();

    return builder.finish(fallbackTitle);
}

Result importFile(const QString &path)
{
    const QFileInfo info(path);
    const QString fallbackTitle = info.completeBaseName();
    const QString suffix = info.suffix().toLower();

    if (suffix == QLatin1String("docx"))
        return chaptersFromDocx(path, fallbackTitle);

    Result result;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        result.errorMessage = QCoreApplication::translate("ManuscriptImporter", "The file could not be opened.");
        return result;
    }
    const QString text = decodeText(file.readAll());

    result.chapters = (suffix == QLatin1String("md") || suffix == QLatin1String("markdown"))
        ? chaptersFromMarkdown(text, fallbackTitle)
        : chaptersFromPlainText(text, fallbackTitle);
    result.ok = true;
    return result;
}

}
