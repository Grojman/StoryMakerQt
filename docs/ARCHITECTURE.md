# StoryMakerQt — Internals & Architecture

This document explains how StoryMakerQt actually works under the hood: the data model, how a
book is stored on disk, how the UI is put together, and how each subsystem (theming, language,
export, autosave, legacy import) fits into the whole. It is written for anyone who needs to
change or extend the code — including a future instance of Claude Code — not for end users. If
you just want to know how to *use* the app, read `USER_GUIDE.md` instead.

For narrower, point-in-time design decisions (why Markdown, why the text editor works the way it
does), see `decisions.md` in this same folder — this document is the durable map of the system,
that one is a running log of specific calls made before the code existed.

> A note on provenance: this codebase is a from-scratch C++/Qt rewrite of an earlier .NET/WPF/
> WebView2 app (`NewStoryMaker/StoryMaker` at the repo root, referred to below as "the old app" or
> "the C# app"). It is not a mechanical port — several places in this document call out things the
> old app got wrong, left unfinished, or never actually wired up, and how the rewrite fixes them.
> The old app's own code (`ProyectManager.cs`, `ChunkProcessor.cs`, `DataParser.cs`, `client/*.js`)
> is still the authoritative reference for `LegacyProjectImporter`'s conversion logic, documented in
> its own section below.

## Table of contents

1. [Big picture](#big-picture)
2. [Data model](#data-model)
3. [On-disk format: the `.bkf` file](#on-disk-format-the-bkf-file)
4. [Persistence services: BookFileService, BookSession, FileService](#persistence-services-bookfileservice-booksession-fileservice)
5. [App shell: MainWindow, MainPage, BookWorkspace, navigation](#app-shell-mainwindow-mainpage-bookworkspace-navigation)
6. [Feature pages, one by one](#feature-pages-one-by-one)
7. [Cross-cutting UI conventions](#cross-cutting-ui-conventions)
8. [Device-local vs. per-book settings: AppSettings and BookSettings](#device-local-vs-per-book-settings-appsettings-and-booksettings)
9. [Theming](#theming)
10. [Internationalization (i18n)](#internationalization-i18n)
11. [Export pipeline: PDF and EPUB](#export-pipeline-pdf-and-epub)
12. [Book format versions and legacy import](#book-format-versions-and-legacy-import)
13. [Logging](#logging)
14. [Build system, project layout, and translation workflow](#build-system-project-layout-and-translation-workflow)
15. [Known gaps and deliberately-out-of-scope features](#known-gaps-and-deliberately-out-of-scope-features)

---

## Big picture

StoryMakerQt is a Qt 6 Widgets desktop app (`QApplication`, no QML) for novelists: it manages one
"book" at a time — chapters, characters, locations, a notes corkboard, a chronology timeline, plot
threads, a free-form scratch workbench, a writing-progress graph, and PDF/EPUB export — all stored
in a single `.bkf` file per book.

The codebase is organized in three layers:

- **`src/models/`** — plain C++ classes with no Qt-widget dependencies (a `Book` doesn't know it's
  being edited by a `QListWidget`). Each has `toJson()`/`fromJson()`. This is "what a book *is*."
- **`src/services/`** — things that read/write files, talk to the OS, or hold app-wide state:
  `BookFileService` (the `.bkf` zip), `BookSession` (the type-aware save/load layer on top of it),
  `AppSettings`/`BookSettings` (preferences), `ThemeManager`/`LanguageManager` (look and language),
  `FileTracker` (the folder browser's filesystem watcher), `PdfExporter`/`EpubExporter`, `Logger`,
  and `LegacyProjectImporter`.
- **`src/pages/`** — one subfolder per tab in the book workspace (`bookcontent`, `characters`,
  `locations`, `notes`, `chronology`, `plots`, `workbench`, `wordcounter`, `settings`, `export`),
  plus `mainpage/` (the pre-book welcome screen) and `bookworkspace/` (the shell that hosts every
  tab once a book is open). This is "what the user actually sees and clicks."

The one-sentence data flow: `MainPage` opens a `.bkf` via `BookFileService` → gets a `Session`
(a working directory with the zip's contents extracted) → `BookSession::load()` turns that into an
in-memory `Book` → every page in `BookWorkspace` reads/writes that same `Book` object directly →
`BookSession::save()` (manual, autosave, or on close) serializes it back to JSON and re-zips it.

There is no MVC framework, no signal/slot event bus, no dependency-injection container. Widgets
hold a reference to the `BookSession`/`Book` they edit and call `markDirty()` after every mutation;
Qt's own signal/slot mechanism (`connect()`) is what ties one class's action to another's reaction.

## Data model

Every model class lives under `src/models/`. The hierarchy:

```
BookElement (abstract: id, name, toJson())
├── BookItem (abstract: + filePath, storageType(), reviewContent()/setReviewContent())
│   ├── Chapter        -- state, duration, position, includedInChronology, summary, notes, content, imagePath
│   └── Interstitial    -- kind, title, content, pageBreakBefore/After, includeInTOC, includeInPageNumbering
├── Character          -- tags, imagePath, description, personality, objectives, data (DataEntry[])
├── Location            -- tags, imagePath, description, data (DataEntry[])
├── Note                 -- color, xFraction/yFraction, width/height, connections (Connection[])
├── ChronologyEvent  -- duration, position
├── Subplot             -- summary, status, linkedCharacterIds
└── FieldTemplate      -- fields (TemplateField[]) -- used for both character and location templates
```

Plus a few standalone value types with no `BookElement` base (they don't need an id/name):
`DataEntry` (id, key, value — a custom field on a Character/Location), `TimeValue` (value + unit,
used for chapter/event duration and position), `CoverPage` (imagePath, subtitle), `WordCountGoal`,
`WordCountSample`, `TemplateField`.

**`Book`** (`src/models/Book.h/.cpp`) is the whole in-memory project. It owns:

- Scalar metadata: `title`, `author`, `createdAt`, `appVersion`, `cover` (a `CoverPage`, not a bare
  path — deliberately richer than the old app's `PdfSettings.CoverPath`, which was only ever an
  export setting, never real book content), `about`, and `mainPlotSummary`/`mainPlotStatus`.
- `items()` — a `std::vector<std::unique_ptr<BookItem>>`: the manuscript itself, `Chapter` and
  `Interstitial` mixed together in reading order. Polymorphic on purpose, so a future `BookItem`
  subclass (a new front-matter type, say) needs no changes to `Book`, `BookSession`, or the export
  pipeline — only a new `storageType()` string and a `BookSession::load()` case.
- Seven `QVector`s: `characters()`, `characterTemplates()`, `locationTemplates()`, `locations()`,
  `notes()`, `chronology()`, `subplots()`, `wordCountGoals()`, `wordCountHistory()`.

**Why `mainPlotSummary` is a real `Book` field, not `subplots()[0]`.** The old C# app stored the
book's central throughline as the first entry of its subplot list, distinguished from a real
subplot only by a hardcoded empty title — nothing stopped a user from deleting or reordering it
away. `Book` gives it its own field (with its own `Subplot::Status`) precisely to remove that
footgun. `LegacyProjectImporter` re-derives this from the old convention on import (see
[Book format versions and legacy import](#book-format-versions-and-legacy-import)).

**Why `Note` has no visible "position" concept beyond `xFraction`/`yFraction`.** A note's board
position is stored as a *fraction* of the notes board's on-screen size at the time it was last
placed — not raw pixels — specifically so a board laid out at one window size still looks roughly
right after the window is resized or the book is reopened at a different resolution. `NotesPage`
re-derives every note's actual pixel position from `fraction × current viewport size` on every
resize. Size (`width()`/`height()`, `-1` meaning "never manually resized, keep auto-fitting to
text") is deliberately *not* scaled this way — text shouldn't get bigger or smaller just because
the window did.

**Id allocation.** No model class persists a running "next id" counter. `BookSession::allocateXxxId()`
(one method per collection: `allocateItemId()`, `allocateCharacterId()`, ...) simply returns
`1 + max(existing ids)`, or `1` for an empty collection. A `DataEntry`'s id (nested inside a
Character/Location, not a top-level `Book` collection) is instead allocated locally by whichever
page adds one, same formula, scoped to just that element's own `data()` vector.

**A recurring discipline worth knowing before you touch any page:** because `Book`'s collections
are `QVector`s and `std::vector`s (not maps, not lists of pointers), any `append()`/`erase()`
call can reallocate the whole backing array and invalidate pointers/iterators held from before
the call. Every page therefore tracks the *currently edited item's id* (an `int`, e.g. `m_editingId`
on `CharactersPage`), never a raw pointer, and re-resolves it via a `findXxxById()` helper inside
every slot that might run after a mutation. This pattern repeats verbatim across
`CharactersPage`, `LocationsPage`, `PlotsPage`, `FieldTemplateEditor`, and `NotesPage`. If you add
a new list-editing page, follow it.

## On-disk format: the `.bkf` file

A `.bkf` is a plain zip archive (via QuaZip's `JlCompress`), laid out like this once extracted:

```
book.json                    -- Book's scalar fields (see Book::toJson()) + the manuscript's reading order
chapters/<id>.json           -- one JSON file per BookItem (Chapter or Interstitial), named by numeric id
characters.json              -- QJsonArray of every Character
locations.json                -- QJsonArray of every Location
notes.json                     -- QJsonArray of every Note
chronology.json               -- QJsonArray of every ChronologyEvent
subplots.json                  -- QJsonArray of every Subplot (main plot is NOT in here, see above)
charactertemplates.json    -- QJsonArray of every character FieldTemplate
locationtemplates.json     -- QJsonArray of every location FieldTemplate
wordcountgoals.json         -- QJsonArray of every WordCountGoal
wordcounthistory.json      -- QJsonArray of every WordCountSample
settings.ini                     -- BookSettings: per-book PDF/EPUB export settings (see below)
images/                          -- shared pool of every image the book owns (chapter headers, cover, portraits, ...)
workbench/                    -- real, arbitrarily-nested folders and .md files (see below) -- not JSON at all
```

Folder/file name constants live as `static constexpr const char *` members on `BookFileService`
(`kManuscriptDirName`, `kCharactersFileName`, `kImagesDirName`, `kWorkbenchDirName`, ...) — always
reach for those instead of a fresh string literal if you touch this layer.

`book.json`'s `"items"` array records reading order as `{type, id}` pairs (`Book::ItemRef`) —
`type` is a fixed English token (`"chapter"` / `"interstitial"`, from each class's own
`storageType()`) telling `BookSession::load()` which concrete class's `fromJson()` to call for
`chapters/<id>.json`, without that file needing to embed its own type.

**Why chapters/interstitials get one file each but every other collection is one shared JSON
array.** A manuscript item is (a) potentially large (a whole chapter's prose) and (b) something a
future feature might want to touch individually (partial sync, diffing, etc.) — see
`BookItem.h`'s own doc comment. Every other collection (characters, notes, ...) is small and only
ever read/written as a whole, so one array file is simpler and there's no benefit to splitting it.

**Why `workbench/` is real files, not JSON.** Unlike every other page, the Workbench is
deliberately *not* modeled as a `Book` collection at all. A workbench folder just *is* a real
filesystem folder; a workbench file just *is* a real `.md` file. `WorkbenchStorage`
(`src/pages/workbench/WorkbenchStorage.h/.cpp`) is a thin wrapper over `QDir`/`QFile` operating
directly on that directory inside the session's working copy — no id/parent-id header + separate
content-chunk indirection the way the old C# app modeled it (and the way every *other* collection
here still conceptually mirrors). Because it's already real files/folders, it round-trips through
the zip archive for free, with zero extra code in `BookFileService`.

**Rich text is stored as Markdown, everywhere.** Chapter/interstitial content, character
description/personality/objectives, location description, subplot summaries, workbench file
content, the main plot summary, and `Book::about()` are all Markdown strings, produced by
`QTextEdit::toMarkdown()` and loaded back via `setMarkdown()`. This was a deliberate choice over
the old app's raw `contenteditable` HTML — see `decisions.md` for the full reasoning (short
version: a real `QTextDocument`/`QTextEdit` replaces the old WebView2 + HTML editing surface with
actual native text layout, and Markdown is far less verbose than HTML for the same content, which
matters for the back-to-back-strings-in-one-file chunk format the old app used and which this
format's per-field JSON strings inherit the same "keep it compact" instinct from). One documented
edge case: two *adjacent*, differently-styled runs with no separating whitespace can round-trip
into malformed emphasis markers (e.g. `***text`) — see `decisions.md` for the exact repro and the
two mitigation options considered.

## Persistence services: BookFileService, BookSession, FileService

Three layers, each knowing strictly more than the one below it:

**`FileService`** (`src/services/fileservice/`) — the bottom layer. Generic create/read/update/
delete over a single file path. Knows nothing about books, JSON, or zips. Every other persistence
class goes through this instead of touching `QFile` directly.

**`BookFileService`** (`src/services/bookfileservice/`) — owns every *filesystem* operation around
a `.bkf`: creating one from scratch (`createBook()` — writes a fresh `book.json`, empty
`chapters/`/`images/`/`workbench/` dirs, and `"[]"` into every collection file), deleting one,
opening one (`openBook()` — copies the archive, extracts the copy into a fresh per-open **session**
directory under `QStandardPaths::AppDataLocation`, so several different books can be open
at once without stepping on each other), saving one back out (`saveBook()` — re-zips the session's
working directory), and closing one (deletes the session directory). It also exposes byte-level
read/write helpers for `book.json`, per-item manuscript files, and whole-collection array files —
"just bytes, JSON-shaped" — with **no knowledge of `Book`/`BookItem`** at all; that type-awareness
is `BookSession`'s job, one layer up.

*Locking:* `openBook()` holds an advisory `QLockFile` (stored centrally under `AppDataLocation`,
not next to the `.bkf` itself, so locking never needs write access to the user's tracked folder)
for as long as the session is open, so the same book can never be opened twice at once — by this
process or another running instance. `isLocked()`/`lockOwner()` let a caller check and show *who*
already has it open (app name + hostname) before even attempting to open.

*Saving is atomic, and every open leaves a backup.* `saveBook()` zips the working directory to a
sibling `.tmp` file and then moves it over the destination with a single replace-in-place rename
(`std::filesystem::rename`) — there is no moment at which the book's path holds anything but a
complete archive, old or new. `openBook()` also copies the book, as it is on disk before the
session touches it, into `AppDataLocation/backups/<name>-<hash>/<file-mtime>.bkf` (`backupBook()`;
skipped if that exact version is already there, pruned to the newest `kMaxBackupsPerBook`). The
welcome page's right-click ▸ **Show Backups** opens that folder; restoring is just copying a file
back out.

*Crash recovery:* every session directory gets a small `.session.json` manifest
(`sessionId`, `sourcePath`, `openedAt`, `appVersion`) written at open time. `closeBook()` deletes
the whole session directory — that's what marks a session as *cleanly* closed.
`findUnclosedSessions()` scans for session directories that exist on disk, aren't tracked by *this*
`BookFileService` instance, and whose source book isn't currently locked by some other live
process — i.e., genuinely abandoned by a run that didn't shut down properly (crash, killed
process, power loss), as opposed to one that's simply open right now elsewhere.
`adoptUnclosedSession()` takes one over as-is (its leftover content is presumed newer than
whatever was last saved), rather than re-extracting a fresh copy from the original file.
`MainWindow::offerCrashRecovery()` is the UI for this, called once from `main.cpp` at startup: for
each abandoned session it offers **Recover** (adopt it, open it, and mark it dirty so the writer
reviews before saving), **Discard** (`discardUnclosedSession()`), or **Decide Later** (left on disk,
offered again next launch). A recovery that fails to load is never deleted
(`releaseSession()` drops the lock but keeps the files).

What a recovered session actually contains is whatever had reached the session directory: the
last save's content, everything the Workbench wrote (it writes through on every keystroke), and
`BookSettings` changes. Edits to the in-memory `Book` made after the last (auto)save are not on
disk anywhere and cannot be recovered — which is what autosave's short delay is for.

**`BookSession`** (`src/services/booksession/`) — the type-aware layer every page actually talks
to. `BookSession::load(fileService, session)` reads `book.json` (→ `Book::fromJson()`), then walks
`book.loadedItemOrder()` reading each manuscript item's own JSON and dispatching on its `type`
token to `Chapter::fromJson()`/`Interstitial::fromJson()`, then reads every collection file into
its matching `QVector`. `save()` does the mirror image — plus deleting any `chapters/<id>.json`
file on disk whose id is no longer present in `book.items()` (so removing an item, then saving,
actually removes its file rather than leaving an orphan). Also owns:

- **The dirty/save model.** Every mutation any page makes goes through `markDirty()`; nothing
  reaches disk until `save()` is called (by the toolbar Save button, `Ctrl+S`, the autosave timer,
  or the close-book save prompt). `save()` returns false on failure and **no caller may ignore
  that**: inside the workspace every save goes through `BookWorkspace::save()`, which tells the
  writer (once per failure streak for autosave, so it doesn't re-raise every few seconds), and
  `MainWindow::resolveUnsavedChanges()` refuses to close a book whose save failed unless the
  writer explicitly chooses to lose the changes. `dirtyChanged(bool)` fires only on the clean→dirty edge (so the
  Save button's enabled state doesn't spam-toggle); `changed()` fires on *every single* `markDirty()`
  call, dirty or not — that's what `BookWorkspace`'s autosave timer listens to, since it needs
  "an edit just happened" on every keystroke to correctly debounce to some time after the *last*
  edit, not just the first one.
- **Id allocation** — see [Data model](#data-model) above.
- **Real word counts.** `wordCountOf(itemId)` / `totalWordCount()` count actual words
  (`TextStats::countWordsInMarkdown()` — Markdown markup stripped, then letter/digit runs with
  inner apostrophes and hyphens), cached per item and recounted only when that item's content
  string changed, so they are cheap to call on every keystroke.
- **`recordWordCountSample()`** — sums every manuscript item's `reviewContent().size()` (character
  count) and the real word total, and either updates *today's* `WordCountSample` (if one already exists — a second edit
  later the same day) or appends a new one, keeping `wordCountHistory()` sorted by date. Called
  after every chapter/interstitial content edit *and* once at the end of `load()` — the load-time
  call is what correctly records a day the book was merely *opened* but never actually edited as
  "0 characters written," rather than that day silently having no sample at all (see
  `WordCountSample`'s own doc comment on why a missing day would otherwise be ambiguous with a
  day nothing happened).

## App shell: MainWindow, MainPage, BookWorkspace, navigation

**`main.cpp`** installs the crash logger (`std::set_terminate`), applies persisted font sizes,
installs bundled fonts (`ThemeManager::installBundledFonts()`), constructs every long-lived
service (`AppSettings`, `FileTracker`, `BookFileService`, `ThemeManager`, `LanguageManager`),
restores the persisted language/theme, builds `MainWindow`, and — if launched with a `.bkf` path
as a CLI argument (used by the "restart to apply a new language" flow, and by double-clicking a
`.bkf` file on the OS) — opens straight into that book's workspace instead of the welcome page.
The whole `app.exec()` call is wrapped in try/catch so an otherwise-uncaught exception from any
slot gets logged instead of silently crashing with no trace.

**`MainWindow`** (`src/MainWindow.h/.cpp`) owns a `QStackedWidget` holding exactly two widgets:
`MainPage` (index 0, always exists) and, once a book is open, a `BookWorkspace` (index 1,
replaced wholesale — old one `deleteLater()`d — if a second book is opened without closing the
window). `resolveUnsavedChanges()` is the one place the save/discard/cancel prompt for unsaved changes
lives; `closeEvent()` and `closeCurrentBook()` (the nav bar's **Close Book** — back to the welcome
page without quitting) both go through it. The window title shows the open book's file name and
the platform's unsaved-changes marker. `restartApplication()` (used after a language change — see [Internationalization](#internationalization-i18n))
reuses that exact same prompt by calling `close()` internally, then relaunches the process with
the same book path as a CLI argument.

**`MainPage`** (`src/pages/mainpage/`) is the welcome/start screen: greeting + app branding header,
a folder browser (backed by `FileTracker`) with create-folder/create-book/**import-legacy-book**
controls, and a recent-files panel (backed by `AppSettings::recentFiles()` — not present in the
old C# app). Opening a book (double-click, Enter, or a recent-files row) goes through
`BookFileService::openBook()` + a locked/missing-file check, then emits `bookOpened(Session)`,
which `MainWindow::enterBookWorkspace()` turns into a `BookSession::load()` + a fresh
`BookWorkspace`.

**`BookWorkspace`** (`src/pages/bookworkspace/`) is the screen shown once a book is open. It:

1. Owns the `BookSession` for the life of the window.
2. Builds **all eleven** tab pages up front from `NavPages::all()` (`src/pages/NavPages.h/.cpp` —
   the single source of truth for the tab list: `{GroupID, iconPath, label}`, in display order,
   rebuilt fresh on every call rather than cached, because `label` goes through `tr()` and the app
   supports live language switching), keeps them all alive inside a `QStackedWidget`, and records
   each one's stack index in a `QHash<GroupID, int>`. "Showing a page" is just
   `setCurrentIndex()` via that map — there is no lazy construction or teardown of pages between
   tab switches, which is why several pages explicitly re-derive state in `showEvent()` (e.g. a
   character/location template combo, since Settings ▸ Templates can edit that list while the page
   sits idle in the background).
3. Hosts two independent, purely-presentational navigation widgets, both driving the *same*
   `BookWorkspace::navigateTo(GroupID)`:
   - **`TopNavBar`** — always-visible row of checkable, auto-raised `QToolButton`s in an exclusive
     `QButtonGroup`, one per `NavPages` entry, plus Search, Save (enabled only while the session
     is dirty) and Close Book buttons.
   - **`RadialNavDialog`** — a frameless, translucent, always-on-top circular popup (arranged via
     `angle = (2π / n) × index`, same formula the old app's JS wheel used), opened by a **hold
     Ctrl, tap Tab** gesture captured by an app-wide `eventFilter` installed on `qApp` itself
     (not just this widget, so the gesture works regardless of which child widget has focus).
     Selection either happens by clicking an option directly, or by **releasing** Ctrl or Tab while
     hovering one (`RadialNavDialog::hoveredPage()`, polled at release time).
4. Owns the **autosave timer**: a single-shot `QTimer`, restarted (not merely started) to
   `AppSettings::autosaveDelaySeconds() × 1000` ms on every `BookSession::changed()`, but only
   armed if `AppSettings::autosaveEnabled()` is true *at that moment*; on fire, it re-checks
   `autosaveEnabled()` again (so toggling the setting off mid-countdown correctly cancels the
   pending save) and calls the exact same `BookSession::save()` the toolbar button uses — nothing
   on disk distinguishes an autosaved file from a manually saved one.

5. Owns the two workspace-wide commands: **book-wide search** (`SearchDialog`, `Ctrl+Shift+F` —
   reads the in-memory `Book` plus the workbench folder, returns a `{page, id, searchText}` hit,
   and `BookWorkspace::openSearch()` navigates there via each page's `revealItem()`/`selectById()`)
   and **focus mode** (`F11` or the editor's Focus button — hides the nav bar, tells
   `BookContentPage::setFocusMode()` to hide everything but the editor, and takes the window full
   screen).

## Feature pages, one by one

Each page below is one tab inside `BookWorkspace`, one `GroupID`, and reads/writes one (or a
couple) `Book` collection(s). All of them share the conventions in
[Cross-cutting UI conventions](#cross-cutting-ui-conventions) — this section only calls out what's
*specific* to each.

### Book Content (`GroupID::Chapters`, `src/pages/bookcontent/`)

The default tab on opening a book. `BookContentPage` edits `Book::items()` — `Chapter` and
`Interstitial`, reorderable by drag-and-drop in the left list (`QAbstractItemView::InternalMove`).
On a drop, rather than trying to interpret Qt's `rowsMoved` source/destination parameters
("easy to get subtly wrong" per the code's own comment), it just re-reads the list's current
visual order (each row keeps its item's id in `Qt::UserRole`) and rebuilds `Book::items()` from
scratch to match.

The editor pane's fields swap based on the selected item's concrete type: a `Chapter` shows a
state badge + a chronology panel (an "include on timeline" checkbox plus duration/position
spinboxes + unit combos — **this panel is the only place `Chapter::duration()`/`position()`/
`includedInChronology()` are ever written**; `ChronologyPage`'s chapter timeline only reads them);
an `Interstitial` shows a `Kind` combo, a title field (disabled with a "computed automatically"
placeholder when `kind == Part`, since `Book::renumberParts()` owns Part titles), and four
export-behavior checkboxes (page breaks, TOC inclusion, page-numbering inclusion).

**Review mode**: "Create Review" swaps a `QStackedWidget` to `ReviewPanel` — a left read-only
snapshot of the item's *current* content next to a right, empty, focused draft editor. Confirm
writes the draft back via `setReviewContent()`; Discard writes nothing. Only one review can be in
progress at a time (`m_reviewingItemId`). This is a deliberately small feature — literally "edit a
copy of the content field, then choose to keep it or not" — not a full second manuscript-item
editor; see `docs/decisions.md` for a note on a possible future fuller version.

Every keystroke in the main content editor writes to the model (`setReviewContent()`), calls
`markDirty()`, **and** calls `BookSession::recordWordCountSample()` — the manuscript editor is the
one place that keeps the word-count history current in real time. A label under the editor shows
the real word count of the item and of the whole book.

Around the editor itself:

- **`EditorToolbar`** (`src/widgets/`) — bold/italic/underline, paragraph style (body / heading
  1-3), bulleted and numbered lists, block quote, scene break (a Markdown horizontal rule). It
  offers only formatting that survives the Markdown round-trip, which is why paragraph alignment
  is not on it (the `Ctrl+L/E/R/J` shortcuts still exist, but alignment is **not** stored in
  Markdown and is lost on reload — a known gap, see the end of this document).
- **`FindReplaceBar`** (`src/widgets/`) — `Ctrl+F` / `Ctrl+H`, wrap-around search, match case,
  whole words, Replace All as a single undo step.
- **`ReferencePanel`** — a toggleable third splitter pane: the chapter's own **Summary** and
  **Notes** (the only place `Chapter::summary()`/`notes()` are edited — the legacy importer has
  always filled them), plus read-only character and location sheets, with entries whose name
  appears in the current chapter listed first and in bold.
- **Import from File...** (in the + menu) — `ManuscriptImporter` (`src/services/manuscriptimport/`)
  turns a `.docx`, `.md` or `.txt` into chapters, split at the file's own chapter headings.

### Characters (`GroupID::Characters`, `src/pages/characters/`) and Locations (`GroupID::Locations`, `src/pages/locations/`)

List-on-left / form-on-right editors over `Book::characters()` / `Book::locations()`.
`LocationsPage` is, per its own doc comment, "a deliberate, near-exact copy of `CharactersPage`" —
same tags-as-chips list, same "Details" custom-field rows (`DataEntry`, committed on
focus-out/`editingFinished`, not per keystroke), same field-template "Apply template..." combo
(appends one `DataEntry` per `TemplateField` from `Book::characterTemplates()`/
`locationTemplates()`), same shared `ImagePickerDialog` for portraits/photos. The only functional
difference: Character has three rich-text fields (description, personality, objectives);
Location has one (description). Both lists have a filter box above them that narrows the list to
entries whose name or any tag contains the typed text (rows are hidden, not rebuilt, and the entry
being edited always stays visible). This duplication is intentional rather than a shared base class —
the two are similar enough to *look* refactorable but different enough (field count, template
collection, allocated-id namespace) that the code stays simpler kept apart.

### Notes (`GroupID::Notes`, `src/pages/notes/`)

The one page that isn't list+form: a `QGraphicsScene`/`QGraphicsView` corkboard. Each `Note`
becomes a draggable, resizable `NoteItem` (double-click to edit its text in place; 4 corner resize
handles; auto-grows to fit content down to a floor of 70×40px, `max(contentFloor, manualOverride)`
on each axis so a manual resize can only ever grow past that floor, never shrink under it). Four
edge `ConnectorHandle`s per note support press-drag-release to another note's handle, which
becomes both a visual `ConnectionItem` line and a `Note::Connection` entry
(`Connection(fromSide, ConnectionInfo(toSide, targetNoteId))`) appended to the *source* note.
Deleting a note cascades: every connection touching it (its own list, and any dangling reference
from *other* notes pointing at it) is cleaned up too.

Position is stored as `xFraction`/`yFraction` (see [Data model](#data-model)); `NotesPage`
re-derives every note's actual pixel position on every board resize via a custom
`NotesGraphicsView::resized` signal.

### Chronology (`GroupID::Chronology`, `src/pages/chronology/`)

Two stacked `TimelineWidget`s: a **read-only** one showing every `Chapter` with
`includedInChronology() == true` (editable only from Book Content — its empty-state text says so
explicitly), and an **editable** one over `Book::chronology()` (add/edit via `EventDialog`, delete
via right-click). Neither auto-refreshes continuously; both re-derive their entry list on local
edits and (the chapter one only, since it can go stale in the background) on `showEvent()`.

`TimelineWidget` lays out overlapping entries into non-overlapping horizontal "lanes" with a
greedy interval-scheduling algorithm: sort entries by start time, then for each one reuse the
first existing lane whose last entry already ended by this one's start, or open a new lane if
none qualify. `TimeValue::toSeconds()` is what lets entries recorded in different units (Days vs.
Weeks) compare correctly. This recompute happens only in `setEntries()`/`resizeEvent()` — "a
snapshot recalculated when shown or when its data changes, not a continuously-simulated view," per
its own doc comment.

### Plots (`GroupID::Plots`, `src/pages/plots/`)

Two parts on one page: a fixed **Main Plot** header section (status combo + summary editor)
writing straight to `Book::mainPlotSummary()`/`mainPlotStatus()` — no add/delete affordance, it's
not a list entry — and a **Subplots** list+editor below it (`Book::subplots()`, same list+form
idiom as Characters/Locations) with a "Characters involved" chip list backed by
`Subplot::linkedCharacterIds()`. `PlotsPage` is what enforces the contract documented on that
field itself: any linked id that no longer resolves against `Book::characters()` (the character
was deleted elsewhere) is silently dropped from both the displayed chips *and* the persisted list,
every time the subplot's editor pane loads.

### Workbench (`GroupID::Workbench`, `src/pages/workbench/`)

A `QTreeWidget` mirroring a real folder tree (`WorkbenchStorage`, see
[On-disk format](#on-disk-format-the-bkf-file)) with a right-hand title+content editor for
whichever file is selected. Content writes go straight to disk (`WorkbenchStorage::writeContent()`)
on every `textChanged` — this page does **not** stage edits in the in-memory `Book` the way every
other page does, because there is no `Book` collection here at all; `BookSession::markDirty()` is
still called on every edit purely to keep the "unsaved changes" UI indicator honest, since the
actual bytes only reach the *saved* `.bkf` when `BookSession::save()` re-zips the whole working
directory regardless of which page wrote what. The tree itself is a pure read-back projection of
`WorkbenchStorage::entries()`, rebuilt wholesale after every structural change rather than patched
incrementally.

### Word Counter (`GroupID::WordCounter`, `src/pages/wordcounter/`)

A hand-painted (`QPainter`, no charting library) graph of writing progress plus recurring goals as
reference lines. Every `WordCountSample` carries the day's character total and, since real counting was added, its
real word total (`totalWords`, absent from samples written by older builds). The Words metric
uses the real figure wherever both ends of a bucket have one (`WordCountStatsPoint::words`,
`WordCountStats::wordsOn()`) and falls back to estimating from characters via
`BookSettings::WordCountSettings::charsPerWord` only across older samples — mixing a counted and
an estimated total in one subtraction would show a false jump on the day of the upgrade. "Pages"
is always an estimate (`charsPerPage`); a page count only exists once a layout does. Two independent
controls — metric (Characters/Words/Pages) and bucket granularity (Day/Week/Month) — drive what's
plotted; a `WordCountGoal` only ever appears as a reference line when its own `period()` matches
the current bucket granularity (deliberately the same enum, so that's a plain equality check).
`WordCountStats` (the bucket-math/label logic) is pure logic with no widget or file I/O
dependencies, called out in its own doc comment as easy to unit-test if this project ever grows a
test target.

### Settings (`GroupID::Settings`, `src/pages/settings/`)

A "System Preferences"-style shell: category list (Appearance, Fonts, Language, Autosave,
Templates, Book Info) + a live search box that filters across every category's declared
`SettingsSearchEntry` list and jumps straight to (and focuses) a matching control. See
[Device-local vs. per-book settings](#device-local-vs-per-book-settings-appsettings-and-booksettings)
and [Theming](#theming)/[Internationalization](#internationalization-i18n) for what each category
actually does.

### Export EPUB / Export PDF (`GroupID::ExportEpub`/`ExportPdf`, `src/pages/export/`)

Each is a full settings form over its half of `BookSettings` (see below) plus a "Generate..."
button. See [Export pipeline](#export-pipeline-pdf-and-epub). The EPUB page also carries
**Export Word Manuscript...** — `DocxExporter` (`src/services/docxexporter/`), a settings-free
`.docx` in standard manuscript format (12 pt Times New Roman, double-spaced, one-inch margins,
title page with a rounded word count, each chapter on a new page), written as WordprocessingML
straight into a zip via QuaZip, the same way `EpubExporter` works.

## Cross-cutting UI conventions

A handful of patterns recur across nearly every page in this codebase. If you're adding a new one,
match these:

- **Mutate the model, then `markDirty()`, every time** — there is no separate "Save this field"
  step anywhere inside a page; persistence to disk is entirely `BookSession`'s job, triggered
  later (manual Save, autosave, or window close), never the page's.
- **Re-resolve by id, never hold a pointer across a call that might mutate a `QVector`** — see
  [Data model](#data-model)'s id-allocation section.
- **`QSignalBlocker` around every field-population pass.** Loading an item's data into its editor
  widgets always wraps every one of those widgets in a `QSignalBlocker` first, so the act of
  *displaying* existing data is never itself misread as a *user edit* that would trigger a
  spurious `markDirty()`/write-back.
- **Spell checking comes with `installRichTextShortcuts()`.** That function also calls
  `installSpellCheck()` (`src/services/spellchecker/`), so every rich-text field gets spelling
  underlines and right-click suggestions / Add to Dictionary / Ignore. `SpellChecker` is one
  shared instance over Hunspell, an **optional** build dependency (`STORYMAKER_HAVE_HUNSPELL`);
  without it the class still links and simply reports itself unavailable. Dictionaries
  (`<code>.aff` + `<code>.dic`) are looked for in a bundled `dictionaries/` folder, the per-user
  one, and the system Hunspell locations on Linux. One trap worth knowing:
  `QSyntaxHighlighter::rehighlight()` closes an edit block, which makes the document emit
  `contentsChanged` and the editor emit `textChanged` — which every page treats as an edit. The
  highlighter therefore only ever re-checks with the document's signals blocked
  (`SpellHighlighter::recheck()`); calling plain `rehighlight()` would mark every open book
  unsaved the moment the spelling language changes.
- **Rich text fields use `QTextEdit` + `installRichTextShortcuts()`** (`src/widgets/
  RichTextShortcuts.h/.cpp`) — a free function, not a base class, that wires
  `QKeySequence::StandardKey` Bold/Italic/Underline (auto-adapts Ctrl vs. Cmd per platform) plus
  hardcoded Ctrl+L/E/R/J paragraph alignment, each shortcut scoped
  `Qt::WidgetWithChildrenShortcut` so it only fires while that specific editor has focus. Every
  rich-text field in the app (chapter content, character description, subplot summary, workbench
  files, ...) goes through this same function.
- **List pages show "(Untitled X)" rather than a blank row** when an item's name is empty
  (Subplot, FieldTemplate) — never a literally empty, unclickable-looking list entry.
- **Confirm destructive deletes with a `QMessageBox::question`**; non-destructive removals (a tag,
  a custom-field row, a note's connection) do not prompt.
- **`showEvent()` re-derives anything another page could have changed in the background** — since
  every tab page is constructed once and kept alive for the whole session rather than torn down
  between visits (see `BookWorkspace` above), a page can't rely on its own constructor having seen
  the latest state of something it doesn't itself own (e.g. `CharactersPage`'s template combo
  after a visit to Settings ▸ Templates).

## Device-local vs. per-book settings: AppSettings and BookSettings

Two settings services exist because two different questions need two different answers to "does
this travel with the book file."

**`AppSettings`** (`src/services/appsettings/`) — things that must **not** be inside a `.bkf`:
last-opened file, tracked folder path, active language catalog, active theme name, UI/editor font
sizes, autosave enabled/delay, and the recent-files list. Backed by `QSettings::IniFormat` (a
plain, human-readable `.ini`, not the Windows registry — cross-platform on purpose) at
`QStandardPaths::AppConfigLocation/settings.ini`. Every setter calls `sync()` immediately — there
is deliberately no separate "commit" step to forget, called out explicitly as the fix for a real
bug in the old C# app's `Settings`/`GoDirectoryBack()`, which mutated an in-memory setting object
and never actually persisted it.

**`BookSettings`** (`src/services/booksettings/`) — export/formatting settings that belong to *one
specific book*: PDF layout/margins/styles/page-numbering, EPUB layout/margins/styles/metadata,
and the word-count characters-per-word/characters-per-page ratios. Backed by a `settings.ini`
living directly *inside* the session's content directory, so it's swept into the `.bkf` zip by the
exact same `saveBook()` call that saves everything else — no `BookFileService` changes were needed
to add this file. PDF and EPUB settings are two separate, independently-shaped structs/`QSettings`
groups rather than one shared type, correcting a real old-app bug where EPUB export reused the PDF
`PdfSettings` type even though several of its concepts (fixed `Margins` in points, pixel-precise
`TextStyle`s) don't apply to a reflowable format at all. Neither struct duplicates `Title`/
`Author`/`CreationDate`/`About` — both exporters read those straight from the live `Book` instead,
correcting another old-app pattern where the export settings type accreted a second, easily
desynced copy of real book content.

## Theming

`ThemeManager`/`Theme` (`src/services/thememanager/`) discover themes by scanning `themes/*.json`
in two places: the read-only folder shipped with the app (see `AppPaths::bundledDataDirs()` — next
to the executable in a build tree or on Windows, `share/storymaker/` in a Linux install, the
bundle's `Resources/` on macOS) and the writer's own `AppDataLocation/themes`, where every theme
they create or edit is saved. A user theme with the same name as a bundled one replaces it in the
list; built-in themes themselves cannot be deleted. They are loose files, not a Qt resource,
specifically so a theme can be added or hand-edited with no rebuild (same reasoning as
translation catalogs, below). The app ships four
(Light, Dark, Sepia, High Contrast). A theme JSON has a name, a dark/light flag (UI metadata only —
there is no OS-dark-mode auto-detection; theme choice is fully manual), title/body font family, 14
`QPalette` role colors, 5 semantic "accent" colors (primary/success/warning/danger/info — used for
things like chapter-state badges and subplot-status circles so those stay theme-consistent instead
of hardcoding a color), and 3 editor-page colors (background/border/margin-guide, for the future
paginated text-editor canvas).

`ThemeManager::setTheme()` applies a theme app-wide via `QApplication::setPalette()` and emits
`themeChanged(Theme)`; every widget that needs live reactivity (font choices, state-color badges,
timeline bar colors) connects to that signal directly rather than the app re-fetching a global
singleton on demand. `AppearancePanel` (Settings ▸ Appearance) applies a theme immediately on
selection — browsing the list *is* live preview, there's no separate Apply step — and
`ThemeEditorDialog` is the full-field editor used for both "New Theme..." and "Edit...".

## Internationalization (i18n)

Standard Qt `tr()`/`.ts`/`.qm` machinery, with three moving parts:

1. **Source strings.** Every user-facing string in the codebase must be a string *literal* passed
   directly to `tr("...")` (inside a `QObject`-derived class) or
   `QCoreApplication::translate("Context", "...")` (free functions/non-`QObject` classes, e.g.
   `PdfExporter`/`EpubExporter`). `lupdate` (Qt's string-extraction tool) only finds *literal*
   arguments — `tr(someVariable)` is invisible to it and will silently never get a translation,
   even though the code compiles and calls `tr()` correctly at runtime. If you need a
   translatable string inside a static table looked up and translated later at the point of use
   (see `ThemeEditorDialog.cpp`'s `paletteRoleEntries()` for a real example), wrap the literal in
   `QT_TRANSLATE_NOOP("Context", "...")` at the table's declaration — this only marks the string
   for extraction (it's a no-op at runtime, evaluating to just its own argument) — then call plain
   `tr(entry.label)` at the point where it's actually shown.
2. **Catalogs.** `translations/storymaker_es.ts` (Spanish) and `translations/storymaker_ar.ts`
   (Arabic) are the human-editable source-of-truth XML files, checked into the repo. English needs
   no catalog at all — it's simply the literal text every `tr()` call already contains, used
   as-is when no translator is installed.
3. **Compiled catalogs.** CMake's `qt6_add_lrelease()` compiles the `.ts` files to `.qm` and copies
   them into a loose `translations/` folder *next to the executable* (not embedded as a Qt
   resource) — same reasoning as themes: a translator (or a future language) can be added without
   a rebuild. `LanguageManager::availableLanguages()` scans that folder for
   `storymaker_<code>.qm` files at runtime.

**The `.ts` files do not update themselves.** Adding or changing a `tr()` call requires explicitly
building the `update_translations` (a.k.a. `StoryMakerQt_lupdate`) CMake target — this runs
`lupdate`, which finds new/changed/removed source strings and updates the `.ts` files' `<message>`
entries accordingly (marking new ones `type="unfinished"` with an empty `<translation>`), but does
**not** write the actual translated text — that's a manual step (directly editing the XML, or
using Qt Linguist). **Never ship a change that adds a new `tr()` call without also running
`update_translations` and filling in both Spanish and Arabic text for every new
`<translation type="unfinished"></translation>` entry it produces** — an empty/unfinished entry
falls back to the English source text at runtime with no error or warning, which is exactly how a
translation gap goes unnoticed (this happened for real with `LegacyProjectImporter`'s messages the
first time it was added — see [Book format versions and legacy import](#book-format-versions-and-legacy-import) below — and, independently, with
`ThemeEditorDialog`'s 14 palette-role labels having always used the non-extractable `tr(variable)`
pattern described above).

**Switching languages at runtime.** `LanguageManager::setLanguage()` installs the new `QTranslator`
(app catalog + Qt's own `qtbase_<code>.qm`, if present, so built-in strings like standard dialog
buttons translate too) and mirrors layout direction for RTL locales
(`QGuiApplication::setLayoutDirection()`) immediately. However, **nothing in this app retranslates
already-built widgets live** — no `changeEvent(QEvent::LanguageChange)` handlers, no
`retranslateUi()` calls anywhere. Settings ▸ Language therefore always follows a language change
with a "Restart StoryMaker?" prompt; accepting triggers `MainWindow::restartApplication()`, which
saves/discards per the usual close prompt, then relaunches the process with the currently-open
book's path as a CLI argument (so it reopens exactly where it was) — this full-relaunch approach
is a deliberate, documented choice, not an oversight or a TODO.

## Export pipeline: PDF and EPUB

Both exporters are **from-scratch designs**, not ports — the old C# app's PDF pipeline (QuestPDF)
has no C++ equivalent, and its EPUB pipeline had real, shipped bugs. Both:

- Read settings from `BookSettings` (`PdfSettings`/`EpubSettings`) and content live from `Book`
  (never a second copy of title/author/description — see [BookSettings](#device-local-vs-per-book-settings-appsettings-and-booksettings)).
  above).
- Report progress via a callback invoked after each meaningful unit of work (a page, a manuscript
  item, ...); the callback returning `false` cancels generation cleanly (partial output file
  removed) rather than needing a separate cancel flag threaded through everything.
- Never throw past their own boundary — every code path is wrapped in try/catch, converting any
  unexpected exception into an ordinary `errorMessage`-carrying failure result.
- Are triggered from their respective export page (`PdfExportPage`/`ExportPage`) via a **Generate
  ... → always re-prompt with a native save dialog** flow — a remembered `outputPath` is only ever
  used as that dialog's starting suggestion, never to generate silently to a fixed location.

**`PdfExporter`** (`src/services/pdfexporter/`) builds a real PDF with `QPdfWriter` +
`QTextDocument` — no external PDF library. The interesting part is a **two-pass table-of-contents
page-number resolution**: it first builds one big `QTextDocument` containing every manuscript item
back-to-back (each after the first forced onto a fresh page via
`QTextBlockFormat::PageBreak_AlwaysBefore`), lets `QTextDocument`'s own layout paginate it against
the configured page size, then — if a TOC is requested — builds a placeholder TOC to learn its own
page count, computes every entry's *real* page number from where its heading anchor physically
landed, rebuilds the TOC with real numbers, and repeats once more if that changed the TOC's own
page count (rare, only near a page-count boundary). One documented gotcha worth knowing before
touching this file: `QPdfWriter`/`QPrinter`'s built-in non-zero page-margin mode remaps the
painter's own origin to the margin-inset rect, which would silently double-apply margins already
being handled by hand in this code's own `contentRect` math and clip content off the bottom of
every page — margins are set to zero at the `QPdfWriter` level and applied entirely by this code
instead. Compared to the old app's version, this rewrite actually draws the configured cover image
(the old one always fell back to text regardless of the setting), prints `Book::about()` on the
cover (collected by the old UI but never actually rendered), replaces a dead, never-populated
"page numeration" dropdown with a real, working `PdfPageNumberStyle` enum, and drops multi-column
layout entirely (no native `QTextDocument` support for it, and not worth hand-rolling a second
layout engine for a feature novels essentially never use).

**`EpubExporter`** (`src/services/epubexporter/`) streams a real EPUB 3 zip directly via QuaZip —
mimetype (must be the archive's first entry, stored uncompressed — the one hard spec requirement
this whole approach exists to satisfy), `META-INF/container.xml`, per-item XHTML files, an
optional EPUB3 nav document, a stylesheet, and `content.opf`. Markdown → XHTML conversion
deliberately parses each **blank-line-separated block separately** through its own scratch
`QTextDocument` rather than the whole field in one pass — because CommonMark permits raw inline
HTML, a stray `<` or unescaped angle bracket typed as plain prose can make Qt's HTML parser treat
it as an unclosed tag and silently drop every block *after* it in a single whole-document parse;
splitting first contains that damage to one block. It fixes three real old-app bugs (a misspelled
`propperties="nav"` attribute that meant no EPUB reader ever recognized the navigation document, a
spurious path prefix in the nav's own internal links, and a missing `dc:creator` in the package
metadata), and genuinely honors `appendIndex`/`coverPath`/`Interstitial::pageBreakBefore()`/
`pageBreakAfter()`/`includeInTableOfContents()` — all modeled in the old app (or, for the page
breaks, only in this rewrite's own `Interstitial`) but never actually consumed by anything.

## Book format versions and legacy import

### Versions and the migration chain

What is inside a `.bkf` has a version number of its own, separate from the app version: a whole
number in `book.json` under `formatVersion` (`src/models/BookFormatVersion.h`). It only goes up
when the layout changes. `0` is the old C#/WPF/WebView2 app's layout (a `metadata` file and chunk
files, no `book.json`); `1` is this app's first JSON layout. Books saved before the number existed
have no `formatVersion` and are read as `1`. Every save writes `BookFormatVersion::kCurrent`
(`Book::toJson()` and `BookFileService::saveBook()`).

`BookFormatMigrator` (`src/services/bookformat/`) brings an extracted book up to the current
version by running one `BookFormatMigration` per version step, in order: a book in format 2 opened
by an app that writes format 5 goes 2→3, 3→4, 4→5. Each step only knows its own version and the
next, so adding a format means adding one step and never touching the old ones:

1. Bump `BookFormatVersion::kCurrent`.
2. Write a `BookFormatMigration` subclass whose `fromVersion()` is the previous version, under
   `src/services/bookformat/migrations/`.
3. Register it in `BookFormatMigrator::standard()`.
4. Add a test that converts a real file of the previous version.

Rules for steps:

- **Raw files only.** A step reads and writes the files in the content directory itself (JSON,
  folders), never through `Book`/`Chapter`/the other model classes: those change as the app does,
  and a step written against them would quietly start producing some later layout instead of the
  one it claims to. A released step is a frozen description of one version change and is never
  edited.
- **No version stamping.** The migrator writes `formatVersion` after each step succeeds.
- **Fail, don't guess.** Return false with a message the writer can read; record anything carried
  over inexactly in `warnings` (shown after opening).

The migrator copies the content directory to `<content>.migrating`, runs every step there, and only
then swaps it in (`<content>.previous` is removed after). A failing step, or the app dying halfway,
leaves the working copy exactly as it was.

### Where it runs, and what the writer sees

`MainWindow::enterBookWorkspace()` — the one path every open goes through (the file list, a file
passed on the command line, crash recovery) — checks the extracted book's version before
`BookSession::load()`:

- **Older format:** `BookFormatPrompts::confirmConversionOnOpen()` explains that the book will be
  converted, that the file itself only changes when saved, who will no longer be able to open it
  afterwards, and where the backup `openBook()` just took is. Declining closes the session; nothing
  changed. Accepting converts the working copy, marks the session dirty and shows any conversion
  notes.
- **Newer format than this build knows:** `BookFormatPrompts::showTooNew()` refuses to open it (a
  newer layout could be lost by saving it with an older reader) and offers the website.
- **Unknown:** left to `BookSession::load()`, which fails as before.

Saving is where the file actually changes format, so `BookWorkspace::save()` reads the version of
the `.bkf` on disk (`BookFormat::detectArchiveVersion()`, read once and then tracked). While it is
older than `kCurrent`, a manual save first asks (`confirmConversionOnSave()`) and an **autosave does
nothing** — a file should never change format behind the writer's back. `MainWindow`'s
save-before-closing prompt asks the same question. Reading the file rather than remembering what
was converted also covers a session recovered after a crash, whose content was converted but never
saved.

### Format 0 → 1: the old StoryMaker for Windows

`LegacyToJsonMigration` converts a `.bkf` saved by the old C#/WPF/WebView2 app. Opening such a book
converts it like any older format; `LegacyProjectImporter` (the "Import a book from the old
StoryMaker" button on `MainPage`) runs the same step on a temporary copy and zips the result to a
new file, for writers who want to keep the original usable by the old app.

The two formats share nothing but the outer "it's a zip" convention — there is no schema for the
old format beyond its own source, so the conversion logic was reverse-engineered directly from
`ProyectManager.cs`/`ChunkProcessor.cs`/`DataParser.cs` and the field layouts each
`client/<feature>/*.js` file actually sends over the wire (the *only* place the true per-group field
order is defined — the C# side only ever treats a header's fields as an opaque `object[]`).

Old format, briefly: a line-oriented `metadata` file (`GroupID`/`MetadataID` name, `//`, then
either a scalar value or a list of `id⟐field0⟐field1⟐...` headers joined by `⟑`), plus one raw
UTF-8 "chunk" file per data group (chapters/characters/locations/notesboard/chronology/plotboard/
workbench) holding each item's larger text fields back-to-back, with a trailing
`|id:offset-id:offset-...` pointer table. The step re-implements *read-only* parsing of both, reads
everything into memory, clears the old files away (several old names — `chapters`, `workbench` — are
plain files where format 1 needs folders), renames `imgs/` to `images/`, and writes format 1 field
by field, as that format was when this app first shipped.

Field mapping (metadata header fields, in order) — see the class's `.cpp` for the authoritative,
fully-commented version:

| Old GroupID | Header fields | Chunk-file fields |
|---|---|---|
| CHAPTERS | name, state, duration (TimeValue JSON), position (TimeValue JSON) | Summary, Notes, Content (HTML) |
| CHARACTERS | name, tags[] | ImagePath, Description, Personality, Objectives, Data (JSON `DataEntry[]`) |
| LOCATIONS | name, tags[] | ImagePath, Description, Data (JSON `DataEntry[]`) |
| NOTES | content (the note's own text) | Color, Left(px), Top(px), Connections (JSON) |
| CHRONOLOGY | name | Duration (TimeValue JSON), Position (TimeValue JSON) |
| PLOTS | title (index 0 is always the "main plot," by old-app convention) | Summary (HTML) |
| WORKBENCH | parentId, filename, type ("file"/"folder") | Summary (HTML, files only) |

Notable conversions:

- **Rich text**: every old `contenteditable` HTML field converts to Markdown via the same
  `QTextDocument::setHtml()` + `toMarkdown()` round-trip already chosen for this app's own editor
  (see `decisions.md`) — reused rather than inventing a second HTML→Markdown path.
- **Chapters**: always get `includedInChronology = true`, since the old app's chronology
  page always plotted every chapter unconditionally — there was no per-chapter opt-out to
  preserve, so this reproduces that behavior faithfully under the new explicit flag.
- **Plots**: the first PLOTS header (if any) becomes `Book::mainPlotSummary()`; the rest become
  real `Subplot`s — mirroring the "position 0 is the main plot" convention documented on `Book.h`
  itself (see [Data model](#data-model)).
- **Images**: the old app's free-form `imgs/` folder tree (created lazily — may not exist at all)
  copies 1:1 by relative path into the new shared `images/` pool, so existing `ImagePath` values on
  Character/Location need no rewriting.
- **Note positions**: best-effort only. The old board recorded raw, unbounded pixel coordinates
  with no fixed reference size ever established (the old app's window was always maximized) — the
  step divides by a fixed, documented assumed reference size (1600×900) to produce a fraction,
  which lands notes in roughly the right relative spot, not an exact one; this is surfaced to the
  user as a warning after a successful import, not hidden.
- **Cover image**: `PdfSettings.CoverPath` in the old format is a raw filesystem path chosen via a
  native dialog, never actually copied into the old archive — if that path still exists on the
  machine doing the conversion, it's copied in and set as the new book's cover; otherwise it's
  skipped with a warning, not treated as a failure.
- **Explicitly not imported** (old app never had, or never actually persisted, the underlying
  data — reported to the user as informational warnings rather than silently vanishing): word
  count history/goals (`WordCounter`/`WordCountEvent.GetValuesForFile()` both
  `throw new NotImplementedException()` in the old app — genuinely never written to disk, not
  just unmapped here), character/location field templates (no such concept existed), interstitials
  (no such concept existed), and `Subplot.linkedCharacterIds`/`Status` (no such fields existed on
  the old `Subplot`; imported subplots start with `status = Planned` and no linked characters).

*(A note for future maintainers: when this importer was first added, its user-facing error/warning
strings were correctly wrapped in `tr()`, but the `.ts` catalogs simply hadn't been regenerated and
translated yet — see [Internationalization](#internationalization-i18n) above for why that step is
easy to forget and how to avoid repeating it.)*

## Logging

`Logger` (`src/services/logger/`) installs one `qInstallMessageHandler` (call once, first thing in
`main()`) that formats every `qDebug`/`qInfo`/`qWarning`/`qCritical`/`qFatal` call — from any file,
any `Q_DECLARE_LOGGING_CATEGORY` — into one line
(`[ISO-timestamp] LEVEL [category] message (file:line)`), appended to
`Logs/log_yyyyMMdd.txt` under `QStandardPaths::AppDataLocation` (per-user and writable — the
executable's own directory is read-only once the app is installed; **About ▸ Open Data Folder**
takes the writer there). Debug builds also echo to `stderr`. Each
service folder declares its own logging category (`storymaker.bookfileservice`,
`storymaker.filetracker`, `storymaker.languagemanager`, `storymaker.appsettings`,
`storymaker.booksettings`, `storymaker.thememanager`, plus generic `storymaker.app`/
`storymaker.fileservice`), so a single area can be isolated at runtime with
`QT_LOGGING_RULES="storymaker.bookfileservice.debug=true"` and no recompile. `Logger::logFatal()`
is a direct bypass for contexts with no `QMessageLogContext` available — `std::set_terminate`'s
handler and the try/catch around `app.exec()` in `main.cpp` both use it.

## Build system, project layout, and translation workflow

```
StoryMakerQt/
├── CMakeLists.txt          -- single qt_add_executable() target, source list, Qt6/QuaZip deps
├── src/
│   ├── main.cpp, MainWindow.h/.cpp
│   ├── models/                -- see Data model
│   ├── services/              -- see Persistence services / Theming / i18n / Export / Logging
│   ├── pages/                 -- see Feature pages
│   └── widgets/                -- small reusable widgets shared across pages (RichTextShortcuts, ImagePickerDialog)
├── assets/                    -- fonts + icons, embedded via assets.qrc (assets.qrc: Qt resource system)
├── themes/ (generated)     -- bundled Theme JSON, copied loose next to the executable at build time
├── translations/             -- storymaker_es.ts / storymaker_ar.ts (source of truth), .qm compiled+copied at build time
├── packaging/                -- Linux .desktop entry, .bkf MIME type and icon sizes; Windows .ico/.rc
├── tests/                      -- Qt Test suite (ctest)
└── docs/                       -- this file, decisions.md
```

**Optional dependency:** Hunspell (`libhunspell-dev` on Debian/Ubuntu), found via pkg-config. With
it, spell checking is compiled in; without it, CMake prints a note and the app builds the same
minus spelling.

**Tests:** `ctest --test-dir <build-dir> --output-on-failure` runs `tests/tst_storymaker.cpp`
offscreen — word counting, the word-count history math, manuscript import, a DOCX export →
import round trip, atomic save, save failure, backups, crash-session detection/recovery/discard,
the toolbar's formatting surviving a Markdown round trip, find/replace, and (when Hunspell and an
English dictionary are present) spell checking not disturbing the document.

**Install / packaging:** `cmake --install <build-dir> --prefix <prefix>` produces a standard Linux
layout (`bin/StoryMakerQt`, `share/storymaker/{themes,translations}`, a `.desktop` entry, the
`.bkf` MIME type, hicolor icons). `AppPaths` (`src/services/apppaths/`) is the runtime half: it is
the only place that knows where shipped data and writable per-user data live. On Wayland the
taskbar/dock icon comes from the installed `storymaker.desktop` (matched by
`QGuiApplication::setDesktopFileName()`), not from the window, so an uninstalled build shows a
generic icon there. The version number lives in `project(... VERSION ...)` and reaches the code as
`STORYMAKER_VERSION`.

The project builds with plain CMake + Qt6 (`Widgets`, `Svg` — `Svg` specifically so `QIcon` can
load the `.svg` files in `assets/assets.qrc`) + QuaZip-Qt6 (zip read/write for `.bkf` and EPUB).
Unlike the old app, **this one is not Windows-only** — it has no WPF/WebView2 dependency, and
builds and runs cleanly on Linux with the equivalent Qt6/QuaZip dev packages installed
(`cmake --build <build-dir>`).

**Translation workflow, concretely:**

```sh
cmake --build <build-dir> --target update_translations   # runs lupdate, updates the .ts files
# ... hand-edit translations/storymaker_es.ts / storymaker_ar.ts, filling in any
#     <translation type="unfinished"></translation> entries lupdate just added ...
cmake --build <build-dir>                                                # normal build; also runs lrelease, compiling .ts -> .qm
```

`update_translations` (alias `StoryMakerQt_lupdate`) is **not** part of the default build — it
must be invoked explicitly, since it modifies source `.ts` files and running it on every build
would be surprising. `lrelease` (compiling `.ts` → `.qm`, and copying the result into the build
output's `translations/` folder), by contrast, **is** wired into the normal build as a dependency
of the main executable target, so a plain build always ships whatever translations the `.ts` files
currently contain — it just never adds *new* strings to translate on its own.

## Known gaps and deliberately-out-of-scope features

- **No OS dark-mode auto-detection** — theme choice is fully manual (see [Theming](#theming)).
- **No live retranslation** — a language change requires a full app relaunch (see
  [Internationalization](#internationalization-i18n)); this is intentional, not a missing feature.
- **Tests cover services, models and the shared editor widgets, not the pages** — see `tests/`.
  Page-level behavior is still verified by hand (build + run + exercise the changed page).
- **Paragraph alignment is not persisted.** `Ctrl+L/E/R/J` align a paragraph on screen, but
  Markdown has no way to store alignment, so it is gone after a save and reload.
- **No images inside chapter text** — a chapter's content is text only; `Chapter::imagePath()`
  exists in the model but no page reads or writes it.
- **No macOS `.icns` and no Windows/macOS deployment step** — the Windows `.ico`/`.rc` and the
  Linux install rules exist; bundling Qt's own libraries (`windeployqt`/`macdeployqt`, or an
  AppImage) and shipping Hunspell dictionaries on those platforms is still to do.
- **No project license file.** `THIRD_PARTY_NOTICES.md` covers what the app is built on; the
  license of StoryMaker itself is the author's decision and has not been made.
- **No PDF multi-column layout** — dropped from the old app's feature set; see
  [Export pipeline](#export-pipeline-pdf-and-epub) for why.
- **No font-file embedding in EPUB** — only a CSS `font-family` hint; the old app's approach relied
  on a Windows-registry font lookup with no cross-platform equivalent.
- **Word counting does not segment scripts written without spaces** (Chinese, Japanese, Thai) —
  see `TextStats::countWords()`.
- A known, longstanding risk carried over conceptually from the old app (see the top-level
  `CLAUDE.md`): rapid edits followed by very quickly navigating away could, in principle, outrun a
  pending write. The Markdown/JSON-per-collection persistence model here is materially less
  fragile than the old app's hand-rolled byte-offset chunk format (a whole collection or item is
  written atomically as one JSON blob rather than requiring in-place pointer-table surgery), but no
  explicit debounce/coalescing guarantee has been built or tested for this specific race — worth
  keeping in mind before assuming it can't happen here too.
