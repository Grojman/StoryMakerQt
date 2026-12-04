#include "PdfLayout.h"

#include "../../models/Book.h"
#include "../../models/BookItem.h"
#include "../../models/items/Interstitial.h"
#include "../../widgets/RichTextShortcuts.h"
#include "../hyphenator/Hyphenator.h"

#include <QAbstractTextDocumentLayout>
#include <QCoreApplication>
#include <QDate>
#include <QFileInfo>
#include <QFontMetricsF>
#include <QHash>
#include <QImage>
#include <QImageReader>
#include <QLocale>
#include <QPageSize>
#include <QPainter>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTextFrame>
#include <QTextLayout>
#include <QTextList>

#include <algorithm>
#include <limits>

namespace {

// Block/frame property marking what a block is for, set while the
// manuscript document is built and read back by pagination.
constexpr int kRoleProperty = QTextFormat::UserProperty + 1;
enum Role
{
    RoleBody = 0,
    RoleHeading,    // an item's own title
    RoleSubheading, // a Markdown heading inside an item's text
    RoleSceneBreak,
    RoleCollapsed,  // zero-height helper block around a drop cap
    RoleFloat,      // (Line only) a drop cap's floating frame
    RoleDropCapFrame,
};

QString tr(const char *text)
{
    return QCoreApplication::translate("PdfExporter", text);
}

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
        return tr("Page %1 of %2").arg(pageNumber).arg(totalPages);
    case BookSettings::PdfPageNumberStyle::Dashed:
        return QStringLiteral("— %1 —").arg(pageNumber);
    }
    return QStringLiteral("— %1 —").arg(pageNumber);
}

// A paragraph that is nothing but a scene-break mark: "***", "* * *", "#",
// "~", "⁂", ... A lone dash is left alone: it is more likely dialogue.
bool isSceneBreakText(const QString &trimmed)
{
    if (trimmed.isEmpty() || trimmed.size() > 15)
        return false;
    if (trimmed == QStringLiteral("-") || trimmed == QStringLiteral("–") || trimmed == QStringLiteral("—"))
        return false;
    static const QString allowed = QStringLiteral("*#~-–—_•·⁂❦❧✱✻✽+=§");
    for (const QChar ch : trimmed) {
        if (!ch.isSpace() && !allowed.contains(ch))
            return false;
    }
    return true;
}

QFont smallerFont(const QFont &font, double by)
{
    QFont result = font;
    result.setPointSizeF(qMax(7.0, font.pointSizeF() - by));
    return result;
}

// Qt lays out a frame's fixed width scaled by the device's dpi over 96
// (its height, oddly, not). Measured once on a throwaway document rather
// than assumed, and divided back out.
double frameWidthCorrection()
{
    static const double correction = [] {
        QTextDocument doc;
        doc.documentLayout()->setPaintDevice(const_cast<QPaintDevice *>(pdfLayoutDevice()));
        doc.setDocumentMargin(0.0);
        doc.setTextWidth(1000.0);
        QTextFrameFormat format;
        format.setPosition(QTextFrameFormat::FloatLeft);
        format.setWidth(QTextLength(QTextLength::FixedLength, 100.0));
        format.setHeight(QTextLength(QTextLength::FixedLength, 10.0));
        format.setMargin(0.0);
        format.setPadding(0.0);
        format.setBorder(0.0);
        QTextCursor cursor(&doc);
        QTextFrame *frame = cursor.insertFrame(format);
        const double width = doc.documentLayout()->frameBoundingRect(frame).width();
        return width > 0.0 ? 100.0 / width : 1.0;
    }();
    return correction;
}

struct StackLine
{
    QString text;
    QFont font;
    QColor color;
    Qt::Alignment alignment = Qt::AlignHCenter;
    double gapBefore = 0.0;
};

double stackHeight(const QVector<StackLine> &lines, double width)
{
    double height = 0.0;
    for (const StackLine &line : lines) {
        if (line.text.isEmpty())
            continue;
        height += line.gapBefore + pdfDrawText(nullptr, line.text, line.font, line.color, line.alignment, {}, width);
    }
    return height;
}

void drawStack(QPainter &painter, const QVector<StackLine> &lines, double left, double top, double width)
{
    double y = top;
    for (const StackLine &line : lines) {
        if (line.text.isEmpty())
            continue;
        y += line.gapBefore;
        y += pdfDrawText(&painter, line.text, line.font, line.color, line.alignment, QPointF(left, y), width);
    }
}

}

// --- Free helpers --------------------------------------------------------

QFont pdfFontForStyle(const BookSettings::PdfTextStyle &style)
{
    QStringList families;
    for (QString family : style.fontFamily.split(QLatin1Char(','))) {
        family = family.trimmed();
        if (family.size() >= 2 && (family.startsWith(QLatin1Char('"')) || family.startsWith(QLatin1Char('\''))))
            family = family.mid(1, family.size() - 2);
        if (!family.isEmpty())
            families.append(family);
    }
    if (families.isEmpty())
        families.append(QStringLiteral("serif"));

    QFont font;
    font.setFamilies(families);
    font.setStyleHint(QFont::Serif);
    font.setPointSizeF(style.fontPointSize);
    font.setBold(style.bold);
    font.setItalic(style.italic);
    return font;
}

QSizeF pdfTrimSizePoints(const BookSettings::PdfSettings &settings)
{
    QSizeF size = settings.pageFormat == QStringLiteral("Custom")
        ? QSizeF(PdfUnits::mmToPoints(settings.customWidthMm), PdfUnits::mmToPoints(settings.customHeightMm))
        : QPageSize(pageSizeIdFromString(settings.pageFormat)).size(QPageSize::Point);
    if (settings.horizontal)
        size.transpose();
    return size;
}

const QPaintDevice *pdfLayoutDevice()
{
    static const QImage device = [] {
        QImage image(1, 1, QImage::Format_RGB32);
        const int dotsPerMeter = qRound(72.0 / 0.0254);
        image.setDotsPerMeterX(dotsPerMeter);
        image.setDotsPerMeterY(dotsPerMeter);
        return image;
    }();
    return &device;
}

double pdfDrawText(QPainter *painter, const QString &text, const QFont &font, const QColor &color,
                   Qt::Alignment alignment, const QPointF &topLeft, double width)
{
    QString laidOut = text;
    laidOut.replace(QLatin1Char('\n'), QChar::LineSeparator);

    QTextLayout layout(laidOut, font, const_cast<QPaintDevice *>(pdfLayoutDevice()));
    QTextOption option(alignment);
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    option.setUseDesignMetrics(true);
    layout.setTextOption(option);

    double y = 0.0;
    layout.beginLayout();
    for (QTextLine line = layout.createLine(); line.isValid(); line = layout.createLine()) {
        line.setLineWidth(width);
        line.setPosition(QPointF(0.0, y));
        y += line.height();
    }
    layout.endLayout();

    if (painter) {
        painter->save();
        painter->setPen(color);
        layout.draw(painter, topLeft);
        painter->restore();
    }
    return y;
}

// --- PdfLayout -----------------------------------------------------------

PdfLayout::PdfLayout(const Book &book, const BookSettings::PdfSettings &settings, const QString &imagesRootDir)
    : m_book(book)
    , m_settings(settings)
    , m_imagesRootDir(imagesRootDir)
{
}

PdfLayout::~PdfLayout() = default;

bool PdfLayout::build(QString *errorMessage)
{
    m_trimSize = pdfTrimSizePoints(m_settings);
    m_bleed = PdfUnits::mmToPoints(qMax(0.0, m_settings.bleedMm));
    const BookSettings::PdfMargins &margins = m_settings.margins;
    m_contentWidth = m_trimSize.width() - margins.leftPoints - margins.rightPoints;
    m_contentHeight = m_trimSize.height() - margins.topPoints - margins.bottomPoints;
    if (m_contentWidth <= 0.0 || m_contentHeight <= 0.0) {
        if (errorMessage)
            *errorMessage = tr("The page margins leave no room for content.");
        return false;
    }

    m_hyphenator.reset();
    m_hyphenationProblem.clear();
    if (m_settings.hyphenate) {
        auto hyphenator = std::make_unique<Hyphenator>();
        if (!m_settings.hyphenationLanguage.isEmpty() && hyphenator->loadLanguage(m_settings.hyphenationLanguage)) {
            m_hyphenator = std::move(hyphenator);
        } else {
            m_hyphenationProblem = m_settings.hyphenationLanguage.isEmpty()
                ? tr("Hyphenation is on but no hyphenation language is chosen, so the text was not hyphenated.")
                : tr("No hyphenation dictionary for \"%1\" was found, so the text was not hyphenated.")
                      .arg(m_settings.hyphenationLanguage);
        }
    }

    buildContent();
    m_contentSlices = paginate(collectLines(*m_content, true));

    QVector<Slice> tocSlices;
    m_toc.reset();
    if (m_settings.appendIndex) {
        m_toc.reset(buildToc(QVector<int>(m_entries.size(), -1)));
        tocSlices = paginate(collectLines(*m_toc, false));

        // Page numbers depend on how long the table of contents is, which
        // (rarely) depends on the page numbers: repeat until it settles.
        for (int attempt = 0; attempt < 3; ++attempt) {
            assemble(tocSlices);
            QVector<int> numbers;
            numbers.reserve(m_entries.size());
            for (const Entry &entry : std::as_const(m_entries))
                numbers.append(entry.firstPage >= 0 ? entry.firstPage + 1 : -1);
            m_toc.reset(buildToc(numbers));
            const QVector<Slice> settled = paginate(collectLines(*m_toc, false));
            const bool same = settled.size() == tocSlices.size();
            tocSlices = settled;
            if (same)
                break;
        }
    }
    assemble(tocSlices);

    m_images.clear();
    if (!m_settings.printFrontMatter && !m_settings.coverPath.isEmpty()) {
        const QString path = QFileInfo(m_settings.coverPath).isRelative()
            ? m_imagesRootDir + QLatin1Char('/') + m_settings.coverPath
            : m_settings.coverPath;
        const QSize pixels = QImageReader(path).size();
        if (pixels.isValid()) {
            QSizeF drawn = pixels;
            drawn.scale(QSizeF(m_contentWidth, m_contentHeight), Qt::KeepAspectRatio);
            m_images.append({ tr("Cover image"), pixels, drawn });
        }
    }

    return true;
}

QRectF PdfLayout::contentRect(int index) const
{
    const BookSettings::PdfMargins &margins = m_settings.margins;
    double left = margins.leftPoints;
    if (m_settings.mirrorMargins && !isRightHandPage(index))
        left = margins.rightPoints; // left-hand page: the outside margin is on the left
    return QRectF(m_bleed + left, m_bleed + margins.topPoints, m_contentWidth, m_contentHeight);
}

void PdfLayout::setUpDocument(QTextDocument &doc) const
{
    doc.documentLayout()->setPaintDevice(const_cast<QPaintDevice *>(pdfLayoutDevice()));
    doc.setDocumentMargin(0.0);
    QTextOption option = doc.defaultTextOption();
    option.setUseDesignMetrics(true);
    doc.setDefaultTextOption(option);
    doc.setDefaultFont(pdfFontForStyle(m_settings.bodyStyle));
    doc.setTextWidth(m_contentWidth);
}

// --- Building the manuscript ----------------------------------------------

void PdfLayout::buildContent()
{
    m_entries.clear();
    m_dropCaps.clear();
    m_content = std::make_unique<QTextDocument>();
    setUpDocument(*m_content);

    const bool print = m_settings.printFrontMatter;
    const QFont headingFont = pdfFontForStyle(m_settings.headingStyle);
    const QColor headingColor = parseColor(m_settings.headingStyle.color);
    const Qt::Alignment headingAlign = alignmentForStyle(m_settings.headingStyle.textAlign);

    QTextCursor cursor(m_content.get());
    bool isFirstItem = true;
    for (const auto &itemPtr : m_book.items()) {
        const BookItem *item = itemPtr.get();
        const auto *interstitial = dynamic_cast<const Interstitial *>(item);
        const Interstitial::Kind kind = interstitial ? interstitial->kind() : Interstitial::Kind::Custom;

        Entry entry;
        // An interstitial's printed heading is its title (computed for a
        // Part: "Part 2"); name() is only its label in the manuscript list.
        entry.title = interstitial && !interstitial->title().trimmed().isEmpty() ? interstitial->title() : item->name();
        entry.inToc = !interstitial || interstitial->includeInTableOfContents();
        entry.numbered = !interstitial || interstitial->includeInPageNumbering();
        entry.isPart = interstitial && kind == Interstitial::Kind::Part;
        entry.headingOmitted = print && interstitial
            && (kind == Interstitial::Kind::Dedication || kind == Interstitial::Kind::Epigraph);
        const bool chapterLike = !interstitial || kind == Interstitial::Kind::Prologue
            || kind == Interstitial::Kind::Foreword || kind == Interstitial::Kind::Afterword;

        if (!isFirstItem)
            cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());
        isFirstItem = false;
        entry.startPosition = cursor.position();

        if (!entry.headingOmitted) {
            QTextBlockFormat headingBlock;
            headingBlock.setAlignment(entry.isPart && print ? Qt::AlignHCenter : headingAlign);
            headingBlock.setBottomMargin(qMax(m_settings.paragraphSpacingPoints,
                                              m_settings.headingStyle.fontPointSize * 0.75));
            headingBlock.setProperty(kRoleProperty, RoleHeading);
            cursor.setBlockFormat(headingBlock);

            QTextCharFormat headingChars;
            headingChars.setFont(headingFont);
            headingChars.setForeground(headingColor);
            cursor.setCharFormat(headingChars);
            cursor.insertText(entry.title);
            cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());
        }

        const int bodyStart = cursor.position();
        const QString markdown = item->reviewContent();
        if (!markdown.trimmed().isEmpty()) {
            QTextDocument itemDoc;
            setUpDocument(itemDoc);
            itemDoc.setMarkdown(escapeMarkdownAngleBracketHazard(markdown));
            formatBody(itemDoc, 0, entry.headingOmitted);
            if (m_hyphenator)
                hyphenateDocument(itemDoc);
            if (chapterLike && m_settings.chapterOpening == BookSettings::PdfChapterOpening::SmallCaps)
                applySmallCapsOpening(itemDoc);

            cursor.insertFragment(QTextDocumentFragment(&itemDoc));
            // A fragment's first block merges into the cursor's block and
            // takes its format, so the formatting is applied once more here.
            formatBody(*m_content, bodyStart, entry.headingOmitted);

            if (chapterLike && m_settings.chapterOpening == BookSettings::PdfChapterOpening::DropCap) {
                insertDropCap(bodyStart);
                cursor.movePosition(QTextCursor::End);
            }
        }

        m_entries.append(entry);
    }
}

// Alignment, indent, spacing and color for every block from `from` to the
// end of `doc`, plus scene-break handling.
void PdfLayout::formatBody(QTextDocument &doc, int from, bool centered) const
{
    const Qt::Alignment bodyAlign = centered ? Qt::AlignHCenter : alignmentForStyle(m_settings.bodyStyle.textAlign);
    const QColor bodyColor = parseColor(m_settings.bodyStyle.color);
    const double spacing = m_settings.paragraphSpacingPoints;
    const QString &mark = m_settings.sceneBreakMark;

    QTextCharFormat colorFormat;
    colorFormat.setForeground(bodyColor);

    bool afterBreak = true; // the first paragraph comes right after the heading
    for (QTextBlock block = doc.findBlock(from); block.isValid(); block = block.next()) {
        QTextBlockFormat format = block.blockFormat();
        const QString trimmed = block.text().trimmed();
        QTextCursor cursor(block);

        const bool rule = format.hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth);
        const bool emptyHeading = format.headingLevel() > 0 && trimmed.isEmpty(); // a lone "#"
        if (format.intProperty(kRoleProperty) == RoleSceneBreak || rule || emptyHeading
            || isSceneBreakText(trimmed)) {
            format.clearProperty(QTextFormat::BlockTrailingHorizontalRulerWidth);
            format.setHeadingLevel(0);
            format.setAlignment(Qt::AlignHCenter);
            format.setTextIndent(0.0);
            const double gap = m_settings.bodyStyle.fontPointSize * 0.6;
            format.setTopMargin(spacing + gap);
            format.setBottomMargin(gap);
            format.setProperty(kRoleProperty, RoleSceneBreak);
            cursor.setBlockFormat(format);
            if (!mark.isEmpty() && block.text() != mark) {
                cursor.movePosition(QTextCursor::StartOfBlock);
                cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
                QTextCharFormat markFormat;
                markFormat.setForeground(bodyColor);
                cursor.insertText(mark, markFormat);
            }
            afterBreak = true;
            continue;
        }

        if (format.headingLevel() > 0) {
            format.setTextIndent(0.0);
            format.setProperty(kRoleProperty, RoleSubheading);
            cursor.setBlockFormat(format);
            cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            cursor.mergeCharFormat(colorFormat);
            afterBreak = true;
            continue;
        }

        format.setAlignment(bodyAlign);
        format.setTextIndent(centered || (m_settings.noIndentAfterBreaks && afterBreak)
                                 ? 0.0
                                 : m_settings.firstLineIndentPoints);
        format.setTopMargin(spacing);
        cursor.setBlockFormat(format);
        cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        cursor.mergeCharFormat(colorFormat);

        if (!trimmed.isEmpty())
            afterBreak = false;
    }
}

// Inserts a soft hyphen at every hyphenation point of every word in the
// body text. Headings, scene breaks and link text are left alone, and so
// are words in capitals (acronyms).
void PdfLayout::hyphenateDocument(QTextDocument &doc) const
{
    const int minLength = m_hyphenator->leftMin() + m_hyphenator->rightMin();
    QTextCursor cursor(&doc);
    cursor.beginEditBlock();

    // Back to front, so inserting never moves a position still to be used.
    for (QTextBlock block = doc.lastBlock(); block.isValid(); block = block.previous()) {
        const QTextBlockFormat format = block.blockFormat();
        const int role = format.intProperty(kRoleProperty);
        if (role != RoleBody || format.headingLevel() > 0)
            continue;

        const QString text = block.text();
        QVector<int> inserts;
        int i = 0;
        while (i < text.size()) {
            if (!text.at(i).isLetter()) {
                ++i;
                continue;
            }
            const int start = i;
            while (i < text.size() && (text.at(i).isLetter() || text.at(i).isMark()))
                ++i;
            const QString word = text.mid(start, i - start);
            if (word.size() < minLength || word == word.toUpper())
                continue;

            const QVector<int> points = m_hyphenator->hyphenationPoints(word);
            if (points.isEmpty())
                continue;
            QTextCursor probe(&doc);
            probe.setPosition(block.position() + start + 1);
            if (probe.charFormat().isAnchor())
                continue;
            for (int point : points)
                inserts.append(block.position() + start + point);
        }

        for (auto it = inserts.crbegin(); it != inserts.crend(); ++it) {
            cursor.setPosition(*it);
            cursor.insertText(QString(QChar(0x00AD)));
        }
    }

    cursor.endEditBlock();
}

// Sets the first line of the first paragraph in small capitals. Small
// capitals change the line's width, so the line is measured, set, and
// measured again until it stops moving.
void PdfLayout::applySmallCapsOpening(QTextDocument &doc) const
{
    QTextBlock block = doc.begin();
    for (; block.isValid(); block = block.next()) {
        const QTextBlockFormat format = block.blockFormat();
        if (format.intProperty(kRoleProperty) == RoleBody && format.headingLevel() == 0 && !block.textList()
            && !block.text().trimmed().isEmpty())
            break;
    }
    if (!block.isValid())
        return;

    int appliedLength = -1;
    for (int pass = 0; pass < 3; ++pass) {
        doc.documentLayout()->blockBoundingRect(block); // makes sure the block is laid out
        const QTextLayout *layout = block.layout();
        if (!layout || layout->lineCount() == 0)
            return;

        // Up to the end of the first line, never stopping mid-word (the
        // line may end at a soft hyphen).
        const QString text = block.text();
        int length = layout->lineAt(0).textLength();
        while (length < text.size() && (text.at(length).isLetter() || text.at(length) == QChar(0x00AD)))
            ++length;
        if (length == appliedLength)
            break;

        QTextCursor cursor(block);
        cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        QTextCharFormat mixed;
        mixed.setFontCapitalization(QFont::MixedCase);
        cursor.mergeCharFormat(mixed);

        cursor.setPosition(block.position());
        cursor.setPosition(block.position() + length, QTextCursor::KeepAnchor);
        QTextCharFormat smallCaps;
        smallCaps.setFontCapitalization(QFont::SmallCaps);
        cursor.mergeCharFormat(smallCaps);
        appliedLength = length;
    }
}

// A drop cap is a floating frame at the start of the first paragraph that
// only reserves room -- its width, and the height of dropCapLines lines --
// so the text wraps around it. The letter itself is drawn by paintSlice(),
// lined up exactly with the first line's capitals and the last wrapped
// line's baseline, which Qt's own frame layout can't do.
void PdfLayout::insertDropCap(int from)
{
    QTextBlock block = m_content->findBlock(from);
    for (; block.isValid(); block = block.next()) {
        const QTextBlockFormat format = block.blockFormat();
        if (format.intProperty(kRoleProperty) != RoleBody || format.headingLevel() > 0)
            return; // the text opens with something other than a paragraph
        if (!block.text().trimmed().isEmpty())
            break;
    }
    if (!block.isValid() || block.textList())
        return;

    // Opening quotes/marks go with the letter; a paragraph opening with a
    // dash (dialogue) gets no drop cap.
    const QString text = block.text();
    static const QString openers = QStringLiteral("«“‘\"'¿¡([");
    int count = 0;
    while (count < text.size() && openers.contains(text.at(count)))
        ++count;
    if (count >= text.size() || !text.at(count).isLetterOrNumber())
        return;
    ++count;
    while (count < text.size() && (text.at(count).isMark() || text.at(count) == QChar(0x00AD)))
        ++count;
    if (text.mid(count).trimmed().isEmpty())
        return;
    const QString letters = text.left(count).remove(QChar(0x00AD));

    m_content->documentLayout()->blockBoundingRect(block); // lay it out to measure a line
    const QFont bodyFont = pdfFontForStyle(m_settings.bodyStyle);
    const QFontMetricsF metrics(bodyFont, const_cast<QPaintDevice *>(pdfLayoutDevice()));
    const double lineHeight = (block.layout() && block.layout()->lineCount() > 0)
        ? block.layout()->lineAt(0).height()
        : metrics.lineSpacing();
    if (metrics.capHeight() <= 0.0 || lineHeight <= 0.0)
        return;

    const int lines = qBound(2, m_settings.dropCapLines, 6);
    QFont capFont = bodyFont;
    capFont.setPointSizeF(bodyFont.pointSizeF() * ((lines - 1) * lineHeight + metrics.capHeight()) / metrics.capHeight());
    const QFontMetricsF capMetrics(capFont, const_cast<QPaintDevice *>(pdfLayoutDevice()));

    QTextBlockFormat paragraphFormat = block.blockFormat();
    const double topMargin = paragraphFormat.topMargin();
    paragraphFormat.setTextIndent(0.0);
    paragraphFormat.setTopMargin(0.0);

    QTextCursor cursor(block);
    cursor.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, count);
    cursor.removeSelectedText();
    cursor.setPosition(block.position());

    QTextFrameFormat frameFormat;
    frameFormat.setPosition(QTextFrameFormat::FloatLeft);
    // The glyph's real extent, not its advance: capitals like "A" reach
    // past their advance width.
    const double capWidth = qMax(capMetrics.horizontalAdvance(letters), capMetrics.tightBoundingRect(letters).right())
        + m_settings.bodyStyle.fontPointSize * 0.4;
    frameFormat.setWidth(QTextLength(QTextLength::FixedLength, capWidth * frameWidthCorrection()));
    // Anything between (lines - 1) and lines line-heights wraps exactly `lines` lines.
    frameFormat.setHeight(QTextLength(QTextLength::FixedLength, (lines - 0.5) * lineHeight));
    frameFormat.setMargin(0.0);
    frameFormat.setPadding(0.0);
    frameFormat.setBorder(0.0);
    frameFormat.setProperty(kRoleProperty, RoleDropCapFrame);
    QTextFrame *frame = cursor.insertFrame(frameFormat);

    QTextBlockFormat collapsed;
    collapsed.setLineHeight(0.0, QTextBlockFormat::FixedHeight);
    collapsed.setProperty(kRoleProperty, RoleCollapsed);

    // insertFrame() leaves an empty block before the frame: collapse it,
    // keeping the paragraph's space above.
    const QTextBlock before = m_content->findBlock(frame->firstPosition() - 1);
    QTextBlockFormat beforeFormat = collapsed;
    beforeFormat.setTopMargin(topMargin);
    QTextCursor(before).setBlockFormat(beforeFormat);
    QTextCursor(m_content->findBlock(frame->firstPosition())).setBlockFormat(collapsed);
    QTextCursor(m_content->findBlock(frame->lastPosition() + 1)).setBlockFormat(paragraphFormat);

    m_dropCaps.append({ frame, letters, capFont, parseColor(m_settings.bodyStyle.color) });
}

QTextDocument *PdfLayout::buildToc(const QVector<int> &pageNumbers) const
{
    auto *doc = new QTextDocument;
    setUpDocument(*doc);
    QTextCursor cursor(doc);

    QTextBlockFormat headingFormat;
    headingFormat.setAlignment(alignmentForStyle(m_settings.headingStyle.textAlign));
    headingFormat.setBottomMargin(qMax(m_settings.paragraphSpacingPoints * 2, double(m_settings.headingStyle.fontPointSize)));
    headingFormat.setProperty(kRoleProperty, RoleHeading);
    cursor.setBlockFormat(headingFormat);
    QTextCharFormat headingChars;
    headingChars.setFont(pdfFontForStyle(m_settings.headingStyle));
    headingChars.setForeground(parseColor(m_settings.headingStyle.color));
    cursor.setCharFormat(headingChars);
    cursor.insertText(tr("Table of Contents"));

    // Comfortably short of the actual content width: a right tab right at
    // the text width makes Qt's line breaker wrap the page number onto its
    // own line.
    QTextOption::Tab rightTab;
    rightTab.type = QTextOption::RightTab;
    rightTab.position = m_contentWidth - 24.0;

    QTextCharFormat lineChars;
    lineChars.setFont(pdfFontForStyle(m_settings.bodyStyle));
    lineChars.setForeground(parseColor(m_settings.bodyStyle.color));

    int number = 0;
    for (int i = 0; i < m_entries.size(); ++i) {
        if (!m_entries[i].inToc)
            continue;
        ++number;

        cursor.insertBlock();
        QTextBlockFormat lineFormat;
        lineFormat.setTabPositions({ rightTab });
        lineFormat.setTopMargin(4.0);
        cursor.setBlockFormat(lineFormat);
        cursor.setCharFormat(lineChars);

        const QString page = (i < pageNumbers.size() && pageNumbers[i] >= 0) ? QString::number(pageNumbers[i]) : QString();
        // A printed book's contents list titles only; the numbered list is
        // kept for the plain manuscript PDF.
        const QString title = m_settings.printFrontMatter
            ? m_entries[i].title
            : QStringLiteral("%1. %2").arg(number).arg(m_entries[i].title);
        cursor.insertText(title + QLatin1Char('\t') + page);
    }

    return doc;
}

// --- Pagination ------------------------------------------------------------

int PdfLayout::entryForPosition(int position) const
{
    int result = -1;
    for (int i = 0; i < m_entries.size(); ++i) {
        if (m_entries[i].startPosition <= position)
            result = i;
        else
            break;
    }
    return result;
}

QVector<PdfLayout::Line> PdfLayout::collectLines(QTextDocument &doc, bool withEntries) const
{
    QAbstractTextDocumentLayout *docLayout = doc.documentLayout();
    QVector<Line> lines;

    for (QTextBlock block = doc.begin(); block.isValid(); block = block.next()) {
        const QTextFrame *frame = doc.frameAt(block.position());
        if (frame && frame != doc.rootFrame() && frame->frameFormat().intProperty(kRoleProperty) == RoleDropCapFrame)
            continue;
        const int role = block.blockFormat().intProperty(kRoleProperty);
        if (role == RoleCollapsed)
            continue;

        const QRectF rect = docLayout->blockBoundingRect(block);
        const QTextLayout *layout = block.layout();
        if (!layout)
            continue;

        const int entry = withEntries ? entryForPosition(block.position()) : -1;
        const bool entryStartBlock = entry >= 0 && m_entries[entry].startPosition == block.position();
        const int count = layout->lineCount();
        for (int i = 0; i < count; ++i) {
            const QTextLine line = layout->lineAt(i);
            Line record;
            record.top = rect.top() + line.y();
            record.bottom = record.top + line.height();
            record.block = block.blockNumber();
            record.lineInBlock = i;
            record.linesInBlock = count;
            record.role = role;
            record.entry = entry;
            record.entryStart = entryStartBlock && i == 0;
            lines.append(record);
        }
    }

    if (withEntries) {
        for (const DropCap &cap : m_dropCaps) {
            const QRectF rect = docLayout->frameBoundingRect(cap.frame);
            Line record;
            record.top = rect.top();
            record.bottom = rect.bottom();
            record.role = RoleFloat;
            record.entry = entryForPosition(cap.frame->firstPosition());
            lines.append(record);
        }
    }

    // A drop cap's frame starts level with its paragraph's first line; it
    // sorts before it so the paragraph's lines stay together.
    std::stable_sort(lines.begin(), lines.end(), [](const Line &a, const Line &b) {
        if (qAbs(a.top - b.top) > 0.01)
            return a.top < b.top;
        return a.role == RoleFloat && b.role != RoleFloat;
    });
    return lines;
}

double PdfLayout::openingDrop(int entry) const
{
    if (entry < 0)
        return 0.0;
    const Entry &e = m_entries[entry];
    if (m_settings.printFrontMatter && e.isPart)
        return m_contentHeight * 0.3;
    if (e.headingOmitted)
        return m_contentHeight * 0.25;
    return qBound(0.0, PdfUnits::mmToPoints(m_settings.chapterDropMm), m_contentHeight * 0.6);
}

QVector<PdfLayout::Slice> PdfLayout::paginate(const QVector<Line> &lines) const
{
    QVector<Slice> slices;
    const int count = static_cast<int>(lines.size());
    int first = 0;
    while (first < count) {
        Slice slice;
        slice.yStart = lines[first].top;
        slice.entry = lines[first].entry;
        slice.opening = lines[first].entryStart;
        slice.yOffset = slice.opening ? openingDrop(slice.entry) : 0.0;
        const double available = qMax(1.0, m_contentHeight - slice.yOffset);

        // As many lines as fit, never past the start of the next item.
        int last = first;
        double bottom = lines[first].bottom;
        while (last + 1 < count && !lines[last + 1].entryStart) {
            const double nextBottom = qMax(bottom, lines[last + 1].bottom);
            if (nextBottom - slice.yStart > available + 0.01)
                break;
            ++last;
            bottom = nextBottom;
        }
        if (last + 1 < count && !lines[last + 1].entryStart)
            last = adjustBreak(lines, first, last);

        slice.yEnd = lines[first].bottom;
        for (int k = first; k <= last; ++k)
            slice.yEnd = qMax(slice.yEnd, lines[k].bottom);
        slices.append(slice);
        first = last + 1;
    }
    return slices;
}

// Moves a page break (after line `last`) earlier if it would strand a
// paragraph's first or last line, leave a heading or scene break at the
// bottom of the page, or cut through a drop cap. Returns the new last line.
int PdfLayout::adjustBreak(const QVector<Line> &lines, int first, int last) const
{
    auto firstOfBlock = [&lines](int k) {
        if (lines[k].block < 0)
            return k;
        int start = k;
        while (start > 0 && lines[start - 1].block == lines[k].block)
            --start;
        return start;
    };
    auto breakIsClean = [&lines, first](int k) {
        double bottom = -std::numeric_limits<double>::infinity();
        for (int m = first; m <= k; ++m)
            bottom = qMax(bottom, lines[m].bottom);
        return lines[k + 1].top >= bottom - 0.01;
    };

    int k = last;
    if (m_settings.widowOrphanControl) {
        const Line &end = lines[k];
        const Line &next = lines[k + 1];
        if (end.block >= 0 && end.block == next.block && end.linesInBlock >= 2) {
            const int blockFirst = firstOfBlock(k);
            const bool startedHere = blockFirst >= first;
            const int onPage = k - qMax(first, blockFirst) + 1;
            const int rest = end.linesInBlock - end.lineInBlock - 1;
            if (rest < 2 && onPage >= 3)
                k -= 2 - rest; // pull one more line over: two lines start the next page
            else if ((rest < 2 || onPage < 2) && startedHere && blockFirst > first)
                k = blockFirst - 1; // too short to split: move the whole paragraph
        }

        while (k >= first && (lines[k].role == RoleHeading || lines[k].role == RoleSubheading
                               || lines[k].role == RoleSceneBreak))
            k = firstOfBlock(k) - 1;
    }

    while (k >= first && !breakIsClean(k))
        --k;

    if (k < first) {
        // Nothing sensible fits: keep the plain break.
        k = last;
        while (k > first && !breakIsClean(k))
            --k;
    }
    return k;
}

void PdfLayout::assemble(const QVector<Slice> &tocSlices)
{
    m_pages.clear();
    for (Entry &entry : m_entries)
        entry.firstPage = -1;

    auto add = [this](PageKind kind, const Slice &slice = Slice()) {
        Page page;
        page.kind = kind;
        page.slice = slice;
        m_pages.append(page);
    };
    auto startOnRightHandPage = [this, &add] {
        if (m_pages.size() % 2 == 1)
            add(PageKind::Blank);
    };

    if (m_settings.printFrontMatter) {
        add(PageKind::HalfTitle);
        add(PageKind::Blank);
        add(PageKind::TitlePage);
        add(PageKind::Copyright);
    } else {
        add(PageKind::Cover);
    }

    if (!tocSlices.isEmpty()) {
        if (m_settings.chaptersStartOnRight)
            startOnRightHandPage();
        for (const Slice &slice : tocSlices)
            add(PageKind::Contents, slice);
    }

    for (const Slice &slice : std::as_const(m_contentSlices)) {
        if (slice.opening && slice.entry >= 0) {
            Entry &entry = m_entries[slice.entry];
            if (m_settings.chaptersStartOnRight || (m_settings.printFrontMatter && entry.isPart))
                startOnRightHandPage();
            if (entry.firstPage < 0)
                entry.firstPage = static_cast<int>(m_pages.size());
        }
        add(PageKind::Text, slice);
    }

    const int padTo = qMax(1, m_settings.padPageCountTo);
    while (m_pages.size() % padTo != 0)
        add(PageKind::Blank);
}

// --- Painting --------------------------------------------------------------

void PdfLayout::paintPage(QPainter &painter, int index) const
{
    if (index < 0 || index >= m_pages.size())
        return;

    const Page &page = m_pages[index];
    const QRectF content = contentRect(index);

    painter.save();
    switch (page.kind) {
    case PageKind::Blank:
        break;
    case PageKind::Cover:
        paintCoverPage(painter, content);
        break;
    case PageKind::HalfTitle:
        paintHalfTitle(painter, content);
        break;
    case PageKind::TitlePage:
        paintTitlePage(painter, content);
        break;
    case PageKind::Copyright:
        paintCopyrightPage(painter, content);
        break;
    case PageKind::Contents:
        if (m_toc)
            paintSlice(painter, *m_toc, page.slice, content, false);
        break;
    case PageKind::Text:
        paintSlice(painter, *m_content, page.slice, content, true);
        break;
    }
    paintHeaderAndFooter(painter, index, content);
    painter.restore();
}

void PdfLayout::paintSlice(QPainter &painter, QTextDocument &doc, const Slice &slice, const QRectF &content,
                           bool withDropCaps) const
{
    constexpr double kOverhang = 6.0; // italic overhang, hanging punctuation
    const double height = slice.yEnd - slice.yStart;

    painter.save();
    // Exactly this page's lines vertically: any slack would show the
    // edges of glyphs from the lines either side.
    painter.setClipRect(QRectF(content.left() - kOverhang, content.top() + slice.yOffset,
                               content.width() + 2 * kOverhang, height),
                        Qt::IntersectClip);
    painter.translate(content.left(), content.top() + slice.yOffset - slice.yStart);

    // Lines are drawn only if they fall inside this page's slice: the
    // half-point inset keeps the lines either side of it out.
    QAbstractTextDocumentLayout::PaintContext context;
    context.clip = QRectF(-kOverhang, slice.yStart + 0.5, content.width() + 2 * kOverhang, qMax(0.01, height - 1.0));
    context.palette.setColor(QPalette::Text, Qt::black);
    doc.documentLayout()->draw(&painter, context);

    if (withDropCaps) {
        QAbstractTextDocumentLayout *docLayout = doc.documentLayout();
        const QFontMetricsF bodyMetrics(pdfFontForStyle(m_settings.bodyStyle), const_cast<QPaintDevice *>(pdfLayoutDevice()));
        const int lines = qBound(2, m_settings.dropCapLines, 6);
        for (const DropCap &cap : m_dropCaps) {
            const QRectF frameRect = docLayout->frameBoundingRect(cap.frame);
            if (frameRect.top() < slice.yStart - 0.5 || frameRect.top() >= slice.yEnd)
                continue;
            const QTextBlock paragraph = doc.findBlock(cap.frame->lastPosition() + 1);
            const QTextLayout *layout = paragraph.layout();
            if (!layout || layout->lineCount() == 0)
                continue;

            const double paragraphTop = docLayout->blockBoundingRect(paragraph).top();
            const QTextLine firstLine = layout->lineAt(0);
            const QTextLine lastLine = layout->lineAt(qMin(lines - 1, layout->lineCount() - 1));
            const double baseline = paragraphTop + lastLine.y() + lastLine.ascent();
            const double capTop = paragraphTop + firstLine.y() + firstLine.ascent() - bodyMetrics.capHeight();

            // Exactly from the first line's capital height down to the last
            // wrapped line's baseline.
            QFont font = cap.font;
            const QFontMetricsF capMetrics(font, const_cast<QPaintDevice *>(pdfLayoutDevice()));
            if (capMetrics.capHeight() > 0.0)
                font.setPointSizeF(font.pointSizeF() * (baseline - capTop) / capMetrics.capHeight());

            QTextLayout capLayout(cap.letters, font, const_cast<QPaintDevice *>(pdfLayoutDevice()));
            capLayout.beginLayout();
            QTextLine capLine = capLayout.createLine();
            capLine.setPosition(QPointF(0.0, 0.0));
            capLayout.endLayout();
            painter.setPen(cap.color);
            capLayout.draw(&painter, QPointF(frameRect.left(), baseline - capLine.ascent()));
        }
    }

    painter.restore();
}

void PdfLayout::paintCoverPage(QPainter &painter, const QRectF &content) const
{
    painter.save();
    painter.setClipRect(content, Qt::IntersectClip);

    if (!m_settings.coverPath.isEmpty()) {
        const QString path = QFileInfo(m_settings.coverPath).isRelative()
            ? m_imagesRootDir + QLatin1Char('/') + m_settings.coverPath
            : m_settings.coverPath;
        const QImage image(path);
        if (!image.isNull()) {
            QSizeF scaled = image.size();
            scaled.scale(content.size(), Qt::KeepAspectRatio);
            QRectF imageRect(QPointF(0, 0), scaled);
            imageRect.moveCenter(content.center());
            painter.setRenderHint(QPainter::SmoothPixmapTransform);
            painter.drawImage(imageRect, image);
            painter.restore();
            return;
        }
    }

    const QFont bodyFont = pdfFontForStyle(m_settings.bodyStyle);
    const QColor bodyColor = parseColor(m_settings.bodyStyle.color);
    constexpr double kGap = 14.0;
    QVector<StackLine> lines;
    lines.append({ m_book.title(), pdfFontForStyle(m_settings.titleStyle), parseColor(m_settings.titleStyle.color),
                   alignmentForStyle(m_settings.titleStyle.textAlign), 0.0 });
    if (!m_book.author().isEmpty())
        lines.append({ tr("by %1").arg(m_book.author()), bodyFont, bodyColor, Qt::AlignHCenter, kGap });
    if (m_settings.showCreationDate && m_book.createdAt().isValid()) {
        lines.append({ tr("Created on %1").arg(QLocale::system().toString(m_book.createdAt().date(), QLocale::LongFormat)),
                       bodyFont, bodyColor, Qt::AlignHCenter, kGap });
    }
    if (!m_book.about().isEmpty())
        lines.append({ m_book.about(), bodyFont, bodyColor, Qt::AlignHCenter, kGap });

    const double height = stackHeight(lines, content.width());
    drawStack(painter, lines, content.left(), content.top() + qMax(0.0, (content.height() - height) / 2.0),
              content.width());
    painter.restore();
}

void PdfLayout::paintHalfTitle(QPainter &painter, const QRectF &content) const
{
    const QVector<StackLine> lines = {
        { m_book.title(), pdfFontForStyle(m_settings.titleStyle), parseColor(m_settings.titleStyle.color),
          Qt::AlignHCenter, 0.0 },
    };
    drawStack(painter, lines, content.left(), content.top() + content.height() * 0.3, content.width());
}

void PdfLayout::paintTitlePage(QPainter &painter, const QRectF &content) const
{
    QFont subtitleFont = pdfFontForStyle(m_settings.headingStyle);
    subtitleFont.setBold(false);
    subtitleFont.setPointSizeF(qMax(9.0, subtitleFont.pointSizeF() * 0.8));
    QFont authorFont = pdfFontForStyle(m_settings.bodyStyle);
    authorFont.setPointSizeF(authorFont.pointSizeF() * 1.3);

    const QVector<StackLine> lines = {
        { m_book.title(), pdfFontForStyle(m_settings.titleStyle), parseColor(m_settings.titleStyle.color),
          Qt::AlignHCenter, 0.0 },
        { m_book.cover().subtitle(), subtitleFont, parseColor(m_settings.headingStyle.color), Qt::AlignHCenter, 12.0 },
        { m_book.author(), authorFont, parseColor(m_settings.bodyStyle.color), Qt::AlignHCenter, 36.0 },
    };
    drawStack(painter, lines, content.left(), content.top() + content.height() * 0.2, content.width());

    const QString publisher = m_settings.frontMatter.publisher.trimmed();
    if (!publisher.isEmpty()) {
        const QVector<StackLine> bottom = {
            { publisher, pdfFontForStyle(m_settings.bodyStyle), parseColor(m_settings.bodyStyle.color), Qt::AlignHCenter, 0.0 },
        };
        drawStack(painter, bottom, content.left(), content.bottom() - stackHeight(bottom, content.width()), content.width());
    }
}

void PdfLayout::paintCopyrightPage(QPainter &painter, const QRectF &content) const
{
    const BookSettings::PdfFrontMatter &front = m_settings.frontMatter;
    const QFont font = smallerFont(pdfFontForStyle(m_settings.bodyStyle), 2.0);
    const QColor color = parseColor(m_settings.bodyStyle.color);

    QString notice = front.copyrightNotice.trimmed();
    if (notice.isEmpty()) {
        const QString year = QString::number(QDate::currentDate().year());
        notice = m_book.author().isEmpty()
            ? tr("© %1. All rights reserved.").arg(year)
            : tr("© %1 %2. All rights reserved.").arg(year, m_book.author());
    }

    const double paragraphGap = font.pointSizeF();
    QVector<StackLine> lines;
    lines.append({ notice, font, color, Qt::AlignLeft, 0.0 });
    if (!front.edition.trimmed().isEmpty())
        lines.append({ front.edition.trimmed(), font, color, Qt::AlignLeft, paragraphGap });
    if (!front.isbn.trimmed().isEmpty())
        lines.append({ tr("ISBN: %1").arg(front.isbn.trimmed()), font, color, Qt::AlignLeft, paragraphGap });
    if (!front.legalDeposit.trimmed().isEmpty())
        lines.append({ tr("Legal deposit: %1").arg(front.legalDeposit.trimmed()), font, color, Qt::AlignLeft, 2.0 });
    if (!front.publisher.trimmed().isEmpty())
        lines.append({ front.publisher.trimmed(), font, color, Qt::AlignLeft, paragraphGap });

    drawStack(painter, lines, content.left(), content.bottom() - stackHeight(lines, content.width()), content.width());
}

void PdfLayout::paintHeaderAndFooter(QPainter &painter, int index, const QRectF &content) const
{
    const Page &page = m_pages[index];
    if (page.kind != PageKind::Text || page.slice.entry < 0)
        return;

    const Entry &entry = m_entries[page.slice.entry];
    const bool numberable = entry.numbered && !entry.isPart && !entry.headingOmitted;
    const bool showNumber = m_settings.pageNumberStyle != BookSettings::PdfPageNumberStyle::None && numberable
        && !(page.slice.opening && m_settings.hidePageNumberOnChapterOpening);
    const bool showHead = m_settings.runningHeads != BookSettings::PdfRunningHeads::None && numberable
        && !page.slice.opening;
    if (!showNumber && !showHead)
        return;

    const QFont font = smallerFont(pdfFontForStyle(m_settings.bodyStyle), 2.0);
    const QColor color = parseColor(m_settings.bodyStyle.color);
    const QFontMetricsF metrics(font, const_cast<QPaintDevice *>(pdfLayoutDevice()));
    constexpr double kGap = 8.0;
    const double headerTop = content.top() - kGap - metrics.height();
    const double footerTop = content.bottom() + kGap;
    const bool rightHand = isRightHandPage(index);
    const Qt::Alignment outside = rightHand ? Qt::AlignRight : Qt::AlignLeft;

    if (showHead) {
        const bool titleAndChapter = m_settings.runningHeads == BookSettings::PdfRunningHeads::TitleAndChapter;
        QString head = rightHand ? (titleAndChapter ? entry.title : m_book.title())
                                 : (titleAndChapter ? m_book.title() : m_book.author());
        QFont headFont = font;
        headFont.setItalic(true);
        head = QFontMetricsF(headFont, const_cast<QPaintDevice *>(pdfLayoutDevice()))
                   .elidedText(head, Qt::ElideRight, content.width() * 0.8);
        if (!head.isEmpty())
            pdfDrawText(&painter, head, headFont, color, Qt::AlignHCenter, QPointF(content.left(), headerTop), content.width());
    }

    if (showNumber) {
        const QString number = footerText(index + 1, pageCount(), m_settings.pageNumberStyle);
        switch (m_settings.pageNumberPosition) {
        case BookSettings::PdfPageNumberPosition::BottomCenter:
            pdfDrawText(&painter, number, font, color, Qt::AlignHCenter, QPointF(content.left(), footerTop), content.width());
            break;
        case BookSettings::PdfPageNumberPosition::BottomOutside:
            pdfDrawText(&painter, number, font, color, outside, QPointF(content.left(), footerTop), content.width());
            break;
        case BookSettings::PdfPageNumberPosition::TopOutside:
            pdfDrawText(&painter, number, font, color, outside, QPointF(content.left(), headerTop), content.width());
            break;
        }
    }
}
