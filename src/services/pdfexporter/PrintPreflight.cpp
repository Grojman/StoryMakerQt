#include "PrintPreflight.h"

#include "PdfCoverExporter.h"
#include "PdfLayout.h"

#include "../../models/Book.h"

#include <QCoreApplication>
#include <QFontInfo>

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("PrintPreflight", text);
}

using Issue = PrintPreflight::Issue;

Issue warning(const QString &message)
{
    return { Issue::Severity::Warning, message };
}

Issue note(const QString &message)
{
    return { Issue::Severity::Note, message };
}

QString formatMm(double mm)
{
    return QString::number(mm, 'f', 1);
}

// The first family a style asks for that isn't installed, or empty if the
// font it gets is one of the families it named (generic names like
// "serif" don't count as a request for a particular font).
QString missingFont(const BookSettings::PdfTextStyle &style)
{
    static const QStringList generic = { QStringLiteral("serif"), QStringLiteral("sans-serif"),
                                         QStringLiteral("monospace"), QStringLiteral("cursive"),
                                         QStringLiteral("fantasy") };
    const QFont font = pdfFontForStyle(style);
    const QString actual = QFontInfo(font).family();
    QStringList named;
    for (const QString &family : font.families()) {
        if (!generic.contains(family, Qt::CaseInsensitive))
            named.append(family);
    }
    if (named.isEmpty())
        return QString();
    for (const QString &family : std::as_const(named)) {
        if (family.compare(actual, Qt::CaseInsensitive) == 0)
            return QString();
    }
    return named.first();
}

bool isPureBlack(const QString &hex)
{
    const QColor color(hex);
    return !color.isValid() || (color.red() == 0 && color.green() == 0 && color.blue() == 0);
}

}

QVector<PrintPreflight::Issue> PrintPreflight::checkInterior(const Book &book, const BookSettings::PdfSettings &settings,
                                                            const PdfLayout &layout)
{
    QVector<Issue> issues;
    const int pages = layout.pageCount();

    if (settings.minimumPageCount > 0 && pages < settings.minimumPageCount) {
        issues.append(warning(tr("The interior has %1 pages; your printer's minimum is %2.")
                                  .arg(pages).arg(settings.minimumPageCount)));
    }

    const struct
    {
        QString role;
        const BookSettings::PdfTextStyle *style;
    } styles[] = {
        { tr("title"), &settings.titleStyle },
        { tr("chapter heading"), &settings.headingStyle },
        { tr("body text"), &settings.bodyStyle },
    };
    for (const auto &entry : styles) {
        const QString missing = missingFont(*entry.style);
        if (!missing.isEmpty()) {
            issues.append(warning(tr("The %1 font \"%2\" isn't installed, so \"%3\" will be used instead.")
                                      .arg(entry.role, missing, QFontInfo(pdfFontForStyle(*entry.style)).family())));
        }
        if (settings.grayscale && !isPureBlack(entry.style->color)) {
            issues.append(warning(tr("The %1 color (%2) isn't pure black: in a black-and-white book it prints as a "
                                     "pattern of grey dots, which looks less sharp.")
                                      .arg(entry.role, entry.style->color)));
        }
    }

    for (const PdfLayout::ImageUse &image : layout.images()) {
        if (image.drawnPoints.width() <= 0.0)
            continue;
        const double dpi = image.pixels.width() / (image.drawnPoints.width() / 72.0);
        if (dpi < settings.minimumImageDpi) {
            issues.append(warning(tr("%1 is printed at %2 dpi; at least %3 dpi is recommended.")
                                      .arg(image.description).arg(qRound(dpi)).arg(settings.minimumImageDpi)));
        }
    }

    const double inside = PdfUnits::pointsToMm(settings.margins.leftPoints);
    const double outside = PdfUnits::pointsToMm(settings.margins.rightPoints);
    if (settings.mirrorMargins && inside < outside) {
        issues.append(warning(tr("The inside margin (%1 mm) is narrower than the outside one (%2 mm): text near the "
                                 "spine can disappear into the binding.")
                                  .arg(formatMm(inside), formatMm(outside))));
    }
    const double smallest = PdfUnits::pointsToMm(qMin(qMin(settings.margins.topPoints, settings.margins.bottomPoints),
                                                      qMin(settings.margins.leftPoints, settings.margins.rightPoints)));
    if (smallest < 5.0) {
        issues.append(warning(tr("A margin is only %1 mm: text that close to the edge may be cut off when the "
                                 "pages are trimmed.")
                                  .arg(formatMm(smallest))));
    }

    if (!layout.hyphenationProblem().isEmpty())
        issues.append(warning(layout.hyphenationProblem()));

    if (settings.printFrontMatter) {
        if (settings.bleedMm <= 0.0) {
            issues.append(note(tr("The interior has no bleed. That's fine for text-only pages; add 3 mm if "
                                  "anything reaches the page edge or your printer asks for it.")));
        }
        if (pages % 2 != 0) {
            issues.append(note(tr("The page count (%1) is odd; printers add a blank page at the end.").arg(pages)));
        }
        if (book.author().isEmpty())
            issues.append(note(tr("The book has no author, so the title page shows none.")));
    }

    return issues;
}

QVector<PrintPreflight::Issue> PrintPreflight::checkCover(const Book &book, const BookSettings::PdfSettings &settings,
                                                         const QString &imagesRootDir, int interiorPages)
{
    QVector<Issue> issues;
    const BookSettings::PdfCoverSettings &cover = settings.cover;
    const PdfCoverExporter::Geometry geometry = PdfCoverExporter::geometry(settings, interiorPages);
    const double spineMm = PdfUnits::pointsToMm(geometry.spine);

    if (cover.showSpineText && !PdfCoverExporter::spineHasText(settings, interiorPages)) {
        issues.append(note(tr("The spine is %1 mm wide, under the %2 mm needed for text, so it is left blank.")
                               .arg(formatMm(spineMm), formatMm(cover.minSpineTextWidthMm))));
    }
    if (cover.spineWidthMm <= 0.0) {
        issues.append(note(tr("The spine width (%1 mm) is estimated from %2 pages. Use the width from your "
                              "printer's cover calculator if it has one.")
                               .arg(formatMm(spineMm)).arg(interiorPages)));
    }

    if (PdfCoverExporter::frontImagePath(book, settings, imagesRootDir).isEmpty())
        issues.append(note(tr("There is no front cover image, so the front shows the title as text.")));

    for (const PdfCoverExporter::ImageResolution &image :
         PdfCoverExporter::imageResolutions(book, settings, imagesRootDir, interiorPages)) {
        if (image.dpi < cover.minimumImageDpi) {
            issues.append(warning(tr("%1 is printed at %2 dpi; at least %3 dpi is recommended.")
                                      .arg(image.description).arg(qRound(image.dpi)).arg(cover.minimumImageDpi)));
        }
    }

    if (!PdfCoverExporter::backTextFits(book, settings, interiorPages))
        issues.append(warning(tr("The blurb is too long for the back cover; the end of it is cut off.")));

    if (cover.bleedMm <= 0.0)
        issues.append(warning(tr("The cover has no bleed; printers almost always ask for 3 mm.")));

    return issues;
}

bool PrintPreflight::hasWarnings(const QVector<Issue> &issues)
{
    for (const Issue &issue : issues) {
        if (issue.severity == Issue::Severity::Warning)
            return true;
    }
    return false;
}
