#pragma once

#include <QCoreApplication>
#include <QSettings>
#include <QString>

// Export/formatting settings that belong to a specific book, not to the
// device it happens to be opened on -- PDF/EPUB output options -- so they
// stay identical no matter which machine opens the .bkf. This is what the
// C# app already got right (MetadataID.PDF_SETTINGS lived in the project's
// own metadata, not settings.json), formalized and made reliable here: the
// backing file lives directly inside a BookFileService session's
// contentDir (as "settings.ini", alongside book.json/chapters/...), so it
// is swept into the zip by the exact same saveBook() call that already
// saves everything else in that directory -- no BookFileService changes
// needed, and no separate "did the live edit actually get persisted" step
// to forget (contrast with the C# app's SetMetadata() handler, driven by
// pdf-settings.js's debounced onChange, which updated in-memory metadata
// only and relied on some *unrelated* later action to trigger a save).
//
// PDF and EPUB are two independent QSettings groups within that one file,
// not a shared struct -- the C# app's EpubConverter reused PdfSettings
// wholesale even though concepts like Margins/Columns/pixel-precise
// StoryTextStyle don't really apply to a reflowable format.
//
// PdfSettings, like EpubSettings, is a full field list: services/
// pdfexporter (PdfExporter) reads every field below -- see that class's own
// doc comment for exactly how, and for which fields the C# app's
// PdfSettings/CustomPdfDocument had but this one deliberately drops (some
// were dead code even in the original -- modeled and exposed in its UI but
// never actually rendered -- which this port fixes instead of reproducing;
// one, multi-column layout, is dropped for a real reason: see PdfExporter).
// Note Title/Author/CreationDate/About are deliberately not repeated here
// (the C# PdfSettings did, Title/Author with a hardcoded personal name/book
// title default -- clearly a dev leftover, not something to carry forward):
// a PDF/EPUB exporter should read those from the already-open Book instead
// of a second, divergeable copy -- same reasoning EpubSettings already
// documents, extended here to CreationDate (Book::createdAt()) and About
// (Book::about()) too, both of which the C# PdfSettings also duplicated.
class BookSettings
{
    Q_DECLARE_TR_FUNCTIONS(BookSettings)

public:
    // `contentDir` is a BookFileService::Session::contentDir -- construct a
    // fresh instance per open session, right after
    // openBook()/adoptUnclosedSession().
    explicit BookSettings(const QString &contentDir);

    // Font/size/color/alignment for one role in the generated PDF -- same
    // shape as EpubTextStyle below, kept as an independent struct rather
    // than shared (see this file's own doc comment on why PDF and EPUB
    // settings stay independent even where a sub-shape happens to
    // coincide today).
    struct PdfTextStyle
    {
        QString fontFamily = QStringLiteral("Times New Roman");
        int fontPointSize = 12;
        QString color = QStringLiteral("#000000");
        // left/center/right/justify.
        QString textAlign = QStringLiteral("left");
        bool bold = false;
        bool italic = false;
    };

    // Page margins in points (1/72 inch) -- PDF has a real, fixed physical
    // page size (unlike EpubMargins' percentages), so an absolute unit is
    // the correct one here, matching the C# app's Margins (which also used
    // raw point values with no unit conversion).
    struct PdfMargins
    {
        double topPoints = 36.0;
        double bottomPoints = 36.0;
        double leftPoints = 36.0;
        double rightPoints = 36.0;
    };

    // Footer page-number format -- replaces the C# app's PageNumeration
    // field, which existed on the model and had a `<select>` placeholder in
    // the settings UI, but that select's options were never populated and
    // CustomPdfDocument never actually read the field: the footer text was
    // simply hardcoded to "— N —" regardless of it. That hardcoded format
    // is preserved here as Dashed (PdfExporter's default), but it is now a
    // real, working, user-editable choice instead of a dead one.
    enum class PdfPageNumberStyle
    {
        None,
        Number,       // "1"
        PageOfTotal,  // "Page 1 of 12"
        Dashed,       // "— 1 —"
    };

    // Where the page number goes. "Outside" means the outer corner: the
    // right corner of a right-hand (odd) page, the left corner of a
    // left-hand (even) one -- the usual place in a printed book.
    enum class PdfPageNumberPosition
    {
        BottomCenter,
        BottomOutside,
        TopOutside,
    };

    // The line at the top of each text page. Left-hand pages get the first
    // half of the pair, right-hand pages the second: TitleAndChapter puts
    // the book title on the left and the current chapter on the right.
    enum class PdfRunningHeads
    {
        None,
        TitleAndChapter,
        AuthorAndTitle,
    };

    // How the first paragraph of each chapter opens.
    enum class PdfChapterOpening
    {
        Plain,
        DropCap,   // a large first letter, sunk into the first lines
        SmallCaps, // the first line set in small capitals
    };

    // The copyright page of a printed book's front matter (see
    // PdfSettings::printFrontMatter). Kept with the PDF settings, not on
    // Book: a printed edition has its own ISBN, separate from the e-book's
    // (EpubSettings::isbn), and its own legal-deposit number.
    struct PdfFrontMatter
    {
        // Free text, one line per line; empty means "(c) <year> <author>.
        // All rights reserved." in the current language.
        QString copyrightNotice;
        QString edition;
        QString isbn;
        // e.g. Spain's "Depósito legal" number.
        QString legalDeposit;
        QString publisher;
    };

    // The separate wraparound cover file a print shop asks for: back
    // cover, spine and front cover side by side, plus bleed on every edge.
    // See PdfCoverExporter.
    struct PdfCoverSettings
    {
        // Last location "Generate Cover PDF" wrote to (only the save
        // dialog's starting suggestion, same as PdfSettings::outputPath).
        QString outputPath;
        // Paths into the book's images folder. An empty front image falls
        // back to the book's own cover (CoverPage::imagePath()); if that is
        // empty too, the front shows title/subtitle/author as text.
        QString frontImagePath;
        QString backImagePath;
        QString backgroundColor = QStringLiteral("#ffffff");
        QString textColor = QStringLiteral("#000000");
        // Book::about() on the back cover.
        bool showBackText = true;
        bool showSpineText = true;
        // Top-to-bottom is the English-language convention; much of
        // continental Europe (Spain included) traditionally reads spines
        // bottom-to-top.
        bool spineTopToBottom = true;
        // 0 = work it out from the page count and paperThicknessMm. A
        // printer's own cover calculator is more exact: type its figure
        // here to use it instead.
        double spineWidthMm = 0.0;
        // Thickness of one sheet (two pages). About 0.1 mm for 80 g/m²
        // offset paper; cream/bulky paper is usually thicker.
        double paperThicknessMm = 0.1;
        // Printers won't print spine text below some width (6 mm is
        // common); thinner spines are left blank.
        double minSpineTextWidthMm = 6.0;
        // Bleed around the whole cover. Separate from the interior's
        // (PdfSettings::bleedMm): a cover nearly always needs it.
        double bleedMm = 3.0;
        // Keep a white box free on the back cover for the printer's ISBN
        // barcode.
        bool reserveBarcodeArea = true;
        // Lowest acceptable resolution for cover images, checked by
        // PrintPreflight. Covers are usually asked for at 250-300 dpi.
        int minimumImageDpi = 250;
    };

    struct PdfSettings
    {
        // Last location a "Generate PDF" actually wrote to -- PdfExportPage
        // always re-prompts before generating (same reasoning as
        // EpubSettings::outputPath), this is only that dialog's next
        // starting suggestion, never used to generate silently.
        QString outputPath;
        // Genuinely honored end to end (same as in the C# renderer) --
        // unlike EPUB's appendIndex, which the C# app modeled but never
        // read, PDF's version really did gate the index page there too.
        bool appendIndex = true;
        // Path into the book's shared images folder, same convention as
        // EpubSettings::coverPath -- unlike the C# app (which modeled this
        // field, wired up a whole file-picker for it, and then never once
        // read it when actually rendering the PDF -- the cover page was
        // always the generic text fallback regardless), this one is
        // genuinely rendered: see PdfExporter. Not used when
        // printFrontMatter is on: a printed book's cover is a separate file.
        QString coverPath;
        // Whether to print "Created on <date>" on the cover, using
        // Book::createdAt() -- see this file's own doc comment on why the
        // date itself isn't duplicated into a settings field the way the
        // C# app's CreationDate was.
        bool showCreationDate = true;

        // One of the QPageSize names PdfExportPage offers ("A4", "A5", ...)
        // or "Custom", which uses customWidthMm x customHeightMm.
        QString pageFormat = QStringLiteral("A4");
        double customWidthMm = 148.0;
        double customHeightMm = 210.0;
        bool horizontal = false;
        PdfMargins margins;
        // When on, margins.left is the inside margin (next to the spine)
        // and margins.right the outside one, swapped on left-hand pages.
        bool mirrorMargins = false;
        // Extra paper around every edge that is trimmed off after printing,
        // added to the page size. Printers usually ask for 3 mm when
        // anything reaches the edge of the page.
        double bleedMm = 0.0;

        // Points, matching the C# app's FirstLineIndent/Spacing units.
        double firstLineIndentPoints = 15.0;
        double paragraphSpacingPoints = 5.0;

        // Print-book page order instead of a cover page: half-title,
        // blank, title page, copyright page (see PdfFrontMatter), and
        // conventional layouts for part, dedication and epigraph pages.
        bool printFrontMatter = false;
        PdfFrontMatter frontMatter;
        // Every chapter (and other manuscript item) starts on a right-hand
        // page, with a blank page inserted before it when needed.
        bool chaptersStartOnRight = false;
        // Add blank pages at the end until the page count is a multiple of
        // this: 1 (off), 2 or 4.
        int padPageCountTo = 1;
        // Extra space above each chapter heading, at the top of its first page.
        double chapterDropMm = 0.0;

        PdfPageNumberStyle pageNumberStyle = PdfPageNumberStyle::Dashed;
        PdfPageNumberPosition pageNumberPosition = PdfPageNumberPosition::BottomCenter;
        // No page number on the first page of each chapter -- the usual
        // printed-book convention.
        bool hidePageNumberOnChapterOpening = false;
        PdfRunningHeads runningHeads = PdfRunningHeads::None;

        // Inserts soft hyphens using the hyph_<language>.dic patterns found
        // by Hyphenator, so justified lines don't open wide gaps.
        bool hyphenate = false;
        // A hyphenation dictionary code, e.g. "es" or "en_US".
        QString hyphenationLanguage;
        // Never leave a paragraph's first line alone at the bottom of a
        // page, or its last line alone at the top of one; keep headings
        // and scene breaks with the text after them.
        bool widowOrphanControl = true;
        // What a scene-break paragraph ("***", "* * *", "#", a Markdown
        // rule, ...) is replaced with, centered. Empty = keep as written
        // (still centered).
        QString sceneBreakMark;
        // No first-line indent on the paragraph right after a heading or
        // a scene break -- the usual book convention.
        bool noIndentAfterBreaks = false;
        PdfChapterOpening chapterOpening = PdfChapterOpening::Plain;
        int dropCapLines = 3;

        // Writes PDF/X-4, the print-exchange standard (with an sRGB output
        // intent), instead of a plain PDF.
        bool pdfX4 = false;
        // Black-and-white interior: every color is written as gray, and
        // PrintPreflight warns about text that isn't pure black.
        bool grayscale = false;
        // Lowest page count the printer accepts for the chosen paper and
        // binding, checked by PrintPreflight. 0 = don't check.
        int minimumPageCount = 0;
        // Lowest acceptable resolution for images inside the PDF.
        int minimumImageDpi = 150;

        PdfCoverSettings cover;

        PdfTextStyle titleStyle{ QStringLiteral("Georgia, serif"), 24, QStringLiteral("#333333"),
                                  QStringLiteral("center"), true, false };
        PdfTextStyle headingStyle{ QStringLiteral("Georgia, serif"), 18, QStringLiteral("#444444"),
                                    QStringLiteral("left"), true, false };
        PdfTextStyle bodyStyle{ QStringLiteral("Times New Roman"), 12, QStringLiteral("#000000"),
                                 QStringLiteral("justify"), false, false };
    };

    // Font/size/color/alignment for one role in the generated EPUB's CSS
    // (see EpubExporter) -- the same per-role styling idea as the C# app's
    // StoryTextStyle, minus the Windows-registry font *file* lookup/
    // embedding it also did: that mechanism has no cross-platform
    // equivalent, so this only ever emits a CSS font-family hint and lets
    // the reading system substitute -- see EpubExporter's own doc comment.
    struct EpubTextStyle
    {
        QString fontFamily = QStringLiteral("Georgia, serif");
        int fontPointSize = 12;
        QString color = QStringLiteral("#000000");
        // CSS text-align value: left/center/right/justify.
        QString textAlign = QStringLiteral("left");
        bool bold = false;
        bool italic = false;
    };

    // Page padding, as a percentage of the viewport on each side -- the
    // reflowable-EPUB equivalent of a printed page's margins (see
    // EpubExporter, which turns these into CSS `body { padding: ... }`).
    // Mirrors the C# app's PdfSettings.Margins in shape (four independent
    // sides) though not in unit -- percentages, not points, since EPUB has
    // no fixed page size to measure points against.
    struct EpubMargins
    {
        double topPercent = 5.0;
        double bottomPercent = 5.0;
        double leftPercent = 5.0;
        double rightPercent = 5.0;
    };

    struct EpubSettings
    {
        // Last location a "Generate EPUB" actually wrote to -- ExportPage
        // always re-prompts before generating (see its own doc comment),
        // this is only remembered as that dialog's next starting
        // suggestion, never used to generate silently.
        QString outputPath;
        // Unlike the C# app (which modeled this field but never actually
        // read it during EPUB generation -- always emitted the nav
        // regardless), this one is honored: see EpubExporter::generate().
        bool appendIndex = true;
        // Path into the book's shared images folder (see
        // BookFileService::kImagesDirName), same convention as
        // Chapter::imagePath()/CoverPage::imagePath() -- empty means "no
        // cover image, EpubExporter generates a plain text title page".
        QString coverPath;

        EpubMargins margins;
        // CSS line-height multiplier (e.g. 1.5 = 150% of the font size).
        double lineHeight = 1.5;
        // Extra space after each paragraph, in em -- independent of
        // firstLineIndentEm; a novel typically uses one or the other, not
        // both, but nothing here forces that choice.
        double paragraphSpacingEm = 0.0;
        // Roughly 1-2 em is typical for a printed-book paragraph indent.
        double firstLineIndentEm = 1.5;

        // dc:language in the OPF -- an ISO 639-1 code (e.g. "en", "es").
        // Describes the manuscript's own language, unrelated to
        // LanguageManager's app-UI language.
        QString language = QStringLiteral("en");
        // dc:publisher / dc:rights in the OPF -- both optional, omitted
        // entirely if empty (see EpubExporter).
        QString publisher;
        QString rights;
        // dc:identifier in the OPF, e.g. an ISBN. If empty, EpubExporter
        // falls back to identifierUuid instead.
        QString isbn;
        // A UUID generated once (see EpubExporter::generate()) and reused
        // on every subsequent export as dc:identifier when isbn is empty,
        // so re-exporting the same book keeps the same identity instead of
        // minting a new one -- e.g. a random UUID -- every single time,
        // which is what the C# app did.
        QString identifierUuid;

        EpubTextStyle titleStyle{ QStringLiteral("Georgia, serif"), 28, QStringLiteral("#333333"),
                                   QStringLiteral("center"), true, false };
        EpubTextStyle headingStyle{ QStringLiteral("Georgia, serif"), 20, QStringLiteral("#444444"),
                                     QStringLiteral("left"), true, false };
        EpubTextStyle bodyStyle{ QStringLiteral("Georgia, serif"), 12, QStringLiteral("#000000"),
                                   QStringLiteral("justify"), false, false };
    };

    PdfSettings pdf() const;
    void setPdf(const PdfSettings &settings);

    EpubSettings epub() const;
    void setEpub(const EpubSettings &settings);

    // The editable measure WordCounterPage derives Words/Pages from a raw
    // character count with -- see WordCountTypes.h's own doc comment on why
    // only characters are ever actually counted. Per-book rather than a
    // device-wide app setting: average word/page length genuinely varies by
    // language and manuscript formatting, and it is this book's statistics
    // page that reads it.
    struct WordCountSettings
    {
        // Average characters per word, trailing space included (so a raw
        // character count divides cleanly into a word count) -- e.g. 5.5
        // for English prose.
        double charsPerWord = 5.5;
        // Average characters per manuscript page -- e.g. 1800, roughly a
        // standard double-spaced page at ~250 words/page.
        double charsPerPage = 1800.0;
    };

    WordCountSettings wordCount() const;
    void setWordCount(const WordCountSettings &settings);

private:
    void syncAndCheckStatus();

    mutable QSettings m_settings;
};

// On-disk JSON... well, QSettings key -- fixed English token, part of the
// file format. Must never change with the active language.
QString pdfPageNumberStyleToString(BookSettings::PdfPageNumberStyle style);
BookSettings::PdfPageNumberStyle pdfPageNumberStyleFromString(const QString &str);

// User-facing label for a PdfPageNumberStyle, through the language system.
QString pdfPageNumberStyleDisplayName(BookSettings::PdfPageNumberStyle style);

// Same pattern for the other PDF enums: fixed tokens on disk, translated
// labels for the UI.
QString pdfPageNumberPositionToString(BookSettings::PdfPageNumberPosition position);
BookSettings::PdfPageNumberPosition pdfPageNumberPositionFromString(const QString &str);
QString pdfPageNumberPositionDisplayName(BookSettings::PdfPageNumberPosition position);

QString pdfRunningHeadsToString(BookSettings::PdfRunningHeads heads);
BookSettings::PdfRunningHeads pdfRunningHeadsFromString(const QString &str);
QString pdfRunningHeadsDisplayName(BookSettings::PdfRunningHeads heads);

QString pdfChapterOpeningToString(BookSettings::PdfChapterOpening opening);
BookSettings::PdfChapterOpening pdfChapterOpeningFromString(const QString &str);
QString pdfChapterOpeningDisplayName(BookSettings::PdfChapterOpening opening);
