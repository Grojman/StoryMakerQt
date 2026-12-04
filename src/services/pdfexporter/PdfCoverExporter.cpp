#include "PdfCoverExporter.h"

#include "PdfLayout.h"
#include "PdfPageBoxes.h"

#include "../../models/Book.h"
#include "../../widgets/RichTextShortcuts.h"

#include <QAbstractTextDocumentLayout>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QFontMetricsF>
#include <QImage>
#include <QImageReader>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QTextCursor>
#include <QTextDocument>

#include <cmath>
#include <memory>

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("PdfCoverExporter", text);
}

constexpr double kSafeMarginMm = 10.0;
constexpr double kBarcodeWidthMm = 50.0;
constexpr double kBarcodeHeightMm = 30.0;

QColor parseColor(const QString &hex, const QColor &fallback)
{
    const QColor color(hex);
    return color.isValid() ? color : fallback;
}

QString resolve(const QString &path, const QString &imagesRootDir)
{
    if (path.isEmpty())
        return QString();
    return QFileInfo(path).isRelative() ? imagesRootDir + QLatin1Char('/') + path : path;
}

// Scales `image` to fill `target` completely, cropping the overflow evenly.
void drawImageFilling(QPainter &painter, const QRectF &target, const QImage &image)
{
    const double scale = qMax(target.width() / image.width(), target.height() / image.height());
    const QSizeF source(target.width() / scale, target.height() / scale);
    const QRectF sourceRect(QPointF((image.width() - source.width()) / 2.0, (image.height() - source.height()) / 2.0),
                            source);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(target, image, sourceRect);
}

double fillingDpi(const QSize &pixels, const QRectF &target)
{
    if (pixels.isEmpty() || target.isEmpty())
        return 0.0;
    const double pointsPerPixel = qMax(target.width() / pixels.width(), target.height() / pixels.height());
    return 72.0 / pointsPerPixel;
}

QRectF frontArea(const PdfCoverExporter::Geometry &g)
{
    return QRectF(g.front.left(), 0.0, g.front.width() + g.bleed, g.paper.height());
}

QRectF backArea(const PdfCoverExporter::Geometry &g)
{
    return QRectF(0.0, 0.0, g.back.right(), g.paper.height());
}

QRectF backTextRect(const PdfCoverExporter::Geometry &g)
{
    const double safe = PdfCoverExporter::safeMarginPoints();
    QRectF rect = g.back.adjusted(safe, safe, -safe, -safe);
    if (!g.barcode.isEmpty())
        rect.setBottom(g.barcode.top() - PdfUnits::mmToPoints(5.0));
    return rect;
}

std::unique_ptr<QTextDocument> backTextDocument(const Book &book, const BookSettings::PdfSettings &settings,
                                                double width)
{
    auto doc = std::make_unique<QTextDocument>();
    doc->documentLayout()->setPaintDevice(const_cast<QPaintDevice *>(pdfLayoutDevice()));
    doc->setDocumentMargin(0.0);
    QTextOption option = doc->defaultTextOption();
    option.setUseDesignMetrics(true);
    doc->setDefaultTextOption(option);
    doc->setDefaultFont(pdfFontForStyle(settings.bodyStyle));
    doc->setTextWidth(width);
    doc->setMarkdown(escapeMarkdownAngleBracketHazard(book.about()));

    QTextCursor cursor(doc.get());
    cursor.select(QTextCursor::Document);
    QTextCharFormat color;
    color.setForeground(parseColor(settings.cover.textColor, Qt::black));
    cursor.mergeCharFormat(color);
    QTextBlockFormat spacing;
    spacing.setBottomMargin(settings.bodyStyle.fontPointSize * 0.5);
    cursor.mergeBlockFormat(spacing);
    return doc;
}

}

double PdfCoverExporter::safeMarginPoints()
{
    return PdfUnits::mmToPoints(kSafeMarginMm);
}

PdfCoverExporter::Geometry PdfCoverExporter::geometry(const BookSettings::PdfSettings &settings, int interiorPages)
{
    const BookSettings::PdfCoverSettings &cover = settings.cover;
    const QSizeF trim = pdfTrimSizePoints(settings);

    Geometry g;
    g.bleed = PdfUnits::mmToPoints(qMax(0.0, cover.bleedMm));
    const double sheets = std::ceil(qMax(0, interiorPages) / 2.0);
    const double spineMm = cover.spineWidthMm > 0.0 ? cover.spineWidthMm : sheets * qMax(0.0, cover.paperThicknessMm);
    g.spine = PdfUnits::mmToPoints(spineMm);
    g.paper = QSizeF(2 * trim.width() + g.spine + 2 * g.bleed, trim.height() + 2 * g.bleed);
    g.back = QRectF(g.bleed, g.bleed, trim.width(), trim.height());
    g.spineRect = QRectF(g.back.right(), g.bleed, g.spine, trim.height());
    g.front = QRectF(g.spineRect.right(), g.bleed, trim.width(), trim.height());
    if (cover.reserveBarcodeArea) {
        const double safe = safeMarginPoints();
        const QSizeF size(PdfUnits::mmToPoints(kBarcodeWidthMm), PdfUnits::mmToPoints(kBarcodeHeightMm));
        g.barcode = QRectF(QPointF(g.back.right() - safe - size.width(), g.back.bottom() - safe - size.height()), size);
    }
    return g;
}

bool PdfCoverExporter::spineHasText(const BookSettings::PdfSettings &settings, int interiorPages)
{
    const Geometry g = geometry(settings, interiorPages);
    return settings.cover.showSpineText
        && PdfUnits::pointsToMm(g.spine) + 1e-6 >= settings.cover.minSpineTextWidthMm;
}

QString PdfCoverExporter::frontImagePath(const Book &book, const BookSettings::PdfSettings &settings,
                                         const QString &imagesRootDir)
{
    const QString chosen = settings.cover.frontImagePath.isEmpty() ? book.cover().imagePath()
                                                                   : settings.cover.frontImagePath;
    return resolve(chosen, imagesRootDir);
}

QString PdfCoverExporter::backImagePath(const BookSettings::PdfSettings &settings, const QString &imagesRootDir)
{
    return resolve(settings.cover.backImagePath, imagesRootDir);
}

QVector<PdfCoverExporter::ImageResolution> PdfCoverExporter::imageResolutions(
    const Book &book, const BookSettings::PdfSettings &settings, const QString &imagesRootDir, int interiorPages)
{
    const Geometry g = geometry(settings, interiorPages);
    QVector<ImageResolution> result;
    const QString front = frontImagePath(book, settings, imagesRootDir);
    if (!front.isEmpty()) {
        const QSize pixels = QImageReader(front).size();
        if (pixels.isValid())
            result.append({ tr("Front cover image"), fillingDpi(pixels, frontArea(g)) });
    }
    const QString back = backImagePath(settings, imagesRootDir);
    if (!back.isEmpty()) {
        const QSize pixels = QImageReader(back).size();
        if (pixels.isValid())
            result.append({ tr("Back cover image"), fillingDpi(pixels, backArea(g)) });
    }
    return result;
}

bool PdfCoverExporter::backTextFits(const Book &book, const BookSettings::PdfSettings &settings, int interiorPages)
{
    if (!settings.cover.showBackText || book.about().trimmed().isEmpty())
        return true;
    const QRectF area = backTextRect(geometry(settings, interiorPages));
    if (area.width() <= 0.0 || area.height() <= 0.0)
        return false;
    return backTextDocument(book, settings, area.width())->size().height() <= area.height() + 0.5;
}

void PdfCoverExporter::paint(QPainter &painter, const Book &book, const BookSettings::PdfSettings &settings,
                             const QString &imagesRootDir, int interiorPages, bool guides)
{
    const BookSettings::PdfCoverSettings &cover = settings.cover;
    const Geometry g = geometry(settings, interiorPages);
    const QColor textColor = parseColor(cover.textColor, Qt::black);
    const double safe = safeMarginPoints();

    painter.save();
    painter.fillRect(QRectF(QPointF(0, 0), g.paper), parseColor(cover.backgroundColor, Qt::white));

    // --- Back ---
    const QString backPath = backImagePath(settings, imagesRootDir);
    const QImage backImage = backPath.isEmpty() ? QImage() : QImage(backPath);
    if (!backImage.isNull())
        drawImageFilling(painter, backArea(g), backImage);

    if (cover.showBackText && !book.about().trimmed().isEmpty()) {
        const QRectF area = backTextRect(g);
        if (area.width() > 0.0 && area.height() > 0.0) {
            const auto doc = backTextDocument(book, settings, area.width());
            painter.save();
            painter.setClipRect(area, Qt::IntersectClip);
            painter.translate(area.topLeft());
            QAbstractTextDocumentLayout::PaintContext context;
            context.palette.setColor(QPalette::Text, textColor);
            doc->documentLayout()->draw(&painter, context);
            painter.restore();
        }
    }

    if (!g.barcode.isEmpty())
        painter.fillRect(g.barcode, Qt::white);

    // --- Front ---
    const QString frontPath = frontImagePath(book, settings, imagesRootDir);
    const QImage frontImage = frontPath.isEmpty() ? QImage() : QImage(frontPath);
    if (!frontImage.isNull()) {
        drawImageFilling(painter, frontArea(g), frontImage);
    } else {
        const QRectF area = g.front.adjusted(safe, safe, -safe, -safe);
        double y = g.front.top() + g.front.height() * 0.25;
        y += pdfDrawText(&painter, book.title(), pdfFontForStyle(settings.titleStyle), textColor, Qt::AlignHCenter,
                         QPointF(area.left(), y), area.width());
        if (!book.cover().subtitle().isEmpty()) {
            QFont subtitleFont = pdfFontForStyle(settings.headingStyle);
            subtitleFont.setBold(false);
            y += 12.0;
            y += pdfDrawText(&painter, book.cover().subtitle(), subtitleFont, textColor, Qt::AlignHCenter,
                             QPointF(area.left(), y), area.width());
        }
        if (!book.author().isEmpty()) {
            QFont authorFont = pdfFontForStyle(settings.bodyStyle);
            authorFont.setPointSizeF(authorFont.pointSizeF() * 1.4);
            const double height = pdfDrawText(nullptr, book.author(), authorFont, textColor, Qt::AlignHCenter, {},
                                              area.width());
            pdfDrawText(&painter, book.author(), authorFont, textColor, Qt::AlignHCenter,
                        QPointF(area.left(), area.bottom() - height), area.width());
        }
    }

    // --- Spine ---
    if (spineHasText(settings, interiorPages)) {
        QString text = book.title();
        if (!book.author().isEmpty())
            text += QStringLiteral("   ·   ") + book.author();
        QFont font = pdfFontForStyle(settings.titleStyle);
        font.setPointSizeF(qMin<double>(settings.titleStyle.fontPointSize, g.spine * 0.5));
        const double length = g.spineRect.height() - 2 * safe;
        const QFontMetricsF metrics(font, const_cast<QPaintDevice *>(pdfLayoutDevice()));
        text = metrics.elidedText(text, Qt::ElideRight, length);
        const double height = pdfDrawText(nullptr, text, font, textColor, Qt::AlignHCenter, {}, length);

        painter.save();
        painter.translate(g.spineRect.center());
        painter.rotate(cover.spineTopToBottom ? 90.0 : -90.0);
        pdfDrawText(&painter, text, font, textColor, Qt::AlignHCenter, QPointF(-length / 2.0, -height / 2.0), length);
        painter.restore();
    }

    // --- Guides (preview only) ---
    if (guides) {
        painter.setBrush(Qt::NoBrush);
        QPen trimPen(QColor(220, 0, 0), 0.0, Qt::DashLine);
        painter.setPen(trimPen);
        painter.drawRect(QRectF(g.back.topLeft(), g.front.bottomRight()));
        painter.drawLine(QLineF(g.spineRect.topLeft(), g.spineRect.bottomLeft()));
        painter.drawLine(QLineF(g.spineRect.topRight(), g.spineRect.bottomRight()));

        QPen safePen(QColor(0, 90, 220), 0.0, Qt::DotLine);
        painter.setPen(safePen);
        painter.drawRect(g.back.adjusted(safe, safe, -safe, -safe));
        painter.drawRect(g.front.adjusted(safe, safe, -safe, -safe));

        if (!g.barcode.isEmpty()) {
            painter.setPen(QPen(QColor(120, 120, 120), 0.0, Qt::DashDotLine));
            painter.drawRect(g.barcode);
            QFont labelFont = pdfFontForStyle(settings.bodyStyle);
            labelFont.setPointSizeF(8.0);
            pdfDrawText(&painter, tr("Barcode"), labelFont, QColor(120, 120, 120), Qt::AlignHCenter,
                        QPointF(g.barcode.left(), g.barcode.center().y() - 5.0), g.barcode.width());
        }
    }

    painter.restore();
}

bool PdfCoverExporter::generate(const Book &book, const BookSettings::PdfSettings &settings,
                                const QString &imagesRootDir, int interiorPages, const QString &outputPath,
                                QString *errorMessage)
{
    auto fail = [errorMessage, &outputPath](const QString &reason) {
        if (errorMessage)
            *errorMessage = reason;
        QFile::remove(outputPath);
        return false;
    };

    try {
        QFile::remove(outputPath);
        const Geometry g = geometry(settings, interiorPages);
        {
            QPdfWriter writer(outputPath);
            writer.setResolution(72);
            writer.setTitle(tr("%1 - cover").arg(book.title()));
            writer.setCreator(QStringLiteral("StoryMaker"));
            if (!book.author().isEmpty())
                writer.setAuthor(book.author());
            if (settings.pdfX4)
                writer.setPdfVersion(QPagedPaintDevice::PdfVersion_X4);

            const bool landscape = g.paper.width() > g.paper.height();
            const QSizeF portrait = landscape ? g.paper.transposed() : g.paper;
            writer.setPageSize(QPageSize(portrait, QPageSize::Point, QString(), QPageSize::ExactMatch));
            writer.setPageOrientation(landscape ? QPageLayout::Landscape : QPageLayout::Portrait);
            writer.setPageMargins(QMarginsF(0, 0, 0, 0), QPageLayout::Point);

            QPainter painter(&writer);
            if (!painter.isActive())
                return fail(tr("Could not create the PDF file at \"%1\".").arg(outputPath));
            paint(painter, book, settings, imagesRootDir, interiorPages, false);
            painter.end();
        }

        if (!QFile::exists(outputPath))
            return fail(tr("Could not create the PDF file at \"%1\".").arg(outputPath));

        if (g.bleed > 0.0) {
            QString boxesError;
            if (!PdfPageBoxes::applyToFile(outputPath, g.bleed, &boxesError))
                return fail(boxesError);
        }
        return true;
    } catch (...) {
        return fail(tr("Unexpected error while generating the cover PDF."));
    }
}
