#include "DocxExporter.h"

#include "../../models/Book.h"
#include "../../models/BookItem.h"
#include "../../widgets/RichTextShortcuts.h"

#include <quazip/quazip.h>
#include <quazip/quazipfile.h>
#include <quazip/quazipnewinfo.h>

#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QLocale>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextFragment>
#include <QTextList>

#include <exception>

namespace {

QString xmlEscape(const QString &text)
{
    QString out;
    out.reserve(text.size());
    for (const QChar c : text) {
        switch (c.unicode()) {
        case '&': out += QStringLiteral("&amp;"); break;
        case '<': out += QStringLiteral("&lt;"); break;
        case '>': out += QStringLiteral("&gt;"); break;
        case '"': out += QStringLiteral("&quot;"); break;
        default:
            // XML 1.0 has no way to carry most control characters at all.
            if (c.unicode() >= 0x20 || c == QLatin1Char('\t'))
                out += c;
        }
    }
    return out;
}

QString run(const QString &text, bool bold = false, bool italic = false, bool underline = false)
{
    QString properties;
    if (bold)
        properties += QStringLiteral("<w:b/>");
    if (italic)
        properties += QStringLiteral("<w:i/>");
    if (underline)
        properties += QStringLiteral("<w:u w:val=\"single\"/>");

    QString xml = QStringLiteral("<w:r>");
    if (!properties.isEmpty())
        xml += QStringLiteral("<w:rPr>%1</w:rPr>").arg(properties);

    // QTextDocument keeps a soft line break (Shift+Enter) as U+2028 inside
    // the paragraph; in Word that is an explicit <w:br/>.
    const QStringList lines = text.split(QChar::LineSeparator);
    for (int i = 0; i < lines.size(); ++i) {
        if (i > 0)
            xml += QStringLiteral("<w:br/>");
        xml += QStringLiteral("<w:t xml:space=\"preserve\">%1</w:t>").arg(xmlEscape(lines.at(i)));
    }
    xml += QStringLiteral("</w:r>");
    return xml;
}

QString paragraph(const QString &style, const QString &runs, const QString &extraProperties = QString())
{
    return QStringLiteral("<w:p><w:pPr><w:pStyle w:val=\"%1\"/>%2</w:pPr>%3</w:p>\n")
        .arg(style, extraProperties, runs);
}

// One manuscript item's Markdown as a sequence of <w:p> elements.
QString bodyFromMarkdown(const QString &markdown)
{
    QTextDocument document;
    document.setMarkdown(escapeMarkdownAngleBracketHazard(markdown));

    QString xml;
    bool firstParagraph = true;
    for (QTextBlock block = document.begin(); block.isValid(); block = block.next()) {
        const QTextBlockFormat format = block.blockFormat();

        if (format.hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)) {
            xml += paragraph(QStringLiteral("SceneBreak"), run(QStringLiteral("#")));
            firstParagraph = true; // the paragraph after a scene break starts flush left, like a chapter's first
            continue;
        }

        QString runs;
        if (const QTextList *list = block.textList()) {
            const bool numbered = list->format().style() == QTextListFormat::ListDecimal;
            runs += run(numbered ? QStringLiteral("%1.\t").arg(list->itemNumber(block) + 1)
                                 : QStringLiteral("•\t"));
        }

        const int headingLevel = format.headingLevel();
        bool hasText = false;
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment fragment = it.fragment();
            if (!fragment.isValid() || fragment.text().isEmpty())
                continue;
            const QTextCharFormat charFormat = fragment.charFormat();
            // A heading's bold comes from its style, not from each run.
            runs += run(fragment.text(),
                        headingLevel == 0 && charFormat.fontWeight() > QFont::Normal,
                        charFormat.fontItalic(), charFormat.fontUnderline());
            hasText = true;
        }
        if (!hasText && !block.textList())
            continue; // blank lines between Markdown paragraphs are not paragraphs of their own

        QString style = QStringLiteral("Normal");
        if (headingLevel > 0)
            style = QStringLiteral("Heading%1").arg(qMin(headingLevel + 1, 4)); // Heading1 is the chapter title
        else if (block.textList())
            style = QStringLiteral("ListItem");
        else if (format.intProperty(QTextFormat::BlockQuoteLevel) > 0)
            style = QStringLiteral("Quote");
        else if (firstParagraph)
            style = QStringLiteral("FirstParagraph");

        xml += paragraph(style, runs);
        firstParagraph = headingLevel > 0;
    }
    return xml;
}

const char *kContentTypes =
    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
    "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
    "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
    "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
    "<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
    "<Override PartName=\"/word/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml\"/>"
    "<Override PartName=\"/docProps/core.xml\" ContentType=\"application/vnd.openxmlformats-package.core-properties+xml\"/>"
    "</Types>";

const char *kRootRels =
    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
    "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
    "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
    "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties\" Target=\"docProps/core.xml\"/>"
    "</Relationships>";

const char *kDocumentRels =
    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
    "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
    "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>"
    "</Relationships>";

// Sizes are half-points (24 = 12 pt); spacing/indents are twentieths of a
// point (480 = double spacing, 720 = half an inch).
const char *kStyles =
    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
    "<w:styles xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
    "<w:docDefaults>"
    "<w:rPrDefault><w:rPr><w:rFonts w:ascii=\"Times New Roman\" w:hAnsi=\"Times New Roman\" w:cs=\"Times New Roman\"/>"
    "<w:sz w:val=\"24\"/><w:szCs w:val=\"24\"/></w:rPr></w:rPrDefault>"
    "<w:pPrDefault><w:pPr><w:spacing w:line=\"480\" w:lineRule=\"auto\" w:after=\"0\"/></w:pPr></w:pPrDefault>"
    "</w:docDefaults>"
    "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/>"
    "<w:pPr><w:ind w:firstLine=\"720\"/></w:pPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"FirstParagraph\"><w:name w:val=\"First Paragraph\"/><w:basedOn w:val=\"Normal\"/>"
    "<w:next w:val=\"Normal\"/><w:pPr><w:ind w:firstLine=\"0\"/></w:pPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Title\"><w:name w:val=\"Title\"/><w:basedOn w:val=\"Normal\"/>"
    "<w:pPr><w:jc w:val=\"center\"/><w:ind w:firstLine=\"0\"/></w:pPr><w:rPr><w:caps/></w:rPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"TitlePageLine\"><w:name w:val=\"Title Page Line\"/><w:basedOn w:val=\"Normal\"/>"
    "<w:pPr><w:jc w:val=\"center\"/><w:ind w:firstLine=\"0\"/></w:pPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Heading1\"><w:name w:val=\"heading 1\"/><w:basedOn w:val=\"Normal\"/>"
    "<w:next w:val=\"FirstParagraph\"/><w:pPr><w:keepNext/><w:pageBreakBefore/><w:spacing w:before=\"1440\" w:after=\"480\"/>"
    "<w:jc w:val=\"center\"/><w:ind w:firstLine=\"0\"/><w:outlineLvl w:val=\"0\"/></w:pPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Heading2\"><w:name w:val=\"heading 2\"/><w:basedOn w:val=\"Normal\"/>"
    "<w:next w:val=\"FirstParagraph\"/><w:pPr><w:keepNext/><w:jc w:val=\"center\"/><w:ind w:firstLine=\"0\"/><w:outlineLvl w:val=\"1\"/></w:pPr>"
    "<w:rPr><w:b/></w:rPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Heading3\"><w:name w:val=\"heading 3\"/><w:basedOn w:val=\"Normal\"/>"
    "<w:next w:val=\"FirstParagraph\"/><w:pPr><w:keepNext/><w:ind w:firstLine=\"0\"/><w:outlineLvl w:val=\"2\"/></w:pPr>"
    "<w:rPr><w:b/></w:rPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Heading4\"><w:name w:val=\"heading 4\"/><w:basedOn w:val=\"Normal\"/>"
    "<w:next w:val=\"FirstParagraph\"/><w:pPr><w:keepNext/><w:ind w:firstLine=\"0\"/><w:outlineLvl w:val=\"3\"/></w:pPr>"
    "<w:rPr><w:b/><w:i/></w:rPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"SceneBreak\"><w:name w:val=\"Scene Break\"/><w:basedOn w:val=\"Normal\"/>"
    "<w:next w:val=\"FirstParagraph\"/><w:pPr><w:jc w:val=\"center\"/><w:ind w:firstLine=\"0\"/></w:pPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Quote\"><w:name w:val=\"Quote\"/><w:basedOn w:val=\"Normal\"/>"
    "<w:pPr><w:ind w:left=\"720\" w:right=\"720\" w:firstLine=\"0\"/></w:pPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"ListItem\"><w:name w:val=\"List Item\"/><w:basedOn w:val=\"Normal\"/>"
    "<w:pPr><w:tabs><w:tab w:val=\"left\" w:pos=\"720\"/></w:tabs><w:ind w:left=\"720\" w:hanging=\"360\" w:firstLine=\"0\"/></w:pPr></w:style>"
    "</w:styles>";

bool writeEntry(QuaZip &zip, const QString &name, const QByteArray &bytes)
{
    QuaZipFile file(&zip);
    if (!file.open(QIODevice::WriteOnly, QuaZipNewInfo(name)))
        return false;
    const bool ok = file.write(bytes) == bytes.size();
    file.close();
    return ok && file.getZipError() == 0;
}

}

bool DocxExporter::generate(const Book &book, int totalWordCount, const QString &outputPath, QString *errorMessage)
{
    auto fail = [&](const QString &message) {
        if (errorMessage)
            *errorMessage = message;
        QFile::remove(outputPath);
        return false;
    };

    try {
        // --- word/document.xml ---
        QString body;

        // Title page: about a third of the way down, centered.
        for (int i = 0; i < 8; ++i)
            body += paragraph(QStringLiteral("TitlePageLine"), QString());
        body += paragraph(QStringLiteral("Title"), run(book.title()));
        if (!book.author().isEmpty()) {
            body += paragraph(QStringLiteral("TitlePageLine"),
                              run(QCoreApplication::translate("DocxExporter", "by")));
            body += paragraph(QStringLiteral("TitlePageLine"), run(book.author()));
        }
        // Submission convention: the count rounded to the nearest hundred.
        const int roundedWords = qRound(totalWordCount / 100.0) * 100;
        body += paragraph(QStringLiteral("TitlePageLine"), QString());
        body += paragraph(QStringLiteral("TitlePageLine"),
                          run(QCoreApplication::translate("DocxExporter", "About %1 words")
                                  .arg(QLocale().toString(roundedWords))));

        for (const auto &item : book.items()) {
            body += paragraph(QStringLiteral("Heading1"), run(item->name()));
            body += bodyFromMarkdown(item->reviewContent());
        }

        const QString documentXml = QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">\n<w:body>\n"
            "%1"
            "<w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/>"
            "<w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/>"
            "</w:sectPr>\n</w:body>\n</w:document>\n").arg(body);

        // --- docProps/core.xml ---
        const QString now = QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ssZ"));
        const QString coreXml = QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<cp:coreProperties xmlns:cp=\"http://schemas.openxmlformats.org/package/2006/metadata/core-properties\" "
            "xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:dcterms=\"http://purl.org/dc/terms/\" "
            "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\">"
            "<dc:title>%1</dc:title><dc:creator>%2</dc:creator>"
            "<dcterms:created xsi:type=\"dcterms:W3CDTF\">%3</dcterms:created>"
            "<dcterms:modified xsi:type=\"dcterms:W3CDTF\">%3</dcterms:modified>"
            "</cp:coreProperties>").arg(xmlEscape(book.title()), xmlEscape(book.author()), now);

        QFile::remove(outputPath);
        QuaZip zip(outputPath);
        if (!zip.open(QuaZip::mdCreate)) {
            return fail(QCoreApplication::translate("DocxExporter", "Could not create the file \"%1\".")
                            .arg(outputPath));
        }

        const bool ok = writeEntry(zip, QStringLiteral("[Content_Types].xml"), QByteArray(kContentTypes))
            && writeEntry(zip, QStringLiteral("_rels/.rels"), QByteArray(kRootRels))
            && writeEntry(zip, QStringLiteral("word/document.xml"), documentXml.toUtf8())
            && writeEntry(zip, QStringLiteral("word/_rels/document.xml.rels"), QByteArray(kDocumentRels))
            && writeEntry(zip, QStringLiteral("word/styles.xml"), QByteArray(kStyles))
            && writeEntry(zip, QStringLiteral("docProps/core.xml"), coreXml.toUtf8());
        zip.close();

        if (!ok || zip.getZipError() != 0)
            return fail(QCoreApplication::translate("DocxExporter", "Could not write the Word document."));
        return true;
    } catch (const std::exception &ex) {
        return fail(QCoreApplication::translate("DocxExporter", "Unexpected error while writing the Word document: %1")
                        .arg(QString::fromUtf8(ex.what())));
    } catch (...) {
        return fail(QCoreApplication::translate("DocxExporter", "Unexpected error while writing the Word document."));
    }
}
