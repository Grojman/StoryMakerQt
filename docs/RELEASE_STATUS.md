# StoryMakerQt — release status

Written 2026-10-13, after the pre-publication audit and the round of fixes that followed it.
This is a point-in-time summary: what was done, how it was checked, and what is still missing
before a public release. `ARCHITECTURE.md` remains the durable description of how the code works.

## Before you run it

- **Spell checking is compiled out unless Hunspell's headers are installed.** On Debian/Ubuntu:
  `sudo apt install libhunspell-dev`, then `cmake -S . -B build && cmake --build build`.
  CMake prints `Spell checking: enabled` or `disabled` when it configures.
- **The dock/taskbar icon on Wayland only appears after an install**, because the compositor
  takes it from the installed `.desktop` file: `cmake --install build --prefix ~/.local`.
  The window icon, the welcome page and the About dialog use the new icon without this.

## Done

### Icon

- Source: `NewStoryMaker/StoryMaker/client/app-icon.svg` (the "SM" book), copied to
  `assets/icons/app-icon.svg`.
- Used as the window icon, on the welcome page (click it for About), and in the About dialog.
- Generated Linux icon sizes (`packaging/linux/icons/`) and a multi-size Windows `.ico`
  (`packaging/windows/`).

### Data safety

- **Crash recovery is wired up.** Startup offers Recover / Discard / Decide Later for a book left
  open by a crash. It recovers what had been saved or autosaved, plus Workbench text; edits made
  after the last autosave cannot be recovered.
- **Save failures are never silent.** A failed save always shows an error, and closing after a
  failed save asks before discarding the changes.
- **Atomic save.** The book file is replaced in a single step, so its path never holds a partial
  archive.
- **Backups.** Each open keeps a dated copy of the book (newest 15). Right-click a book on the
  welcome page and choose "Show Backups".
- **Writable paths.** Logs and custom themes go to the per-user data folder instead of next to
  the executable. Built-in themes can no longer be deleted.
- **Close Book.** A button in the top bar returns to the welcome page without quitting.

### Writing features

- **Editor**
  - Formatting toolbar: bold / italic / underline, headings, bulleted and numbered lists, quote,
    scene break.
  - Find and replace (Ctrl+F / Ctrl+H), with wrap-around and Replace All as one undo step.
  - Spell checking in every rich-text field, with suggestions, Add to Dictionary and Ignore
    (needs Hunspell, see above). Language is chosen under Settings ▸ Language.
  - Focus mode (F11).
  - Live word count under the text (this chapter and the whole book).
- **Real word counts.** Words are counted, not estimated, in the editor and in the Word Counter
  graph. Days recorded by older builds stay estimated.
- **Reference panel.** A side panel beside the chapter with its Summary and Notes (previously in
  the model but with no UI), plus read-only character and location sheets. Entries named in the
  chapter are listed first.
- **Search and filter.** Book-wide search (Ctrl+Shift+F), and a name/tag filter on the Characters
  and Locations lists.
- **Import.** "Import from File..." in the chapter list's + menu, for `.docx`, `.md` and `.txt`,
  split into chapters at headings.
- **Export.** "Export Word Manuscript..." on the EPUB page: a `.docx` in standard manuscript
  format.

### Distribution

- Install rules (`cmake --install`), a `.desktop` entry, the `.bkf` file type, and a Windows
  `.rc` for the executable icon.
- About dialog and `THIRD_PARTY_NOTICES.md` (Qt, QuaZip, zlib, Hunspell, the bundled fonts).
- The version number comes from `project(... VERSION ...)` in `CMakeLists.txt`.
- Translation and theme files are now refreshed on every build, not only when the executable
  relinks.
- All 123 new strings are translated into Spanish and Arabic.
- `ARCHITECTURE.md`, `USER_GUIDE.md` and `decisions.md` are updated to match.

### Tests

- New Qt Test suite in `tests/`: `ctest --test-dir build --output-on-failure`.
- 28 tests: word counting, word-count history math, manuscript import, DOCX export → import
  round trip, atomic save, save failure, backups, crash-session detection / recovery / discard,
  toolbar formatting surviving a Markdown round trip, find/replace, spell checking.

## How it was checked

- In the normal `build/` (no Hunspell): 27 tests pass and the spell test skips.
- In a separate build with Hunspell enabled: all 28 pass.
- The real window was driven offscreen and screenshots of the editor, reference panel, find bar,
  focus mode, search and About were inspected.
- **Not checked:** it was not run interactively on a real desktop, and nothing was built or
  tested on Windows or macOS.
- The Arabic translations have not been reviewed by a native speaker.

## Still to do

### Before a public release

- **macOS packaging.** `macdeployqt` and an `.icns`. Linux (AppImage) and Windows (installer and
  portable zip) are packaged by `.github/workflows/build.yml`, spelling dictionaries included.
- **Code signing.** The Windows installer is unsigned, so SmartScreen warns about it.
- **Interactive testing** on a real desktop, and on each platform that will be shipped.

### Known gaps in features

- **Paragraph alignment is lost on save and reload.** Ctrl+L/E/R/J align a paragraph on screen,
  but Markdown cannot store alignment. Found during this work, documented, not fixed.
- **No images inside chapter text.** Needs changes through the editor and both exporters.
- **No font embedding in EPUB.** Only a CSS `font-family` hint is written.
- **No explicit chapter-to-character or chapter-to-location links.** The reference panel detects
  name mentions instead.
- **`Chapter::imagePath()` has no UI.**
- **No update mechanism.**
- **Focus mode has no narrow text column**; the text runs the full width of the window.
- **Word counting does not segment scripts written without spaces** (Chinese, Japanese, Thai).
