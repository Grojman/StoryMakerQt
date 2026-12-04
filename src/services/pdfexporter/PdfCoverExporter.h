#pragma once

#include "../booksettings/BookSettings.h"

#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QVector>

class Book;
class QPainter;

// The separate cover file a print shop asks for: back cover, spine and
// front cover laid side by side on one sheet, with bleed on every outer
// edge (PdfSettings::cover). The finished size of each cover panel is the
// interior's page size (pdfTrimSizePoints()); the spine's width comes from
// the interior's page count and the paper thickness, unless a width is
// typed in.
//
// The front shows the front image (or, without one, the title, subtitle
// and author as text); the back shows the back image and/or the book's
// blurb (Book::about()), keeping a white box free for the printer's
// barcode; the spine shows title and author when it is wide enough.
class PdfCoverExporter
{
public:
    struct Geometry
    {
        QSizeF paper;    // the whole sheet, bleed included
        double bleed = 0.0;
        double spine = 0.0;
        QRectF back;     // finished panels, in sheet coordinates
        QRectF spineRect;
        QRectF front;
        QRectF barcode;  // empty if not reserved
    };

    static Geometry geometry(const BookSettings::PdfSettings &settings, int interiorPages);

    // Distance kept clear of trim edges and spine folds for text.
    static double safeMarginPoints();

    static bool spineHasText(const BookSettings::PdfSettings &settings, int interiorPages);

    // Absolute path of the front/back image actually used, empty if none.
    static QString frontImagePath(const Book &book, const BookSettings::PdfSettings &settings,
                                  const QString &imagesRootDir);
    static QString backImagePath(const BookSettings::PdfSettings &settings, const QString &imagesRootDir);

    struct ImageResolution
    {
        QString description;
        double dpi = 0.0;
    };
    // The effective resolution each cover image is printed at.
    static QVector<ImageResolution> imageResolutions(const Book &book, const BookSettings::PdfSettings &settings,
                                                     const QString &imagesRootDir, int interiorPages);

    // False if the blurb is too long for the back cover.
    static bool backTextFits(const Book &book, const BookSettings::PdfSettings &settings, int interiorPages);

    // Paints the whole sheet: one unit is one point, (0,0) is its top-left
    // corner. `guides` adds trim, fold, safe-area and barcode outlines --
    // for the on-screen preview only.
    static void paint(QPainter &painter, const Book &book, const BookSettings::PdfSettings &settings,
                      const QString &imagesRootDir, int interiorPages, bool guides = false);

    static bool generate(const Book &book, const BookSettings::PdfSettings &settings, const QString &imagesRootDir,
                         int interiorPages, const QString &outputPath, QString *errorMessage = nullptr);
};
