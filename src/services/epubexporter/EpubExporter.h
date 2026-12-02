#pragma once

#include "../booksettings/BookSettings.h"

#include <QString>

#include <functional>

class Book;

// Reports (itemsWritten, itemsTotal) after each step of generate() --
// ExportPage drives a QProgressDialog off this. Return false to abort the
// export at the next opportunity (checked between steps only -- there is
// no mid-step interruption); generate() then returns false with
// errorMessage set to say it was cancelled, and any partially-written
// output file is removed rather than left as a truncated .epub.
using EpubProgressCallback = std::function<bool(int itemsWritten, int itemsTotal)>;

// Builds a real EPUB 3 file from a Book: a zip archive with the standard
// EPUB internal layout (mimetype, META-INF/container.xml, OEBPS/{Text,
// Styles,Images}/*, OEBPS/content.opf) -- same overall structure and
// filename-prefix-controls-reading-order strategy (1_cover, 2_toc,
// 3_item000, 3_item001, ...) as the C# app's services/epubconverter/
// EpubConverter.cs, with a few deliberate departures from it:
//
//  - Content is written directly into the zip as it is generated rather
//    than first staged to a real on-disk folder and zipped afterward --
//    everything this class produces (xhtml/css/opf) is built as an
//    in-memory QString anyway, so the staging step bought nothing but an
//    extra copy and a leftover folder to clean up.
//  - EpubConverter.cs located and embedded actual font *files* via the
//    Windows registry (SOFTWARE\Microsoft\Windows NT\CurrentVersion\Fonts)
//    -- a mechanism with no cross-platform equivalent. This class only
//    ever emits a CSS `font-family` hint (BookSettings::EpubTextStyle::
//    fontFamily) and lets the reading system substitute, same as the vast
//    majority of EPUBs that don't embed fonts at all.
//  - Manifest/spine order is tracked explicitly as each file is written,
//    not reconstructed afterward by re-scanning a directory (which made
//    the C# version's ordering depend on whatever order the OS's directory
//    listing happened to return).
//  - Walks Book::items() (Chapter *and* Interstitial, in reading order),
//    not just chapters -- an Interstitial's own includeInTableOfContents()
//    controls whether it gets a nav entry, same meaning it already has on
//    the PDF side of this app.
//  - Fixes three defects the C# version had: a misspelled EPUB3 nav
//    `properties="nav"` attribute (was `propperties`, so no reading system
//    actually recognized the nav document via that attribute), the nav's
//    links to chapter files including a spurious `Text/` prefix (a
//    relative-path bug -- the nav file is itself inside Text/, so its
//    siblings are just `3_item000.xhtml`, not `Text/3_item000.xhtml`), and
//    a missing `dc:creator` in the OPF metadata (the author was only ever
//    used on the no-cover-image fallback page, never recorded as real
//    EPUB metadata).
//  - appendIndex is actually honored (the C# version modeled the field but
//    always generated the nav regardless of its value).
//  - Consumes every EpubSettings field, including ones added after the
//    first version of this class that the C# app never had an equivalent
//    for at all: margins/lineHeight/paragraphSpacingEm (all -> CSS),
//    language/publisher/rights/isbn (-> OPF dc:* metadata), and
//    Book::about() (-> dc:description, wired up here for the first time --
//    it existed on Book but nothing ever read it). Also honors
//    Interstitial::pageBreakBefore()/pageBreakAfter() (-> CSS
//    break-before/after), likewise modeled but previously never consumed
//    by anything.
class EpubExporter
{
public:
    // Writes a complete .epub to `outputPath`, overwriting any existing
    // file there. `imagesRootDir` resolves settings.coverPath the same way
    // every other image path in this app is resolved (see
    // BookFileService::kImagesDirName) if it isn't already absolute.
    // `onProgress`, if given, is called after every step (see
    // EpubProgressCallback); returning false from it cancels the export.
    //
    // Returns true on success; on failure, `errorMessage` (if given) is set
    // to why -- unlike EpubConverter.cs, which swallowed every exception
    // and reported only true/false with no detail. Never throws: any
    // unexpected exception (e.g. std::bad_alloc on a very large book) is
    // caught internally and reported the same way as an ordinary failure.
    static bool generate(const Book &book, const BookSettings::EpubSettings &settings,
                          const QString &imagesRootDir, const QString &outputPath,
                          QString *errorMessage = nullptr,
                          const EpubProgressCallback &onProgress = nullptr);
};
