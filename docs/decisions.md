# StoryMakerQt design decisions

Running log of decisions made ahead of the code that will need them, so later
work (by Claude or anyone else) doesn't have to re-derive the reasoning.

## Text editor: content format and page rendering

Written before any editor UI existed. The editor has since been built
(`BookContentPage`, `EditorToolbar`, `FindReplaceBar` -- see ARCHITECTURE.md);
the reasoning below is why it works the way it does. Still open from this
section: the fixed page-width canvas was never built (the editor fills its
pane), and the adjacent-emphasis edge case below is not handled.

**Storage format: Markdown**, via Qt's own `QTextDocument::toMarkdown()` /
`setMarkdown()` (Qt 6.5+), not HTML. Verified directly (Qt 6.10) that
headings, bold, italic, bold+italic combined, blockquotes, and horizontal
rules (for scene breaks) all round-trip cleanly through
`setMarkdown() -> toHtml() -> toMarkdown()`. Plain text fits the existing
chunk-storage format (raw UTF-8, back-to-back) far better than HTML's markup
verbosity, and is diff/git-friendly if that ever matters.

**Known edge case to account for when the editor is actually built:** two
*adjacent* differently-styled runs with **no plain-text/whitespace separator
between them** (e.g. bold text ending exactly where italic text begins, no
space) can round-trip through `toMarkdown()` into ambiguous/malformed
emphasis markers (verified: produced things like `***text` with unbalanced
asterisks). This is a real, narrow case for actual prose -- word boundaries
almost always have a space -- but the editor should either (a) always insert
a zero-width or plain boundary character between differently-formatted runs
that touch, or (b) sanitize/validate on save. Do not assume naive
`toMarkdown()` output is always well-formed without handling this.

**Editing surface: Qt's native `QTextDocument`/`QTextEdit`**, not an embedded
browser (this is what actually replaces the C# app's WebView2 +
`contenteditable` div -- a real C++ text-layout engine instead of a browser
process, which is the actual "optimization over WYSIWYG-as-a-shortcut" win,
independent of file format).

**Page layout: Option 1 (pragmatic), explicitly chosen over live pagination.**
A fixed page-width editing canvas (width = configured export page size minus
margins, rendered as padding inside a normally-scrolling `QTextEdit`) rather
than a live paginated view with visible page-break gaps while typing. True
page breaks are computed only at export time via `QTextDocument::print()`/
`QPrinter`, which already paginates natively using the same page
size/margins set for editing (verified: `QTextDocument::setPageSize()`,
root-frame margins, and `pageCount()` all work as documented). Full live
pagination (custom-painted discrete page rectangles, computed from
`QAbstractTextDocumentLayout` block-bounding-rect metrics) was considered
and explicitly deferred -- real, moderate custom engineering, not worth
building speculatively before it's clear it's actually wanted.

`Interstitial::pageBreakBefore()`/`pageBreakAfter()` (see the Book/BookItem
architecture work) map directly onto `QTextBlockFormat::PageBreak_AlwaysBefore`/
`PageBreak_AlwaysAfter` (verified present and settable) -- confirms that
design lines up with how Qt actually implements page breaks.

## Book file format versions: a chain of one-step migrations

Book files carry their own format number (`formatVersion` in `book.json`), separate from the app
version, which only goes up when the layout inside the `.bkf` changes. Older formats are read by
running one migration per version step (N → N + 1) up to the current one, rather than one
converter per old format: adding a format is one new step, with no changes to the old ones.

- **Old formats are upgraded, never written.** Keeping a reader *and* writer for every past format
  would mean keeping every past set of model classes alive, and writing a newer book in an old
  format would drop whatever that format cannot hold. Saving always writes the current format; the
  original file survives in the dated backups `BookFileService::openBook()` takes. A "save as an
  older format" would be a separate chain of lossy downgrade steps, to build only if asked for.
- **Steps work on the raw files**, never through the model classes, so a released step keeps meaning
  the same thing as the app changes around it. The 0 → 1 step (the old Windows app) therefore spells
  out format 1's JSON field by field instead of going through `Book`/`Chapter` as the old importer
  did.
- **The file changes format only when the writer saves it.** Conversion happens on the session's
  working copy after the writer agrees to it on open; the first save asks again, and autosave skips
  books whose file is still in an older format. A book newer than the app is refused rather than
  opened, since saving it would lose whatever the newer format holds.
