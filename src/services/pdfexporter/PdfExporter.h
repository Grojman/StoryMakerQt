#pragma once

#include "../booksettings/BookSettings.h"

#include <QString>

#include <functional>

class Book;

// Reports (pagesWritten, pagesTotal) after every physical PDF page is
// drawn -- PdfExportPage drives a QProgressDialog off this, same idiom as
// EpubProgressCallback. Return false to abort at the next opportunity;
// generate() then returns false with errorMessage set to say it was
// cancelled, and any partially-written output file is removed.
using PdfProgressCallback = std::function<bool(int pagesWritten, int pagesTotal)>;

// Builds a real PDF from a Book using Qt's own QPdfWriter + QTextDocument --
// no external PDF library. The C# app's PdfConverter was built on QuestPDF
// (a .NET-only library with no C++ equivalent); this class reproduces its
// layout intent (cover page, optional table of contents with page-number
// links, one chapter per page-break-separated section, a footer with page
// numbers) using Qt's own text-layout engine to do the hard part --
// flowing/wrapping/paginating rich text -- instead of a hand-rolled one,
// the same reasoning EpubExporter used QTextDocument for.
//
// Deliberate departures from the C# renderer:
//  - Two settings it modeled but never actually rendered are properly
//    wired up here instead: coverPath (the C# cover page was always the
//    generic text fallback, regardless of this field) now draws a real
//    cover image when set, and Book::about() (a "description" the C# UI
//    collected but never sent into the PDF at all) is now printed on the
//    cover beneath the title/author/date.
//  - A third dead field, PageNumeration, is replaced with
//    BookSettings::PdfPageNumberStyle -- a real, working choice instead of
//    a `<select>` whose options were never populated and whose value was
//    never read (the footer text was hardcoded to "— N —" regardless).
//  - Multi-column layout (the C# Columns/ColumnSpacing settings) is
//    dropped entirely: QTextDocument has no native flowing multi-column
//    layout the way a newspaper/magazine engine would, so supporting it
//    would mean hand-writing a whole second text-layout pass just for
//    that -- a large amount of engineering for a feature a novel
//    manuscript essentially never uses. BookSettings::PdfSettings has no
//    columns field as a result (see that struct's own doc comment).
//  - The two content-free blank pages QuestPDF's page sequence inserted
//    (one after the cover, one at the very end) are dropped -- they had
//    no documented purpose and looked like development scaffolding, not
//    an intentional feature, so they are not reproduced.
//  - Table-of-contents page numbers: QuestPDF resolves these via a
//    resolve-after-layout mechanism (SectionLink/BeginPageNumberOfSection).
//    This class does the Qt equivalent as an explicit two-pass process:
//    the chapters are laid out into one QTextDocument first (so each
//    chapter's start position is known), each chapter's page number is
//    read back via that document's own layout
//    (blockBoundingRect()/pageSize()), and only then is the table of
//    contents itself built and drawn using those numbers -- with one
//    extra stabilization pass in case filling in real page numbers
//    changes the table of contents' own page count (seldom, but possible
//    right at a page boundary).
class PdfExporter
{
public:
    // Writes a complete .pdf to `outputPath`, overwriting any existing
    // file there. `imagesRootDir` resolves settings.coverPath the same way
    // every other image path in this app is resolved if it isn't already
    // absolute. `onProgress`, if given, is called after every page is
    // drawn; returning false from it cancels generation.
    //
    // Returns true on success; on failure, `errorMessage` (if given) is
    // set to why. Never throws: any unexpected exception is caught
    // internally and reported the same way as an ordinary failure.
    static bool generate(const Book &book, const BookSettings::PdfSettings &settings,
                          const QString &imagesRootDir, const QString &outputPath,
                          QString *errorMessage = nullptr,
                          const PdfProgressCallback &onProgress = nullptr);
};
