#pragma once

#include "../booksettings/BookSettings.h"

#include <QString>

#include <functional>

class Book;
class PdfLayout;

// Reports (pagesWritten, pagesTotal) after every physical PDF page is
// drawn -- PdfExportPage drives a QProgressDialog off this, same idiom as
// EpubProgressCallback. Return false to abort at the next opportunity;
// generate() then returns false with errorMessage set to say it was
// cancelled, and any partially-written output file is removed.
using PdfProgressCallback = std::function<bool(int pagesWritten, int pagesTotal)>;

// Writes a book's interior to a PDF with Qt's own QPdfWriter -- no external
// PDF library. The C# app's PdfConverter was built on QuestPDF (a
// .NET-only library with no C++ equivalent).
//
// All the layout work -- pagination, the table of contents, front matter,
// page numbers and running heads, typography -- is PdfLayout's; this class
// only sets up the PDF (page size including bleed, PDF/X-4, grayscale) and
// paints PdfLayout's pages into it, then marks the trim and bleed areas
// (PdfPageBoxes) when there is bleed.
//
// Deliberate departures from the C# renderer, kept from the first port:
//  - The cover image (PdfSettings::coverPath) and Book::about() really are
//    drawn on the cover page; the C# app modeled both and drew neither.
//  - PdfPageNumberStyle replaces the C# PageNumeration field, which its
//    renderer never read.
//  - Multi-column layout (the C# Columns/ColumnSpacing settings) is
//    dropped: QTextDocument has no flowing multi-column layout, and a novel
//    manuscript essentially never uses one.
//  - The two empty pages QuestPDF inserted (after the cover, at the end)
//    are not reproduced; blank pages now only appear where print layout
//    asks for them (PdfSettings::chaptersStartOnRight, padPageCountTo).
class PdfExporter
{
public:
    // Lays the book out and writes it to `outputPath`, overwriting any
    // existing file there. `imagesRootDir` resolves image paths that
    // aren't already absolute. `onProgress`, if given, is called after
    // every page is drawn; returning false from it cancels generation.
    //
    // Returns true on success; on failure, `errorMessage` (if given) is
    // set to why. Never throws.
    static bool generate(const Book &book, const BookSettings::PdfSettings &settings,
                          const QString &imagesRootDir, const QString &outputPath,
                          QString *errorMessage = nullptr,
                          const PdfProgressCallback &onProgress = nullptr);

    // Same, from a layout already built (PdfLayout::build()) with
    // `settings` -- so a layout made for a preflight check or a preview
    // doesn't have to be made again.
    static bool generate(const PdfLayout &layout, const Book &book, const BookSettings::PdfSettings &settings,
                          const QString &outputPath, QString *errorMessage = nullptr,
                          const PdfProgressCallback &onProgress = nullptr);
};
