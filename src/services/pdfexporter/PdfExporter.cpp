#include "PdfExporter.h"

#include "PdfLayout.h"
#include "PdfPageBoxes.h"

#include "../../models/Book.h"

#include <QCoreApplication>
#include <QFile>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("PdfExporter", text);
}

}

bool PdfExporter::generate(const Book &book, const BookSettings::PdfSettings &settings,
                            const QString &imagesRootDir, const QString &outputPath, QString *errorMessage,
                            const PdfProgressCallback &onProgress)
{
    PdfLayout layout(book, settings, imagesRootDir);
    QString layoutError;
    try {
        if (!layout.build(&layoutError)) {
            if (errorMessage)
                *errorMessage = layoutError;
            return false;
        }
    } catch (...) {
        if (errorMessage)
            *errorMessage = tr("Unexpected error while generating the PDF.");
        return false;
    }
    return generate(layout, book, settings, outputPath, errorMessage, onProgress);
}

bool PdfExporter::generate(const PdfLayout &layout, const Book &book, const BookSettings::PdfSettings &settings,
                            const QString &outputPath, QString *errorMessage, const PdfProgressCallback &onProgress)
{
    auto fail = [errorMessage, &outputPath](const QString &reason) {
        if (errorMessage)
            *errorMessage = reason;
        QFile::remove(outputPath); // never leave a truncated/invalid .pdf behind
        return false;
    };

    try {
        QFile::remove(outputPath);

        bool cancelled = false;
        {
            QPdfWriter writer(outputPath);
            // 72 DPI makes one device unit exactly one point -- the unit
            // PdfLayout works in.
            writer.setResolution(72);
            writer.setTitle(book.title());
            writer.setCreator(QStringLiteral("StoryMaker"));
            if (!book.author().isEmpty())
                writer.setAuthor(book.author());
            if (settings.pdfX4)
                writer.setPdfVersion(QPagedPaintDevice::PdfVersion_X4);
            if (settings.grayscale)
                writer.setColorModel(QPdfWriter::ColorModel::Grayscale);

            // QPageSize describes sizes in portrait; a wider-than-tall
            // paper is that size turned to landscape.
            const QSizeF paper = layout.paperSize();
            const bool landscape = paper.width() > paper.height();
            const QSizeF portrait = landscape ? paper.transposed() : paper;
            writer.setPageSize(QPageSize(portrait, QPageSize::Point, QString(), QPageSize::ExactMatch));
            writer.setPageOrientation(landscape ? QPageLayout::Landscape : QPageLayout::Portrait);
            // Zero device margins: PdfLayout's coordinates start at the
            // physical corner of the paper. (With non-zero margins
            // QPdfWriter moves the painter's origin to the margin, so every
            // margin would be applied twice.)
            writer.setPageMargins(QMarginsF(0, 0, 0, 0), QPageLayout::Point);

            QPainter painter(&writer);
            if (!painter.isActive())
                return fail(tr("Could not create the PDF file at \"%1\".").arg(outputPath));

            const int total = layout.pageCount();
            for (int i = 0; i < total; ++i) {
                if (i > 0)
                    writer.newPage();
                layout.paintPage(painter, i);
                if (onProgress && !onProgress(i + 1, total)) {
                    cancelled = true;
                    break;
                }
            }
            painter.end();
        }

        if (cancelled)
            return fail(tr("Cancelled."));

        if (!QFile::exists(outputPath))
            return fail(tr("Could not create the PDF file at \"%1\".").arg(outputPath));

        if (layout.bleed() > 0.0) {
            QString boxesError;
            if (!PdfPageBoxes::applyToFile(outputPath, layout.bleed(), &boxesError))
                return fail(boxesError);
        }

        return true;
    } catch (const std::exception &ex) {
        return fail(tr("Unexpected error while generating the PDF: %1").arg(QString::fromUtf8(ex.what())));
    } catch (...) {
        return fail(tr("Unexpected error while generating the PDF."));
    }
}
