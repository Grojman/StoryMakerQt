#include "PdfExporter.h"

#include "../../models/Book.h"
#include "../../models/BookItem.h"
#include "../../models/items/Interstitial.h"
#include "../../widgets/RichTextShortcuts.h"

#include <QAbstractTextDocumentLayout>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QFontMetricsF>
#include <QHash>
#include <QLocale>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QPixmap>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextDocumentFragment>

namespace {

// --- Small settings-driven helpers -------------------------------------

QPageSize::PageSizeId pageSizeIdFromString(const QString &name)
{
    static const QHash<QString, QPageSize::PageSizeId> table = {
        { QStringLiteral("A3"), QPageSize::A3 },
        { QStringLiteral("A4"), QPageSize::A4 },
        { QStringLiteral("A5"), QPageSize::A5 },
        { QStringLiteral("B5"), QPageSize::B5 },
        { QStringLiteral("Letter"), QPageSize::Letter },
        { QStringLiteral("Legal"), QPageSize::Legal },
        { QStringLiteral("Tabloid"), QPageSize::Tabloid },
    };
    return table.value(name, QPageSize::A4);
}

QColor parseColor(const QString &hex)
{
    const QColor color(hex);
    return color.isValid() ? color : QColor(Qt::black);
}

QFont fontForStyle(const BookSettings::PdfTextStyle &style)
{
    QFont font(style.fontFamily, style.fontPointSize);
    font.setBold(style.bold);
    font.setItalic(style.italic);
    return font;
}

Qt::Alignment alignmentForStyle(const QString &textAlign)
{
    if (textAlign == QStringLiteral("center")) return Qt::AlignHCenter;
    if (textAlign == QStringLiteral("right")) return Qt::AlignRight;
    if (textAlign == QStringLiteral("justify")) return Qt::AlignJustify;
    return Qt::AlignLeft;
}

QString footerText(int pageNumber, int totalPages, BookSettings::PdfPageNumberStyle style)
{
    switch (style) {
    case BookSettings::PdfPageNumberStyle::None:
        return QString();
    case BookSettings::PdfPageNumberStyle::Number:
        return QString::number(pageNumber);
    case BookSettings::PdfPageNumberStyle::PageOfTotal:
        return QCoreApplication::translate("PdfExporter", "Page %1 of %2").arg(pageNumber).arg(totalPages);
    case BookSettings::PdfPageNumberStyle::Dashed:
        return QStringLiteral("— %1 —").arg(pageNumber);
    }
    return QStringLiteral("— %1 —").arg(pageNumber);
}

// --- One entry in the manuscript, tracked while building contentDoc so
// the table of contents can be built (and its page numbers resolved)
// afterward. ---
struct ManuscriptEntry
{
    QString title;
    int anchorPosition = 0; // position of this item's heading block in contentDoc
    bool includeInToc = true;
};

// Applies alignment/first-line-indent/paragraph-spacing to every block, and
// merges `color` into every character run, across [fromPosition,
// toPosition) -- used to style a chapter's body after its markdown content
// (via QTextDocumentFragment) has been inserted, since a fragment carries
// over its *source* document's formatting (or lack of it), not this one's.
void applyBodyFormatting(QTextDocument &doc, int fromPosition, int toPosition,
                          Qt::Alignment alignment, double indentPoints, double spacingPoints, const QColor &color)
{
    QTextBlock block = doc.findBlock(fromPosition);
    while (block.isValid() && block.position() < toPosition) {
        QTextCursor blockCursor(block);
        QTextBlockFormat blockFormat = block.blockFormat();
        blockFormat.setAlignment(alignment);
        blockFormat.setTextIndent(indentPoints);
        blockFormat.setTopMargin(spacingPoints);
        blockCursor.setBlockFormat(blockFormat);

        QTextCursor runCursor(block);
        runCursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        QTextCharFormat colorFormat;
        colorFormat.setForeground(color);
        runCursor.mergeCharFormat(colorFormat);

        block = block.next();
    }
}

// Builds one QTextDocument containing every Book::items() entry: a heading
// (headingStyle) followed by its markdown content (bodyStyle), each item
// after the first starting on a fresh page. Records each entry's heading
// position in `entries` so the table of contents can resolve page numbers
// afterward (see PdfExporter::generate()).
QTextDocument *buildContentDocument(const Book &book, const BookSettings::PdfSettings &settings,
                                     QVector<ManuscriptEntry> &entries)
{
    auto *doc = new QTextDocument;
    doc->setDefaultFont(fontForStyle(settings.bodyStyle));

    QTextCursor cursor(doc);
    const QColor headingColor = parseColor(settings.headingStyle.color);
    const QColor bodyColor = parseColor(settings.bodyStyle.color);
    const Qt::Alignment headingAlign = alignmentForStyle(settings.headingStyle.textAlign);
    const Qt::Alignment bodyAlign = alignmentForStyle(settings.bodyStyle.textAlign);

    bool isFirstItem = true;
    for (const auto &itemPtr : book.items()) {
        BookItem *item = itemPtr.get();

        if (!isFirstItem)
            cursor.insertBlock();

        QTextBlockFormat headingBlockFormat;
        headingBlockFormat.setAlignment(headingAlign);
        headingBlockFormat.setBottomMargin(settings.paragraphSpacingPoints);
        if (!isFirstItem)
            headingBlockFormat.setPageBreakPolicy(QTextFormat::PageBreak_AlwaysBefore);
        cursor.setBlockFormat(headingBlockFormat);

        ManuscriptEntry entry;
        entry.title = item->name();
        entry.anchorPosition = cursor.position();
        if (auto *interstitial = dynamic_cast<Interstitial *>(item))
            entry.includeInToc = interstitial->includeInTableOfContents();

        QTextCharFormat headingCharFormat;
        headingCharFormat.setFont(fontForStyle(settings.headingStyle));
        headingCharFormat.setForeground(headingColor);
        cursor.setCharFormat(headingCharFormat);
        cursor.insertText(item->name());

        cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());
        const int bodyStart = cursor.position();

        QTextDocument itemDoc;
        itemDoc.setMarkdown(escapeMarkdownAngleBracketHazard(item->reviewContent()));
        cursor.insertFragment(QTextDocumentFragment(&itemDoc));

        applyBodyFormatting(*doc, bodyStart, cursor.position(), bodyAlign,
                             settings.firstLineIndentPoints, settings.paragraphSpacingPoints, bodyColor);

        entries.append(entry);
        isFirstItem = false;
    }

    return doc;
}

// Table of contents as its own QTextDocument: "N. Title" left, page number
// right, one line per entries[i] where entries[i].includeInToc and
// pageNumbers[i] >= 0. A right tab stop at the content width does the
// left/right alignment (no dotted leader graphic, unlike the C# version's
// SVG-drawn one -- a deliberate simplification; plenty of real tables of
// contents use plain left/right alignment with no leader at all).
QTextDocument *buildTocDocument(const QVector<ManuscriptEntry> &entries, const QVector<int> &pageNumbers,
                                 const BookSettings::PdfSettings &settings, double contentWidthPoints)
{
    auto *doc = new QTextDocument;
    doc->setDefaultFont(fontForStyle(settings.bodyStyle));

    QTextCursor cursor(doc);

    QTextBlockFormat headingFormat;
    headingFormat.setAlignment(alignmentForStyle(settings.headingStyle.textAlign));
    headingFormat.setBottomMargin(settings.paragraphSpacingPoints * 2);
    cursor.setBlockFormat(headingFormat);
    QTextCharFormat headingCharFormat;
    headingCharFormat.setFont(fontForStyle(settings.headingStyle));
    headingCharFormat.setForeground(parseColor(settings.headingStyle.color));
    cursor.setCharFormat(headingCharFormat);
    cursor.insertText(QCoreApplication::translate("PdfExporter", "Table of Contents"));

    QTextOption::Tab rightTab;
    rightTab.type = QTextOption::RightTab;
    // Comfortably short of the actual content width, not flush with it: a
    // right tab positioned right at (or within a few points of) the
    // document's own text width makes Qt's line breaker decide the
    // page-number glyphs that must end exactly there don't fit, wrapping
    // them onto their own line below the title instead of staying on the
    // same line -- empirically confirmed to need a couple points more than
    // one glyph's width at typical body sizes, so this buffer is generous
    // on purpose.
    rightTab.position = contentWidthPoints - 24.0;

    QTextCharFormat lineFormat;
    lineFormat.setFont(fontForStyle(settings.bodyStyle));
    lineFormat.setForeground(parseColor(settings.bodyStyle.color));

    int number = 0;
    for (int i = 0; i < entries.size(); ++i) {
        if (!entries[i].includeInToc)
            continue;
        ++number;

        cursor.insertBlock();
        QTextBlockFormat lineBlockFormat;
        lineBlockFormat.setTabPositions({ rightTab });
        lineBlockFormat.setTopMargin(4.0);
        cursor.setBlockFormat(lineBlockFormat);
        cursor.setCharFormat(lineFormat);

        const QString pageText = (i < pageNumbers.size() && pageNumbers[i] >= 0) ? QString::number(pageNumbers[i]) : QString();
        cursor.insertText(QStringLiteral("%1. %2\t%3").arg(number).arg(entries[i].title, pageText));
    }

    return doc;
}

// Which physical page (within contentDoc's own pagination, 0-based) an
// anchor position falls on.
int localPageIndexForPosition(QTextDocument &doc, int position)
{
    const double pageHeight = doc.pageSize().height();
    if (pageHeight <= 0.0)
        return 0;
    const QTextBlock block = doc.findBlock(position);
    const QRectF rect = doc.documentLayout()->blockBoundingRect(block);
    return static_cast<int>(rect.top() / pageHeight);
}

// Draws every page of `doc` (already sized via setPageSize()) into
// `painter`/`writer`, one PDF page each -- `beginPage` is called before
// each (including the first), and `afterPage()` after (returning false to
// stop before the next page -- checked here, not left to the caller, so a
// cancellation mid-way through a multi-page table of contents or the
// manuscript itself actually stops drawing instead of finishing every
// remaining page regardless), so the caller can insert its own
// newPage()/footer/progress-report bookkeeping uniformly across the
// cover/TOC/content sections.
template <typename BeginPage, typename AfterPage>
void drawDocumentPages(QPainter &painter, QTextDocument &doc, const QRectF &contentRect,
                        BeginPage &&beginPage, AfterPage &&afterPage)
{
    const double pageHeight = contentRect.height();
    const int pageCount = doc.pageCount();

    for (int i = 0; i < pageCount; ++i) {
        beginPage();

        painter.save();
        painter.setClipRect(contentRect);
        painter.translate(contentRect.left(), contentRect.top() - i * pageHeight);

        QAbstractTextDocumentLayout::PaintContext ctx;
        ctx.clip = QRectF(0.0, i * pageHeight, contentRect.width(), pageHeight);
        doc.documentLayout()->draw(&painter, ctx);

        painter.restore();

        if (!afterPage())
            return;
    }
}

}

bool PdfExporter::generate(const Book &book, const BookSettings::PdfSettings &settings,
                            const QString &imagesRootDir, const QString &outputPath, QString *errorMessage,
                            const PdfProgressCallback &onProgress)
{
    auto fail = [errorMessage, &outputPath](const QString &reason) {
        if (errorMessage)
            *errorMessage = reason;
        QFile::remove(outputPath); // never leave a truncated/invalid .pdf behind
        return false;
    };

    try {
        QFile::remove(outputPath);

        QPdfWriter writer(outputPath);
        // 72 DPI makes one device unit exactly one point, so every
        // coordinate used below (page/content rect, font point sizes,
        // QTextDocument's own coordinate space) can be treated as the same
        // unit throughout, with no conversion factor to track.
        writer.setResolution(72);
        writer.setTitle(book.title());
        writer.setCreator(QStringLiteral("StoryMaker"));
        if (!book.author().isEmpty())
            writer.setAuthor(book.author());

        writer.setPageSize(QPageSize(pageSizeIdFromString(settings.pageFormat)));
        writer.setPageOrientation(settings.horizontal ? QPageLayout::Landscape : QPageLayout::Portrait);
        // Deliberately zero device margins, with settings.margins applied by
        // hand below instead of via setPageMargins(): QPdfWriter (like
        // QPrinter in its default "not full page" mode) maps the QPainter's
        // own (0,0) origin -- and width()/height() -- to the margin-INSET
        // printable rect whenever non-zero page margins are set, so every
        // absolute coordinate drawn below (which assumes (0,0) is the true
        // physical page corner) would silently have the margin applied
        // *twice*: once by the device, once by this file's own contentRect
        // math. That double-application is exactly what pushed a page's
        // last ~bottomMargin worth of content off the paintable device
        // entirely (silently dropped, not wrapped to the next page) and
        // left the footer positioned beyond the device's own bounds,
        // invisible. Keeping the device at zero margins makes its
        // coordinate space equal the full physical page, matching what the
        // rest of this function assumes.
        writer.setPageMargins(QMarginsF(0, 0, 0, 0), QPageLayout::Point);

        const QRectF fullPageRect = writer.pageLayout().paintRect(QPageLayout::Point);
        const QRectF contentRect(fullPageRect.left() + settings.margins.leftPoints,
                                  fullPageRect.top() + settings.margins.topPoints,
                                  fullPageRect.width() - settings.margins.leftPoints - settings.margins.rightPoints,
                                  fullPageRect.height() - settings.margins.topPoints - settings.margins.bottomPoints);
        if (contentRect.width() <= 0.0 || contentRect.height() <= 0.0)
            return fail(QCoreApplication::translate("PdfExporter", "The page margins leave no room for content."));

        // --- Pass 1: lay out the manuscript to learn where each item's
        // heading falls, without writing anything to the PDF yet. ---
        QVector<ManuscriptEntry> entries;
        std::unique_ptr<QTextDocument> contentDoc(buildContentDocument(book, settings, entries));
        contentDoc->setPageSize(contentRect.size());
        const int contentPageCount = contentDoc->pageCount();

        // --- Pass 2: build the table of contents against those page
        // numbers, offset by however many pages the TOC itself will take --
        // which depends on its own content, hence the up-to-two-round
        // stabilization (see the class doc comment). ---
        std::unique_ptr<QTextDocument> tocDoc;
        int tocPageCount = 0;
        if (settings.appendIndex) {
            QVector<int> placeholderPageNumbers(entries.size(), -1);
            tocDoc.reset(buildTocDocument(entries, placeholderPageNumbers, settings, contentRect.width()));
            tocDoc->setPageSize(contentRect.size());
            tocPageCount = tocDoc->pageCount();

            for (int attempt = 0; attempt < 2; ++attempt) {
                QVector<int> pageNumbers;
                pageNumbers.reserve(entries.size());
                const int firstContentPage = 1 + tocPageCount + 1;
                for (const ManuscriptEntry &entry : entries)
                    pageNumbers.append(firstContentPage + localPageIndexForPosition(*contentDoc, entry.anchorPosition));

                tocDoc.reset(buildTocDocument(entries, pageNumbers, settings, contentRect.width()));
                tocDoc->setPageSize(contentRect.size());
                const int newTocPageCount = tocDoc->pageCount();
                if (newTocPageCount == tocPageCount)
                    break;
                tocPageCount = newTocPageCount;
            }
        }

        const int totalPages = 1 + tocPageCount + contentPageCount;
        int pagesWritten = 0;
        bool cancelled = false;

        QPainter painter(&writer);
        bool isFirstPdfPage = true;

        auto beginPage = [&] {
            if (!isFirstPdfPage)
                writer.newPage();
            isFirstPdfPage = false;
        };
        // Returns false once cancelled, so drawDocumentPages()'s per-page
        // loop (and the cover-vs-TOC-vs-content section gating below) both
        // stop at the next opportunity rather than finishing regardless.
        auto reportPage = [&] {
            ++pagesWritten;
            if (onProgress && !onProgress(pagesWritten, totalPages))
                cancelled = true;
            return !cancelled;
        };

        // --- Cover page: real image if settings.coverPath resolves to a
        // valid image, otherwise title/author/creation-date/about, stacked
        // and centered -- unlike the C# renderer, both the image and the
        // about/blurb text are genuinely drawn here (see class doc
        // comment). No footer on this page, matching the C# layout. ---
        beginPage();
        {
            painter.save();
            painter.setClipRect(contentRect);

            bool drewImage = false;
            if (!settings.coverPath.isEmpty()) {
                const QString absoluteCoverPath = QFileInfo(settings.coverPath).isRelative()
                    ? imagesRootDir + QLatin1Char('/') + settings.coverPath
                    : settings.coverPath;
                const QPixmap pixmap(absoluteCoverPath);
                if (!pixmap.isNull()) {
                    QSizeF scaled = pixmap.size();
                    scaled.scale(contentRect.size(), Qt::KeepAspectRatio);
                    QRectF imageRect(QPointF(0, 0), scaled);
                    imageRect.moveCenter(contentRect.center());
                    painter.drawPixmap(imageRect.toRect(), pixmap);
                    drewImage = true;
                }
            }

            if (!drewImage) {
                struct CoverLine { QString text; QFont font; QColor color; Qt::Alignment align; };
                QVector<CoverLine> lines;
                lines.append({ book.title(), fontForStyle(settings.titleStyle), parseColor(settings.titleStyle.color),
                                alignmentForStyle(settings.titleStyle.textAlign) });
                if (!book.author().isEmpty()) {
                    lines.append({ QCoreApplication::translate("PdfExporter", "by %1").arg(book.author()),
                                    fontForStyle(settings.bodyStyle), parseColor(settings.bodyStyle.color), Qt::AlignHCenter });
                }
                if (settings.showCreationDate && book.createdAt().isValid()) {
                    lines.append({ QCoreApplication::translate("PdfExporter", "Created on %1")
                                        .arg(QLocale::system().toString(book.createdAt().date(), QLocale::LongFormat)),
                                    fontForStyle(settings.bodyStyle), parseColor(settings.bodyStyle.color), Qt::AlignHCenter });
                }
                if (!book.about().isEmpty()) {
                    lines.append({ book.about(), fontForStyle(settings.bodyStyle), parseColor(settings.bodyStyle.color),
                                    Qt::AlignHCenter });
                }

                // Measure first (without drawing) so the whole stack can be
                // vertically centered, matching the C# cover's AlignMiddle.
                QVector<QRectF> bounds;
                double totalHeight = 0.0;
                constexpr double kGap = 14.0;
                for (const CoverLine &line : lines) {
                    painter.setFont(line.font);
                    const QRectF rect = painter.boundingRect(
                        QRectF(0, 0, contentRect.width(), 0), Qt::TextWordWrap | line.align, line.text);
                    bounds.append(rect);
                    totalHeight += rect.height() + kGap;
                }
                totalHeight = qMax(0.0, totalHeight - kGap);

                double y = contentRect.top() + qMax(0.0, (contentRect.height() - totalHeight) / 2.0);
                for (int i = 0; i < lines.size(); ++i) {
                    painter.setFont(lines[i].font);
                    painter.setPen(lines[i].color);
                    const QRectF rect(contentRect.left(), y, contentRect.width(), bounds[i].height());
                    painter.drawText(rect, Qt::TextWordWrap | lines[i].align, lines[i].text);
                    y += bounds[i].height() + kGap;
                }
            }

            painter.restore();
        }
        reportPage();

        // --- Table of contents (only if settings.appendIndex and not
        // cancelled) -- no footer, matching the C# layout. ---
        if (!cancelled && tocDoc) {
            drawDocumentPages(painter, *tocDoc, contentRect, beginPage, [&] {
                return reportPage();
            });
        }

        // --- Manuscript content, with a footer on every page. ---
        if (!cancelled) {
            int contentPageIndex = 0;
            drawDocumentPages(painter, *contentDoc, contentRect, beginPage, [&] {
                const int pdfPageNumber = 1 + tocPageCount + contentPageIndex + 1;
                const QString text = footerText(pdfPageNumber, totalPages, settings.pageNumberStyle);
                if (!text.isEmpty()) {
                    painter.save();
                    QFont footerFont(settings.bodyStyle.fontFamily, qMax(8, settings.bodyStyle.fontPointSize - 2));
                    painter.setFont(footerFont);
                    painter.setPen(parseColor(settings.bodyStyle.color));
                    const QRectF footerRect(contentRect.left(), contentRect.bottom() + 8.0, contentRect.width(), 20.0);
                    painter.drawText(footerRect, Qt::AlignHCenter, text);
                    painter.restore();
                }
                ++contentPageIndex;
                return reportPage();
            });
        }

        painter.end();

        if (cancelled)
            return fail(QCoreApplication::translate("PdfExporter", "Cancelled."));

        if (!QFile::exists(outputPath))
            return fail(QCoreApplication::translate("PdfExporter", "Could not create the PDF file at \"%1\".").arg(outputPath));

        return true;
    } catch (const std::exception &ex) {
        return fail(QCoreApplication::translate("PdfExporter", "Unexpected error while generating the PDF: %1")
            .arg(QString::fromUtf8(ex.what())));
    } catch (...) {
        return fail(QCoreApplication::translate("PdfExporter", "Unexpected error while generating the PDF."));
    }
}
