#pragma once

#include "../booksettings/BookSettings.h"

#include <QColor>
#include <QFont>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QVector>

#include <memory>

class Book;
class Hyphenator;
class QPainter;
class QTextDocument;
class QTextFrame;

namespace PdfUnits {
constexpr double kPointsPerMm = 72.0 / 25.4;
inline double mmToPoints(double mm) { return mm * kPointsPerMm; }
inline double pointsToMm(double points) { return points / kPointsPerMm; }
}

// The font a PdfTextStyle asks for. fontFamily may be a CSS-style list
// ("Georgia, serif"): every name in it is tried, in order.
QFont pdfFontForStyle(const BookSettings::PdfTextStyle &style);

// The finished page size (without bleed) PdfSettings asks for, in points.
QSizeF pdfTrimSizePoints(const BookSettings::PdfSettings &settings);

// The 72-dpi device every PDF text layout is made against, so one layout
// unit is one point whatever it is later drawn on (a PDF, the screen).
const QPaintDevice *pdfLayoutDevice();

// Lays out `text` in `font`, wrapped to `width` ('\n' starts a new line),
// and draws it with its top-left corner at `topLeft` if `painter` is not
// null. Returns the height it takes. Text is laid out against
// pdfLayoutDevice(), so it comes out the same size on any painter.
double pdfDrawText(QPainter *painter, const QString &text, const QFont &font, const QColor &color,
                   Qt::Alignment alignment, const QPointF &topLeft, double width);

// The whole interior of a book laid out into pages, ready to paint: by
// PdfExporter into a PDF, by PdfPreviewDialog on screen, and read by
// PrintPreflight and PdfCoverExporter (for the page count).
//
// Text is laid out with Qt's QTextDocument, as before, but no longer
// paginated by it: the manuscript is laid out as one continuous column and
// this class decides where each page ends, at line boundaries. That is
// what makes widow/orphan control, keeping headings with the text after
// them, chapters starting on right-hand pages and a lowered first page of
// each chapter possible -- QTextDocument's own pagination does none of it.
//
// Every coordinate is in points (1/72 inch). Layout runs against a
// 72-dpi device, so one layout unit is one point on every output.
class PdfLayout
{
public:
    enum class PageKind
    {
        Blank,
        Cover,     // the image or title page of a non-print PDF
        HalfTitle, // print front matter, page 1: the title alone
        TitlePage, // print front matter, page 3
        Copyright, // print front matter, page 4
        Contents,  // table of contents
        Text,      // manuscript
    };

    PdfLayout(const Book &book, const BookSettings::PdfSettings &settings, const QString &imagesRootDir);
    ~PdfLayout();

    PdfLayout(const PdfLayout &) = delete;
    PdfLayout &operator=(const PdfLayout &) = delete;

    // Lays out every page. Call once before anything else; false (with
    // `errorMessage` set) if the settings leave no room for text.
    bool build(QString *errorMessage = nullptr);

    int pageCount() const { return static_cast<int>(m_pages.size()); }
    PageKind pageKind(int index) const { return m_pages.at(index).kind; }
    // Whether this page is the first page of a chapter or other manuscript item.
    bool opensItem(int index) const { return m_pages.at(index).slice.opening; }

    // The finished page, and the paper it is printed on (the page plus
    // bleed on every side). paintPage() draws in paper coordinates.
    QSizeF trimSize() const { return m_trimSize; }
    double bleed() const { return m_bleed; }
    QSizeF paperSize() const { return QSizeF(m_trimSize.width() + 2 * m_bleed, m_trimSize.height() + 2 * m_bleed); }

    // Page 1 (index 0) is a right-hand page.
    static bool isRightHandPage(int index) { return index % 2 == 0; }

    // Where the text goes on this page, in paper coordinates.
    QRectF contentRect(int index) const;

    // Draws page `index` with `painter` set up so one unit is one point
    // and (0,0) is the top-left corner of the paper (bleed included). The
    // page background is not painted.
    void paintPage(QPainter &painter, int index) const;

    // --- For PrintPreflight -------------------------------------------

    struct ImageUse
    {
        QString description;
        QSize pixels;
        QSizeF drawnPoints;
    };
    QVector<ImageUse> images() const { return m_images; }

    // Set when hyphenation is on but no dictionary could be loaded.
    QString hyphenationProblem() const { return m_hyphenationProblem; }

private:
    struct Entry
    {
        QString title;
        int startPosition = 0;
        bool inToc = true;
        bool numbered = true;
        bool isPart = false;
        bool headingOmitted = false; // print dedication/epigraph
        int firstPage = -1;          // index into m_pages, set by assemble()
    };

    struct Line
    {
        double top = 0.0;
        double bottom = 0.0;
        int block = -1; // block number, -1 for a floating frame
        int lineInBlock = 0;
        int linesInBlock = 1;
        int role = 0;
        int entry = -1;
        bool entryStart = false;
    };

    struct Slice
    {
        double yStart = 0.0;
        double yEnd = 0.0;
        double yOffset = 0.0;
        int entry = -1;
        bool opening = false;
    };

    struct Page
    {
        PageKind kind = PageKind::Blank;
        Slice slice;
    };

    struct DropCap
    {
        QTextFrame *frame = nullptr;
        QString letters;
        QFont font;
        QColor color;
    };

    void setUpDocument(QTextDocument &doc) const;
    void buildContent();
    void formatBody(QTextDocument &doc, int from, bool centered) const;
    void hyphenateDocument(QTextDocument &doc) const;
    void applySmallCapsOpening(QTextDocument &doc) const;
    void insertDropCap(int from);
    int entryForPosition(int position) const;
    QTextDocument *buildToc(const QVector<int> &pageNumbers) const;
    QVector<Line> collectLines(QTextDocument &doc, bool withEntries) const;
    QVector<Slice> paginate(const QVector<Line> &lines) const;
    int adjustBreak(const QVector<Line> &lines, int first, int last) const;
    double openingDrop(int entry) const;
    void assemble(const QVector<Slice> &tocSlices);

    void paintSlice(QPainter &painter, QTextDocument &doc, const Slice &slice, const QRectF &content,
                    bool withDropCaps) const;
    void paintCoverPage(QPainter &painter, const QRectF &content) const;
    void paintHalfTitle(QPainter &painter, const QRectF &content) const;
    void paintTitlePage(QPainter &painter, const QRectF &content) const;
    void paintCopyrightPage(QPainter &painter, const QRectF &content) const;
    void paintHeaderAndFooter(QPainter &painter, int index, const QRectF &content) const;

    const Book &m_book;
    BookSettings::PdfSettings m_settings;
    QString m_imagesRootDir;

    QSizeF m_trimSize;
    double m_bleed = 0.0;
    double m_contentWidth = 0.0;
    double m_contentHeight = 0.0;

    std::unique_ptr<Hyphenator> m_hyphenator;
    std::unique_ptr<QTextDocument> m_content;
    std::unique_ptr<QTextDocument> m_toc;
    QVector<Entry> m_entries;
    QVector<DropCap> m_dropCaps;
    QVector<Slice> m_contentSlices;
    QVector<Page> m_pages;

    QVector<ImageUse> m_images;
    QString m_hyphenationProblem;
};
