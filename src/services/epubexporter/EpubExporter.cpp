#include "EpubExporter.h"

#include "../../models/Book.h"
#include "../../models/BookItem.h"
#include "../../models/items/Interstitial.h"
#include "../../widgets/RichTextShortcuts.h"

#include <quazip/quazip.h>
#include <quazip/quazipfile.h>
#include <quazip/quazipnewinfo.h>

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <QTextDocument>
#include <QUuid>
#include <QVector>

namespace {

// --- Low-level zip writing -------------------------------------------

// Writes `bytes` as a new entry at `archivePath`. `store`, when true,
// disables compression -- required for the "mimetype" entry (must be the
// zip's first entry and stored, not deflated, per the EPUB spec); every
// other entry just takes QuaZipFile::open()'s own defaults (Z_DEFLATED).
//
// QuaZipNewInfo(name) alone (as opposed to the QuaZipNewInfo(name, file)
// overload writeFileContents() below uses) leaves every entry's Unix
// permission bits at zero, which some tools -- notably `unzip` itself --
// honor literally when extracting, producing unreadable ---------- files.
// Explicitly setting rw-r--r-- avoids that for every in-memory-generated
// entry (xhtml/css/opf), which all go through this function.
bool writeBytes(QuaZip &zip, const QString &archivePath, const QByteArray &bytes, bool store = false)
{
    QuaZipNewInfo info(archivePath);
    info.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther);

    QuaZipFile file(&zip);
    const bool opened = store
        ? file.open(QIODevice::WriteOnly, info, nullptr, 0, 0, 0)
        : file.open(QIODevice::WriteOnly, info);
    if (!opened)
        return false;

    file.write(bytes);
    file.close();
    return file.getZipError() == 0;
}

bool writeText(QuaZip &zip, const QString &archivePath, const QString &text)
{
    return writeBytes(zip, archivePath, text.toUtf8());
}

bool writeFileContents(QuaZip &zip, const QString &archivePath, const QString &sourcePath)
{
    QFile source(sourcePath);
    if (!source.open(QIODevice::ReadOnly))
        return false;
    return writeBytes(zip, archivePath, source.readAll());
}

// --- XHTML/CSS templating ---------------------------------------------

QString xmlEscape(const QString &text)
{
    QString escaped = text;
    escaped.replace(QLatin1Char('&'), QStringLiteral("&amp;"));
    escaped.replace(QLatin1Char('<'), QStringLiteral("&lt;"));
    escaped.replace(QLatin1Char('>'), QStringLiteral("&gt;"));
    escaped.replace(QLatin1Char('"'), QStringLiteral("&quot;"));
    return escaped;
}

// QTextDocument::toHtml() marks up bold/italic as a <span style="font-
// weight:700...">/<span style="font-style:italic...">, not <strong>/<em> --
// converts those (and only those) spans to the semantic tag before every
// style="..." attribute gets stripped below, so bold/italic don't silently
// disappear along with the layout CSS nobody wants kept (this EPUB styles
// itself via its own styles.css). Manual match iteration rather than
// QString::replace(QRegularExpression) since the replacement text depends
// on each match's own captured style string, which a fixed template can't
// express.
QString convertBoldItalicSpans(const QString &html)
{
    static const QRegularExpression spanPattern(
        QStringLiteral("<span style=\"([^\"]*)\">((?:(?!</span>).)*)</span>"),
        QRegularExpression::DotMatchesEverythingOption);

    QString result;
    int lastEnd = 0;
    auto it = spanPattern.globalMatch(html);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        result += html.mid(lastEnd, match.capturedStart() - lastEnd);

        const QString style = match.captured(1);
        QString inner = match.captured(2);
        const bool bold = style.contains(QStringLiteral("font-weight:600")) || style.contains(QStringLiteral("font-weight:700"))
            || style.contains(QStringLiteral("font-weight:bold"));
        const bool italic = style.contains(QStringLiteral("font-style:italic"));

        if (bold)
            inner = QStringLiteral("<strong>") + inner + QStringLiteral("</strong>");
        if (italic)
            inner = QStringLiteral("<em>") + inner + QStringLiteral("</em>");
        result += inner;

        lastEnd = match.capturedEnd();
    }
    result += html.mid(lastEnd);
    return result;
}

// Renders `markdown` (the storage format for every rich-text field in this
// app -- Chapter::content(), Interstitial::content(), etc.) into inner
// xhtml body markup, via QTextDocument -- the same markdown engine that
// already round-trips this content into every QTextEdit in the app, rather
// than a hand-rolled parser, so headings/lists/bold/italic all survive
// intact (the C# version's ProcessTag() flattened everything from its HTML
// editor into bare <p> tags, discarding structure entirely).
//
// Parsed one blank-line-separated block at a time rather than as a single
// whole-field setMarkdown() call: CommonMark (what QTextDocument's
// markdown parser implements) allows raw inline HTML, so a stray run of
// prose that merely *looks* like an HTML tag -- a writer typing "<redacted>"
// or "x <y> z" as plain text, not markup -- can make Qt's parser treat it
// as an unclosed tag, which silently drops every block *after* it in that
// same parse. Splitting first means a block like that can only lose
// formatting within itself; it can no longer take the rest of the
// chapter/field down with it.
QString xhtmlBodyFromMarkdown(const QString &markdown)
{
    static const QRegularExpression blockSplitter(QStringLiteral("\\n\\s*\\n+"));
    static const QRegularExpression bodyPattern(
        QStringLiteral("<body[^>]*>(.*)</body>"),
        QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression styleAttrPattern(QStringLiteral(" style=\"[^\"]*\""));

    QStringList renderedBlocks;
    for (const QString &block : markdown.split(blockSplitter, Qt::SkipEmptyParts)) {
        QTextDocument doc;
        doc.setMarkdown(escapeMarkdownAngleBracketHazard(block));
        const QString html = doc.toHtml();

        const auto match = bodyPattern.match(html);
        QString body = match.hasMatch() ? match.captured(1) : html;

        body = convertBoldItalicSpans(body);
        body.remove(styleAttrPattern);
        body = body.trimmed();

        if (!body.isEmpty())
            renderedBlocks.append(body);
    }

    return renderedBlocks.join(QLatin1Char('\n'));
}

QString xhtmlDocument(const QString &title, const QString &bodyContent, const QString &bodyAttributes = QString())
{
    QString doc = QStringLiteral("<?xml version=\"1.0\" encoding=\"utf-8\"?>\n");
    doc += QStringLiteral("<!DOCTYPE html>\n");
    doc += QStringLiteral("<html xmlns=\"http://www.w3.org/1999/xhtml\" xmlns:epub=\"http://www.idpf.org/2007/ops\" xml:lang=\"en\">\n");
    doc += QStringLiteral("<head>\n\t<title>%1</title>\n\t<meta charset=\"utf-8\"/>\n").arg(xmlEscape(title));
    doc += QStringLiteral("\t<link href=\"../Styles/styles.css\" rel=\"stylesheet\" type=\"text/css\"/>\n");
    doc += QStringLiteral("</head>\n");
    doc += QStringLiteral("<body%1>\n%2\n</body>\n").arg(bodyAttributes, bodyContent);
    doc += QStringLiteral("</html>\n");
    return doc;
}

QString cssTextStyleBlock(const QString &selector, const BookSettings::EpubTextStyle &style)
{
    QString block = selector + QStringLiteral(" {\n");
    block += QStringLiteral("\tfont-family: %1;\n").arg(style.fontFamily);
    block += QStringLiteral("\tfont-size: %1pt;\n").arg(style.fontPointSize);
    block += QStringLiteral("\tcolor: %1;\n").arg(style.color);
    block += QStringLiteral("\ttext-align: %1;\n").arg(style.textAlign);
    block += QStringLiteral("\tfont-weight: %1;\n").arg(style.bold ? QStringLiteral("bold") : QStringLiteral("normal"));
    block += QStringLiteral("\tfont-style: %1;\n").arg(style.italic ? QStringLiteral("italic") : QStringLiteral("normal"));
    block += QStringLiteral("}\n");
    return block;
}

QString buildStyles(const BookSettings::EpubSettings &settings)
{
    QString css = QStringLiteral("/* Generated by StoryMaker */\n");

    // Margins: the reflowable-EPUB equivalent of a printed page's margins
    // is padding on the body, as a percentage of the viewport per side
    // (there being no fixed page size to measure a physical unit against).
    css += QStringLiteral("body {\n\tmargin: 0;\n");
    css += QStringLiteral("\tpadding-top: %1%;\n").arg(settings.margins.topPercent);
    css += QStringLiteral("\tpadding-bottom: %1%;\n").arg(settings.margins.bottomPercent);
    css += QStringLiteral("\tpadding-left: %1%;\n").arg(settings.margins.leftPercent);
    css += QStringLiteral("\tpadding-right: %1%;\n").arg(settings.margins.rightPercent);
    css += QStringLiteral("\tline-height: %1;\n}\n").arg(settings.lineHeight);

    css += cssTextStyleBlock(QStringLiteral(".title-page h1"), settings.titleStyle);
    css += cssTextStyleBlock(QStringLiteral(".chapter-heading"), settings.headingStyle);
    css += cssTextStyleBlock(QStringLiteral(".body"), settings.bodyStyle);

    css += QStringLiteral(".body p {\n\tmargin: 0 0 %1em 0;\n\ttext-indent: %2em;\n}\n")
        .arg(settings.paragraphSpacingEm).arg(settings.firstLineIndentEm);
    css += QStringLiteral(".body p:first-child { text-indent: 0; }\n");

    css += QStringLiteral(".cover-generic { text-align: center; margin-top: 35%; }\n");
    css += QStringLiteral("img { max-width: 100%; }\n");

    // Interstitial::pageBreakBefore()/pageBreakAfter() -- modeled since
    // that class was written but never actually consumed by anything until
    // now. `break-*` is the current CSS Fragmentation property name;
    // `page-break-*` is kept alongside it for older reading systems that
    // only understand the deprecated alias.
    css += QStringLiteral(".page-break-before { break-before: page; page-break-before: always; }\n");
    css += QStringLiteral(".page-break-after { break-after: page; page-break-after: always; }\n");

    return css;
}

// One <manifest> entry, tracked as files are written rather than
// reconstructed afterward by re-scanning a directory -- see the class doc
// comment on why.
struct ManifestEntry
{
    QString id;
    QString href;
    QString mediaType;
    QString properties; // empty if none
};

QString buildContentOpf(const Book &book, const BookSettings::EpubSettings &settings,
                         const QVector<ManifestEntry> &manifest, const QVector<QString> &spineIds)
{
    QString manifestXml;
    for (const ManifestEntry &entry : manifest) {
        manifestXml += QStringLiteral("    <item id=\"%1\" href=\"%2\" media-type=\"%3\"").arg(entry.id, entry.href, entry.mediaType);
        if (!entry.properties.isEmpty())
            manifestXml += QStringLiteral(" properties=\"%1\"").arg(entry.properties);
        manifestXml += QStringLiteral("/>\n");
    }

    QString spineXml;
    for (const QString &id : spineIds)
        spineXml += QStringLiteral("    <itemref idref=\"%1\"/>\n").arg(id);

    // dc:identifier: settings.isbn if the author gave one, else the stable
    // per-book UUID EpubExporter::generate() ensures is non-empty before
    // this is ever called -- either way, re-exporting the same book keeps
    // the same identity instead of minting a fresh random one every time
    // (what the C# version did).
    const QString identifier = settings.isbn.isEmpty()
        ? QStringLiteral("urn:uuid:%1").arg(settings.identifierUuid)
        : QStringLiteral("urn:isbn:%1").arg(settings.isbn);

    QString opf = QStringLiteral("<?xml version=\"1.0\" encoding=\"utf-8\"?>\n");
    opf += QStringLiteral("<package xmlns=\"http://www.idpf.org/2007/opf\" unique-identifier=\"BookId\" version=\"3.0\">\n");
    opf += QStringLiteral("  <metadata xmlns:dc=\"http://purl.org/dc/elements/1.1/\">\n");
    opf += QStringLiteral("    <dc:identifier id=\"BookId\">%1</dc:identifier>\n").arg(xmlEscape(identifier));
    opf += QStringLiteral("    <dc:title>%1</dc:title>\n").arg(xmlEscape(book.title()));
    opf += QStringLiteral("    <dc:creator>%1</dc:creator>\n").arg(xmlEscape(book.author()));
    opf += QStringLiteral("    <dc:language>%1</dc:language>\n").arg(xmlEscape(settings.language));
    if (!book.about().isEmpty())
        opf += QStringLiteral("    <dc:description>%1</dc:description>\n").arg(xmlEscape(book.about()));
    if (!settings.publisher.isEmpty())
        opf += QStringLiteral("    <dc:publisher>%1</dc:publisher>\n").arg(xmlEscape(settings.publisher));
    if (!settings.rights.isEmpty())
        opf += QStringLiteral("    <dc:rights>%1</dc:rights>\n").arg(xmlEscape(settings.rights));
    opf += QStringLiteral("  </metadata>\n");
    opf += QStringLiteral("  <manifest>\n") + manifestXml + QStringLiteral("  </manifest>\n");
    opf += QStringLiteral("  <spine>\n") + spineXml + QStringLiteral("  </spine>\n");
    opf += QStringLiteral("</package>\n");
    return opf;
}

}

bool EpubExporter::generate(const Book &book, const BookSettings::EpubSettings &settings,
                             const QString &imagesRootDir, const QString &outputPath, QString *errorMessage,
                             const EpubProgressCallback &onProgress)
{
    // Steps: mimetype, container.xml, styles.css, cover, one per
    // Book::items() entry, the nav (only if settings.appendIndex), and
    // content.opf.
    const int stepsTotal = 4 + static_cast<int>(book.items().size()) + (settings.appendIndex ? 1 : 0) + 1;
    int stepsDone = 0;

    auto fail = [errorMessage, &outputPath](const QString &reason) {
        if (errorMessage)
            *errorMessage = reason;
        QFile::remove(outputPath); // never leave a truncated/invalid .epub behind
        return false;
    };

    // reportStep() returns false the moment onProgress asks to cancel;
    // every write site below bails out (via fail()) as soon as it does,
    // same "stop at the next checkpoint" contract EpubProgressCallback
    // documents.
    auto reportStep = [&]() {
        ++stepsDone;
        if (onProgress && !onProgress(stepsDone, stepsTotal))
            return false;
        return true;
    };

    try {
        QFile::remove(outputPath);

        QuaZip zip(outputPath);
        if (!zip.open(QuaZip::mdCreate))
            return fail(QCoreApplication::translate("EpubExporter", "Could not create the EPUB file at \"%1\".").arg(outputPath));

        // mimetype must be the zip's very first entry, stored uncompressed
        // -- the one hard EPUB-spec requirement this whole layout exists
        // to satisfy.
        if (!writeBytes(zip, QStringLiteral("mimetype"), QByteArrayLiteral("application/epub+zip"), true))
            return fail(QCoreApplication::translate("EpubExporter", "Could not write the EPUB mimetype entry."));
        if (!reportStep())
            return fail(QCoreApplication::translate("EpubExporter", "Cancelled."));

        QString container = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
        container += QStringLiteral("<container version=\"1.0\" xmlns=\"urn:oasis:names:tc:opendocument:xmlns:container\">\n");
        container += QStringLiteral("  <rootfiles>\n");
        container += QStringLiteral("    <rootfile full-path=\"OEBPS/content.opf\" media-type=\"application/oebps-package+xml\"/>\n");
        container += QStringLiteral("  </rootfiles>\n</container>\n");
        if (!writeText(zip, QStringLiteral("META-INF/container.xml"), container))
            return fail(QCoreApplication::translate("EpubExporter", "Could not write the EPUB container descriptor."));
        if (!reportStep())
            return fail(QCoreApplication::translate("EpubExporter", "Cancelled."));

        if (!writeText(zip, QStringLiteral("OEBPS/Styles/styles.css"), buildStyles(settings)))
            return fail(QCoreApplication::translate("EpubExporter", "Could not write the EPUB stylesheet."));
        if (!reportStep())
            return fail(QCoreApplication::translate("EpubExporter", "Cancelled."));

        QVector<ManifestEntry> manifest;
        QVector<QString> spineIds;
        manifest.append({ QStringLiteral("css-main"), QStringLiteral("Styles/styles.css"), QStringLiteral("text/css"), {} });

        // --- Cover: a real cover image if settings.coverPath resolves to
        // a valid jpg/jpeg/png, otherwise a plain title/author text page. ---
        bool hasCoverImage = false;
        QString coverExt;
        if (!settings.coverPath.isEmpty()) {
            const QString absoluteCoverPath = QFileInfo(settings.coverPath).isRelative()
                ? imagesRootDir + QLatin1Char('/') + settings.coverPath
                : settings.coverPath;
            const QFileInfo coverInfo(absoluteCoverPath);
            static const QSet<QString> kAllowedCoverExtensions = { QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("png") };
            if (coverInfo.exists() && kAllowedCoverExtensions.contains(coverInfo.suffix().toLower())) {
                coverExt = coverInfo.suffix().toLower();
                hasCoverImage = writeFileContents(zip, QStringLiteral("OEBPS/Images/cover.%1").arg(coverExt), absoluteCoverPath);
                if (hasCoverImage) {
                    manifest.append({ QStringLiteral("cover-image"), QStringLiteral("Images/cover.%1").arg(coverExt),
                                       coverExt == QStringLiteral("png") ? QStringLiteral("image/png") : QStringLiteral("image/jpeg"),
                                       QStringLiteral("cover-image") });
                }
            }
        }

        const QString coverBody = hasCoverImage
            ? QStringLiteral("\t<img src=\"../Images/cover.%1\" alt=\"Cover\"/>\n").arg(coverExt)
            : QStringLiteral("\t<div class=\"cover-generic\">\n\t\t<h1>%1</h1>\n\t\t<h2>%2</h2>\n\t</div>\n")
                  .arg(xmlEscape(book.title()), xmlEscape(book.author()));

        if (!writeText(zip, QStringLiteral("OEBPS/Text/1_cover.xhtml"),
                xhtmlDocument(QCoreApplication::translate("EpubExporter", "Cover"), coverBody,
                              QStringLiteral(" class=\"cover\" epub:type=\"cover\""))))
            return fail(QCoreApplication::translate("EpubExporter", "Could not write the EPUB cover page."));

        manifest.append({ QStringLiteral("cover"), QStringLiteral("Text/1_cover.xhtml"), QStringLiteral("application/xhtml+xml"), {} });
        spineIds.append(QStringLiteral("cover"));
        if (!reportStep())
            return fail(QCoreApplication::translate("EpubExporter", "Cancelled."));

        // --- Manuscript: every Book::items() entry (Chapter or
        // Interstitial), in reading order -- see the class doc comment on
        // why both, not just chapters. ---
        struct NavEntry { QString title; QString href; };
        QVector<NavEntry> navEntries;

        int index = 0;
        for (const auto &itemPtr : book.items()) {
            BookItem *item = itemPtr.get();

            const QString fileName = QStringLiteral("3_item%1.xhtml").arg(index, 3, 10, QLatin1Char('0'));
            const QString id = QStringLiteral("item%1").arg(index, 3, 10, QLatin1Char('0'));

            bool includeInNav = true;
            QString bodyAttributes;
            // pageBreakBefore()/pageBreakAfter() only exist on
            // Interstitial -- modeled there since the app's PDF side
            // added them, but never actually read by anything until now.
            if (auto *interstitial = dynamic_cast<Interstitial *>(item)) {
                includeInNav = interstitial->includeInTableOfContents();

                QStringList classes;
                if (interstitial->pageBreakBefore())
                    classes << QStringLiteral("page-break-before");
                if (interstitial->pageBreakAfter())
                    classes << QStringLiteral("page-break-after");
                if (!classes.isEmpty())
                    bodyAttributes = QStringLiteral(" class=\"%1\"").arg(classes.join(QLatin1Char(' ')));
            }

            const QString bodyContent = QStringLiteral("\t<h1 class=\"chapter-heading\">%1</h1>\n\t<div class=\"body\">\n%2\n\t</div>\n")
                .arg(xmlEscape(item->name()), xhtmlBodyFromMarkdown(item->reviewContent()));

            if (!writeText(zip, QStringLiteral("OEBPS/Text/%1").arg(fileName), xhtmlDocument(item->name(), bodyContent, bodyAttributes)))
                return fail(QCoreApplication::translate("EpubExporter", "Could not write \"%1\" to the EPUB.").arg(item->name()));

            manifest.append({ id, QStringLiteral("Text/%1").arg(fileName), QStringLiteral("application/xhtml+xml"), {} });
            spineIds.append(id);

            if (includeInNav)
                navEntries.append({ item->name(), fileName });

            ++index;
            if (!reportStep())
                return fail(QCoreApplication::translate("EpubExporter", "Cancelled."));
        }

        // --- Table of contents (EPUB3 nav document) -- only if the author
        // wants one; unlike the C# version, this setting is actually
        // honored. ---
        if (settings.appendIndex) {
            QString navList;
            for (const NavEntry &entry : navEntries)
                navList += QStringLiteral("\t\t\t<li><a href=\"%1\">%2</a></li>\n").arg(entry.href, xmlEscape(entry.title));

            QString navBody = QStringLiteral("\t<nav epub:type=\"toc\" id=\"toc\">\n");
            navBody += QStringLiteral("\t\t<h1>%1</h1>\n").arg(QCoreApplication::translate("EpubExporter", "Contents"));
            navBody += QStringLiteral("\t\t<ol>\n") + navList + QStringLiteral("\t\t</ol>\n\t</nav>\n");

            if (!writeText(zip, QStringLiteral("OEBPS/Text/2_toc.xhtml"),
                    xhtmlDocument(QCoreApplication::translate("EpubExporter", "Table of Contents"), navBody)))
                return fail(QCoreApplication::translate("EpubExporter", "Could not write the EPUB table of contents."));

            manifest.append({ QStringLiteral("toc"), QStringLiteral("Text/2_toc.xhtml"), QStringLiteral("application/xhtml+xml"), QStringLiteral("nav") });
            spineIds.insert(1, QStringLiteral("toc")); // right after the cover, before the manuscript
            if (!reportStep())
                return fail(QCoreApplication::translate("EpubExporter", "Cancelled."));
        }

        // dc:identifier must never be empty; fall back to a fresh UUID in
        // the unexpected case a caller passed neither an isbn nor an
        // already-populated identifierUuid (ExportPage always ensures the
        // latter before calling this, precisely to avoid needing this
        // fallback in the normal path).
        BookSettings::EpubSettings effectiveSettings = settings;
        if (effectiveSettings.isbn.isEmpty() && effectiveSettings.identifierUuid.isEmpty())
            effectiveSettings.identifierUuid = QUuid::createUuid().toString(QUuid::WithoutBraces);

        if (!writeText(zip, QStringLiteral("OEBPS/content.opf"), buildContentOpf(book, effectiveSettings, manifest, spineIds)))
            return fail(QCoreApplication::translate("EpubExporter", "Could not write the EPUB package document."));
        if (!reportStep())
            return fail(QCoreApplication::translate("EpubExporter", "Cancelled."));

        zip.close();
        if (zip.getZipError() != 0)
            return fail(QCoreApplication::translate("EpubExporter", "Failed while finalizing the EPUB archive."));

        return true;
    } catch (const std::exception &ex) {
        return fail(QCoreApplication::translate("EpubExporter", "Unexpected error while generating the EPUB: %1")
            .arg(QString::fromUtf8(ex.what())));
    } catch (...) {
        return fail(QCoreApplication::translate("EpubExporter", "Unexpected error while generating the EPUB."));
    }
}
