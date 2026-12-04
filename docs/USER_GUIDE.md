# StoryMaker — User Guide

This guide explains how to use StoryMaker to write, organize, and export your novel. It does not
assume any technical background — if you're looking for how the program works internally instead
of how to use it, see `ARCHITECTURE.md` in this same folder.

StoryMaker is available in English, Spanish, and Arabic (see [Language](#language)), and every
screenshot-free instruction below applies the same way regardless of which language you're using —
menu names are just shown translated.

## Table of contents

1. [Getting started](#getting-started) (including backups and crash recovery)
2. [The book workspace](#the-book-workspace)
3. [Book Content: chapters and interstitials](#book-content-chapters-and-interstitials)
4. [Characters](#characters)
5. [Locations](#locations)
6. [Notes board](#notes-board)
7. [Chronology](#chronology)
8. [Plots](#plots)
9. [Workbench](#workbench)
10. [Word Counter](#word-counter)
11. [Settings](#settings)
12. [Exporting your book](#exporting-your-book)
13. [Books from older versions of StoryMaker](#books-from-older-versions-of-storymaker)
14. [Keyboard shortcuts, cheat sheet](#keyboard-shortcuts-cheat-sheet)
15. [Troubleshooting & frequently asked questions](#troubleshooting--frequently-asked-questions)

---

## Getting started

### The welcome screen

When you launch StoryMaker, you land on the **welcome screen**. It has three main areas:

- A **folder browser** in the middle, showing the contents of whatever folder you're currently
  looking at.
- A **navigation bar** above it, with a "Change folder" button, an "up one level" button, and a
  path label showing where you are.
- A **Recent Files** panel on the right, listing books you've opened before, most recent first.

The very first time you open StoryMaker, no folder is selected yet, so the middle area shows a
message asking you to choose one. Click **Change folder** and pick (or create) a folder on your
computer where you want to keep your book files — this could be a folder inside your Documents,
a folder synced with a cloud drive, anywhere you like. StoryMaker remembers this folder and
reopens it automatically the next time you launch the app.

### Creating a new book

Once you have a folder open:

1. Type a name for your book into the text box next to the folder controls (you don't need to
   type the `.bkf` file extension — StoryMaker adds it automatically).
2. Click the **New book** button (the page-with-a-plus icon).

A new, empty book is created in the current folder and appears as a tile in the file browser. It
is *not* opened automatically — click it to open it.

> If the name you typed already matches an existing file or folder in the current location, the
> New book (and New folder) buttons stay disabled until you change it — this is StoryMaker's way
> of preventing you from accidentally overwriting something.

### Organizing books into folders

Click **New folder** the same way you'd create a book, using the same name box — StoryMaker
figures out which button you meant based on which one you click. Double-click (or single-click,
depending on your operating system's usual convention) a folder tile to go into it; use the **up
one level** button to go back out. You can nest folders as deeply as you like — this is just your
computer's regular file system, browsed from inside StoryMaker.

### Opening a book

Click any book tile in the folder browser, or click an entry in the **Recent Files** panel on the
right, to open it. If a book is already open somewhere else — in another window of StoryMaker, or
even on another computer if the file lives on a shared/synced drive — StoryMaker will tell you it's
locked rather than letting you open a second copy and risk overwriting each other's changes.

### Backups

Every time you open a book, StoryMaker first tucks away a copy of it exactly as it was — one dated
copy per version, the newest fifteen kept. Right-click a book tile and choose **Show Backups** to
open the folder that holds them. To go back to an older version, copy the backup you want out of
that folder (give it a name of your own) and open it like any other book.

### If StoryMaker closed unexpectedly

If the app crashed, or the computer lost power, while a book was open, the next launch tells you so
and asks what to do with the work from that session: **Recover** opens the book with that work
still marked as unsaved, so you can look it over and then save; **Discard** throws it away;
**Decide Later** asks again next time. What can be recovered is whatever had been saved or
autosaved up to that moment, plus anything written in the Workbench — so leave autosave on.

### About StoryMaker

Click the app icon at the top-right of the welcome screen for the version number, the list of
open-source components StoryMaker is built with, and an **Open Data Folder** button that takes you
to where logs, backups and your custom themes are kept.

### Deleting a book or folder

Right-click a tile in the file browser and choose **Delete**. You'll be asked to confirm — this
cannot be undone. A book that's currently open (anywhere) can't be deleted until it's closed.

## The book workspace

Once you open a book, you're taken to the **book workspace** — the screen where all the actual
writing and organizing happens. It's divided into eleven sections, or "tabs": Book Content,
Characters, Locations, Notes, Chronology, Plots, Workbench, Word Counter, Export EPUB, Export PDF,
and Settings.

### Switching between sections

There are two ways to move between tabs:

**The top bar.** A row of icon buttons runs across the top of the workspace, one per section.
Click one to jump straight there. The currently active section's button stays highlighted.

**The radial wheel.** Hold **Ctrl** and tap **Tab** to pop open a circular menu centered on your
screen, with every section arranged around a circle and the current one shown in the middle. You
can either:
- Click directly on the section you want, or
- Keep holding Ctrl (or Tab) and move your mouse over the section you want, then let go of
  whichever key you're still holding — StoryMaker jumps to whatever you were hovering over the
  moment you released.

Pressing **Escape** while the wheel is open closes it without navigating anywhere.

### Saving your work

You do not need to save constantly by hand — StoryMaker can save automatically for you (see
[Autosave](#autosave) under Settings, on by default). That said:

- A **Save** button sits at the top-right of the workspace. It's only clickable when there are
  unsaved changes.
- **Ctrl+S** does the same thing from anywhere in the workspace.
- If you close the book (or the whole app) while there are unsaved changes, you'll be asked
  whether to **save**, **discard**, or **cancel** and keep working.

If a save ever fails — the folder was removed, the drive is full or read-only — StoryMaker tells
you immediately and keeps your changes open; nothing is lost as long as you leave the app running
until a save succeeds. It will not let you close the book without warning you first.

**Close Book**, at the far right of the top bar, closes the book (asking about unsaved changes) and
takes you back to the welcome screen without quitting.

### Searching the whole book

**Search** in the top bar, or **Ctrl+Shift+F**, searches everything at once: chapter text, chapter
summaries and notes, characters, locations, the notes board, chronology events, plots and workbench
files. Each result shows where it is and the text around the match; press Enter or click one to
jump there.

There is no per-page "Save this chapter" or "Save this character" button anywhere — every edit you
make, on any page, becomes part of the same set of pending changes, saved together whenever a save
happens.

## Book Content: chapters and interstitials

This is the section you land on first when you open a book — your manuscript itself.

The left-hand list shows every chapter (and any "interstitial" — see below) in reading order.
Click the **+** button above the list to add either a new **Chapter** or a new **Interstitial**.

### Chapters

Selecting a chapter shows its editor on the right:

- A **title** field at the top.
- A **state** indicator — a small colored dot showing whether the chapter is Not Started, Started,
  Pending Revision, or Finished. Right-click a chapter in the list to change its state from the
  context menu.
- A **chronology** section: a checkbox for "include this chapter on the chronology timeline," and
  — once checked — a duration and a starting position, each with a number and a unit (seconds,
  minutes, hours, days, weeks, months, or years). This is what makes a chapter show up on the
  [Chronology](#chronology) page. Position can be negative — think of it as "how far from some
  reference point in your story's internal timeline," not necessarily a real calendar date.
- The main **content editor** — where you actually write — with a formatting bar above it and a
  running word count below it (this chapter, and the whole book).

### The writing tools

The bar above the editor has:

- **B / I / U** — bold, italic, underline (also **Ctrl+B**, **Ctrl+I**, **Ctrl+U**).
- A **paragraph style** dropdown — body text, or one of three heading levels.
- **Bulleted list**, **Numbered list** and **Quote**. Click the same button again to turn it off.
- **Scene break** — inserts a divider between scenes; it comes out properly in every export.
- **Find** — opens find-and-replace under the editor (**Ctrl+F** to find, **Ctrl+H** to find and
  replace). Search wraps around at the end of the chapter; **Replace All** can be undone in one
  step with Ctrl+Z.
- **Reference** — opens a side panel next to your text (see below).
- **Focus** — distraction-free writing: everything but the text, the formatting bar and the word
  count disappears and the window goes full screen. Press **F11** or click Focus again to come back.

**Spelling** is checked as you type, in every writing area of the app: misspelled words get a red
underline, and right-clicking one offers corrections, **Add to Dictionary** (remembered for all your
books) and **Ignore**. Choose the language, or turn it off, under Settings ▸ Language.

> Paragraph alignment (**Ctrl+L/E/R/J**) changes how a paragraph looks while you work, but it is not
> saved with the book.

### The reference panel

Click **Reference** to open a panel beside the editor with three tabs:

- **Chapter** — a **Summary** and a **Notes** box for the chapter you're on. Use them for what
  happens in the chapter and for reminders to yourself; they are not part of the manuscript and
  never appear in an export.
- **Characters** and **Locations** — look at any character or location sheet without leaving your
  chapter. The ones mentioned by name in the chapter you're writing are listed first, in bold. Type
  in the box above the list to filter by name or tag. (To change a sheet, go to its own page.)

### Bringing in a manuscript you already have

Click **+** above the chapter list and choose **Import from File...** to import a Word document
(.docx), a Markdown file or a plain-text file. StoryMaker splits it into chapters wherever the
file has a chapter heading — a "Heading 1" in Word, a `#` heading in Markdown, or a line such as
"Chapter 12" or "Capítulo 3" in any of them — and adds them after the chapter you have selected.
Bold, italic and underline are kept from Word documents; fonts, colors, tables, images, footnotes
and comments are not.

### Interstitials

An interstitial is any single page of manuscript content that isn't a regular chapter: a part
divider, a dedication, an epigraph, a prologue or foreword, an afterword or acknowledgments
section, or something else entirely of your own choosing ("Custom"). Selecting one shows:

- A **kind** dropdown (Part, Dedication, Epigraph, Prologue, Foreword, Afterword, Acknowledgments,
  Custom).
- A **title** field — except for a "Part" divider, whose title is generated for you automatically
  (Part 1, Part 2, ...) based on how many other Parts come before it in your manuscript, so you
  never have to renumber them by hand as you add or remove one.
- Four checkboxes that affect how it looks when exported: force a page break before/after it,
  whether it gets an entry in the generated table of contents, and whether it counts toward page
  numbering.
- The same rich-text content editor as a chapter.

### Reordering your manuscript

Click and drag any item in the left-hand list to move it up or down — this changes your book's
actual reading order (and, if you're moving Part dividers around, their auto-generated numbers
update to match).

### Reviewing a change

Sometimes you want to try a rewrite of a chapter without losing the version you already have,
until you're sure you like it. Click **Create Review** (either the button above the editor, or
from a chapter/interstitial's right-click menu) to open review mode: your current text sits
read-only on the left, and a fresh, empty draft area opens on the right for you to write your
revision. When you're done, click **Confirm** to replace the chapter's content with your draft, or
**Discard** to throw the draft away and keep what you had. Only one review can be open at a time.

## Characters

Add a character with the **+** button above the list on the left. Selecting one from the list
opens its editor:

- A **portrait** — click the image button to browse and pick a picture from your book's shared
  image collection (see [the image picker](#picking-an-image), below), or add a new one from your
  computer on the spot.
- A **name** field.
- **Tags** — short labels for organizing (e.g. "protagonist", "antagonist", "act 1"). Type one and
  press Enter to add it; click an existing tag to remove it. The **filter box** above the character
  list narrows the list to the characters whose name or tags contain what you type.
- **Description**, **Personality**, and **Objectives** — three separate rich-text sections, each
  with the same formatting shortcuts as the chapter editor.
- A **Details** section for anything else you want to track that doesn't have its own field —
  eye color, age, a nickname, whatever matters for your story. Click **Add Field** to add a blank
  key/value row (e.g. key "Eye color", value "Green"); click **Remove** on a row to delete it.

### Using field templates

If you find yourself typing the same set of custom fields for every character (say, "Race",
"Faction", and "Magic Type" for a fantasy cast), you can define that set once as a **template**
(see [Templates](#templates), under Settings) and then apply it from a character's editor using
the **Apply template...** dropdown — it adds one field per item in the template, pre-filled with
whatever default value the template specifies, in one click.

## Locations

Works exactly like Characters, minus the Personality/Objectives fields (a location only has one
rich-text field: Description) — same image picker, same tags, same custom Details fields, same
template system (locations have their own separate set of templates from characters).

## Notes board

An open corkboard for loose ideas, reminders, or anything you want to jot down and arrange
visually rather than in a list.

- Click **+** to add a new sticky note.
- **Double-click** a note to start typing in it; click anywhere else to stop editing and go back
  to being able to drag it.
- **Drag** a note by its body to move it around the board.
- **Drag a corner** of a note to resize it. A note also grows on its own to fit whatever you type
  into it, down to a small minimum size.
- **Right-click** a note for a context menu: change its color, or delete it.
- **Connect two notes**: hover a note to reveal four small square handles on its edges, then
  click-and-drag from one handle to a handle on a *different* note to draw a connecting line
  between them (useful for showing how two ideas relate). Right-click a connecting line to delete
  just that connection.

Notes keep their position relative to the size of your window, so the board's overall layout
still looks roughly right if you resize the app or open the book on a different-sized screen.

## Chronology

A visual timeline of your story's internal chronology, shown as two separate horizontal tracks:

- **Chapters** (top, read-only): every chapter you've checked "include on the chronology timeline"
  for, from the Book Content page, positioned and sized according to the duration/position you set
  there. You can't edit anything here directly — go back to a chapter's own editor to change it.
- **Events** (bottom, editable): your own custom chronology entries, independent of chapters —
  useful for backstory events, off-page events, or anything that shapes your timeline without
  being an actual chapter. Click **Add Event** to create one (you'll be asked for a name, a
  duration, and a position, in whichever time unit makes sense); right-click an existing event bar
  to edit or delete it.

Overlapping items automatically stack into separate rows so they don't visually collide.

## Plots

This page tracks your story's throughlines, split into two parts:

### Main Plot

At the top: your story's central throughline — one summary, plus a status (Planned, In Progress,
Resolved, Abandoned). There's only ever one main plot; it doesn't get added or deleted like a
list item, just edited in place.

### Subplots

Below the divider: a list-and-editor for every other plot thread in your story, worked the same
way as Characters/Locations — click **+** to add one, select one from the list to edit its title,
status, and summary.

Each subplot also has a **Characters involved** section: an "add character" dropdown lets you link
any of your book's characters to that subplot; linked characters appear as removable chips you can
click to unlink. If you ever delete a character who was linked to a subplot, they're automatically
and silently removed from that list the next time you open the subplot — nothing breaks, you just
won't see them anymore.

## Workbench

A free-form scratch space for anything that doesn't fit neatly into the other sections — outlines,
worldbuilding notes, research, brainstorming, whatever you like — organized into files and folders,
just like a mini file system of your own inside the book.

- Click **+** to create a new **File** or **Folder** inside whichever folder is currently selected
  (or at the top level, if nothing's selected). New items start in rename mode so you can name them
  right away.
- Click a file to open it in the editor on the right — a title field plus a rich-text content area,
  same formatting shortcuts as everywhere else.
- **Rename** a file from its title field (press Enter or click away to commit the new name), or a
  folder directly in the tree (double-click it, or use the right-click menu).
- **Right-click** anything in the tree for New File / New Folder / Rename / Delete.

Unlike every other section, your changes here save to disk immediately as you type (not just when
you hit Save) — though the file as a whole still isn't written back out to your `.bkf` book file
on disk until an actual save happens, exactly like everywhere else.

## Word Counter

A graph of your writing progress over time, plus any writing goals you've set for yourself.

- Switch what's being measured — **Characters**, **Words**, or **Pages** — and how it's grouped —
  by **Day**, **Week**, or **Month** — using the controls above the graph. Words are really counted.
  Pages are an estimate from your character count (a real page count depends on the layout you
  export with), as are words for days recorded by older versions of StoryMaker.
- The sidebar lists any writing **goals** you've set (e.g. "500 words per Day", "3 Pages per
  Week"). Click **Add Goal** to create one; a goal only appears as a dashed reference line on the
  graph when its own time period matches whatever grouping you currently have selected.
- Right-click a goal to edit or delete it.
- The **Measurement...** button lets you adjust how many characters count as one "word" and one
  "page," in case StoryMaker's defaults don't match your usual formatting.
- Today's running total is shown in the sidebar, updating as you write.

Your writing history is recorded automatically every time you edit a chapter or interstitial's
content — there's nothing you need to remember to do to keep this graph up to date.

## Settings

Open Settings from the top bar like any other section. It's organized into categories on the
left, with a search box above them — start typing the name of any setting (in any category) and
matching results appear in a dropdown; click one to jump straight to it.

### Appearance

Browse and apply visual **themes** — clicking one in the list applies it immediately, so you can
preview as you browse. Click **New Theme...** to design your own (colors, fonts) starting from
whichever theme is currently active, or **Edit...**/**Delete** to change or remove an existing
custom theme.

### Fonts

Two sliders/number fields: the size of the app's own interface text, and the size of text inside
every writing area (chapters, character descriptions, workbench files, and so on). Changes apply
immediately everywhere — no restart needed.

### Language

**Spell checking** has its own dropdown here: pick the language you write in (it does not have to
be the language StoryMaker itself is shown in), or **Off**. It applies immediately. The list shows
the spelling dictionaries installed on your computer.

Pick your preferred interface language from the other dropdown. Unlike Fonts and Appearance, a language change
does require a restart to take full effect everywhere — StoryMaker will ask if you'd like to
restart right away, and if you say yes, it reopens automatically to exactly where you were.

> StoryMaker currently ships with English, Spanish, and Arabic. Only the language(s) actually
> installed alongside the program will appear in this list.

### Autosave

Turn automatic saving on or off, and choose how many seconds of inactivity should pass after your
last edit before StoryMaker saves for you. With autosave on, any change you make anywhere in the
book — not just the manuscript — gets written to disk on its own; you never have to remember to
press Save, though you still can at any time.

### Templates

Manage your reusable custom-field sets for Characters and Locations (see
[Using field templates](#using-field-templates) above) — two separate lists, one per kind. Give
each template a name, then add as many key/default-value pairs as you like.

### Book Info

Edit your book's title, author, description, and cover image directly — the same information used
throughout the app and shown on your exported PDF/EPUB's title page.

## Exporting your book

StoryMaker can generate both an EPUB (for e-readers and most digital storefronts) and a PDF (for
printing or a fixed-layout digital copy) from your manuscript. Both live as their own top-level
sections in the workspace.

Both export pages work the same basic way: fill in the settings you want (they're remembered for
next time), then click **Generate...**. You'll always be asked where to save the file — StoryMaker
never generates silently to some remembered location without asking first — and a progress bar
appears while it works, which you can cancel at any time.

### Export EPUB

Settings include: a cover image, the manuscript's language/publisher/ISBN (all optional except
language), whether to include a table of contents, page margins (as a percentage of the page,
since an e-reader page size isn't fixed), line spacing, paragraph spacing, first-line indent, and
separate font/size/color/alignment/bold/italic styling for the title page, chapter headings, and
body text. Title, author, and description are pulled automatically from Book Info under Settings —
you don't set them again here.

### Export Word manuscript

The **Export Word Manuscript...** button on the EPUB page saves your book as a .docx in standard
manuscript format — the layout literary agents and editors expect: 12-point Times New Roman,
double-spaced, one-inch margins, a title page with your name and the word count, and every chapter
starting on a new page. There is nothing to configure.

### Export PDF

Tailored to a fixed page size, and to the requirements of print-on-demand shops: everything is set
on the page, and remembered with the book.

- **Title Page and Front Matter.** With **Print book layout** off, the PDF opens with a cover page
  (your cover image, or the title and author), the way it always has. Turn it on for a printed
  book: the PDF then starts with a half-title (page 1), a blank page, the title page and a
  copyright page with the notice, edition, ISBN, legal deposit and publisher you fill in. The cover
  goes in its own file instead (see **Print Cover** below). A dedication or epigraph is printed
  without a heading, centred low on the page, and each part opens on its own right-hand page.
- **Page Setup.** A4, A5, Letter and the other standard sizes, or **Custom size** in millimetres
  (e.g. 135 × 215 mm). Margins are in millimetres too. With **Mirror margins on facing pages**,
  "left" and "right" become **Inside** (the spine side, usually the wider one) and **Outside**.
  **Bleed** adds that much paper on every side of every page (printers usually ask for 3 mm) and
  marks the finished size in the PDF (TrimBox and BleedBox).
- **Page Numbers and Chapters.** Page numbers at the bottom centre, bottom outside corner or top
  outside corner; optionally none on a chapter's first page. **Running heads** put the book title
  on left-hand pages and the chapter title on right-hand pages (or author and title).
  **Start chapters on a right-hand page** inserts a blank page where needed. **Space above chapter
  titles** lowers each chapter's first page. **Add blank pages at the end** pads the page count to a
  multiple of 2, 4, 8, 16 or 32, which some printers require.
- **Typography.** **Hyphenate** breaks long words at line ends using a bundled hyphenation
  dictionary (English and Spanish; on Linux, any installed in /usr/share/hyphen too). **Avoid
  widows and orphans** never leaves a paragraph's single first or last line alone at the foot or top
  of a page, and never leaves a heading or scene break at the bottom. **Scene breaks** replaces
  lines like `* * *` or `#` with the mark you choose (or a blank line). **No indent after headings
  and scene breaks** follows the book-typesetting convention. **Chapter opening** gives the first
  paragraph of a chapter a drop cap (two to six lines tall) or a first line in small caps.
- **Title Page, Chapter Headings, Body Text.** Font, size, colour, alignment, bold and italic.
- **Printing.** **PDF/X-4** writes the print-industry PDF standard many printers ask for (fonts
  embedded, colour profile included). **Black-and-white interior** converts the pages to greyscale.
  **Printer's minimum page count** and **Minimum image resolution** are used by the check below.
- **Print Cover.** Builds the whole wraparound cover as a separate PDF — back cover, spine and
  front cover on one sheet, with bleed. Choose a front image (your book's cover image is used if you
  don't) and an optional back image, or plain background and text colours. The back cover can show
  your book's description, with a white box kept free for the barcode. The spine width comes from
  the page count and the **paper thickness per sheet** your printer gives (e.g. 0.1 mm), or you can
  type the width your printer quotes. Title and author are printed on the spine only once it is at
  least **Narrowest spine with text** wide (printers usually say 6 mm). Click **Generate Cover
  PDF...** to save it.

Three buttons sit at the bottom:

- **Check for Printing...** lists likely problems before you send anything to a printer: too few
  pages, a font that isn't installed, coloured text in a black-and-white book, low-resolution
  images, margins too narrow or the inside margin narrower than the outside, a spine too thin for
  text, a description too long for the back cover, missing bleed and more. Generating either PDF
  runs the same check first and asks before going ahead if it finds a problem.
- **Preview...** shows the pages as facing spreads, exactly as they will print (page 1 alone on the
  right, as in a book), with the trim edge and text area on request, plus the full cover sheet with
  its folds, safe area and barcode box.
- **Generate PDF...** saves the interior. After generating, StoryMaker will try to open the
  finished PDF in your default PDF viewer automatically.

Generate a PDF with your printer's exact page size, bleed and page count, then use the page count
it ends up with when you order — the spine width depends on it.

## Books from older versions of StoryMaker

Every book file records which **book format** it was saved in. When StoryMaker changes how it
stores books, it can still open books saved in any earlier format, including books from the old
StoryMaker for Windows.

**Opening a book in an older format.** StoryMaker tells you the book needs converting and asks
before doing it. If you agree, it opens a converted copy; the file itself is not changed until you
save. A copy of the file as it was is always kept in the book's backups folder (right-click the book
on the welcome screen → **Show Backups**). If some things could not be carried over exactly, a
message lists them.

**Saving it.** The first time you save, StoryMaker reminds you that the file will be rewritten in the
new format, and that older versions of StoryMaker won't be able to open it after that. Click **Save
in New Format** to go ahead, or **Cancel** to keep the file as it is for now. Until you have saved it
this way, autosave leaves this book alone. After that first save, saving works as usual.

**A book from a newer StoryMaker.** If a book was saved by a newer version than the one you're
running, StoryMaker won't open it, so nothing in it can be lost. Install the latest version from
the website (the message has a button that takes you there).

### Books from the old StoryMaker for Windows

You can simply open them like any other book, as described above. If you'd rather keep the
original file usable in the old app, import a converted copy instead:

1. From the **welcome screen**, make sure you have a folder open (this is where the imported book
   will be created).
2. Click **Import a book from the old StoryMaker** (next to the New Book button).
3. Choose the old `.bkf` file you want to import.
4. StoryMaker creates a converted copy in your current folder, named after the original file. The
   original is not touched.
5. You'll see a summary message when it's done.

Either way, anything that couldn't be brought over exactly is listed as a note rather than silently
missing — for example:

- **Note positions** may only be approximately right, since the old app didn't record them in a way
  that translates precisely to this app's layout — you can just drag them into place again if
  needed.
- A **cover image** may be skipped if the file it originally pointed to isn't available on this
  computer.

A few things from the old app simply don't have anything to import, because the old app never
actually saved them in the first place: your writing-history graph starts fresh, and custom field
templates aren't carried over (the old app didn't have that feature) — everything else (chapters,
characters, locations, notes, chronology events, plots/subplots, and your workbench files and
folders) comes across.

## Keyboard shortcuts, cheat sheet

| Shortcut | Where | What it does |
|---|---|---|
| Ctrl+S | Anywhere in a book | Save |
| Ctrl+Shift+F | Anywhere in a book | Search the whole book |
| F11 | Anywhere in a book | Focus mode on/off |
| Ctrl+F / Ctrl+H | Any chapter | Find / find and replace |
| Ctrl+Tab (hold Ctrl, tap Tab) | Anywhere in a book | Open the radial navigation wheel |
| Escape | While the radial wheel is open | Close it without navigating |
| Ctrl+B / Ctrl+I / Ctrl+U | Any rich-text editor | Bold / Italic / Underline |
| Ctrl+L / Ctrl+E / Ctrl+R / Ctrl+J | Any rich-text editor | Align paragraph left / center / right / justify |
| Enter | Adding a tag, adding a workbench folder/file name | Confirm the new entry |

## Troubleshooting & frequently asked questions

**A book won't open — it says it's "locked" or "already open."** Someone (possibly you, in another
window, or on another device if the file is on a shared drive) already has that exact book open.
Close it there first. If nothing has it open anymore because StoryMaker crashed, start StoryMaker
again: it notices, and offers to recover that session (see
[If StoryMaker closed unexpectedly](#if-storymaker-closed-unexpectedly)).

**I lost work / I want an older version of my book.** Right-click the book on the welcome screen
and choose **Show Backups** (see [Backups](#backups)).

**There are no red underlines for spelling.** Check Settings ▸ Language ▸ Spell checking. If the
list only says "Off", no spelling dictionary for your language is installed on this computer (on
Linux, install your distribution's Hunspell dictionary package for it).

**I changed the language and some text is still in English/the old language.** Any part of the app
you already had open before the restart prompt won't update its text until StoryMaker actually
restarts — accept the restart prompt when it appears (or restart manually) and it will resolve.

**My export didn't include the cover / a chapter / a section I expected.** Check that section's
own "include" settings — for interstitials, the table-of-contents and page-numbering checkboxes on
the Book Content page; for the cover, that you've actually set one on the export page or in Book
Info under Settings.

**Can I recover a book I deleted?** Not from inside StoryMaker — deleting a book removes the file
from disk the same as deleting any other file on your computer. Check your operating system's
trash/recycle bin, or a backup, if you have one.

**Where are my books actually stored?** Wherever you put them — StoryMaker doesn't move your files
anywhere unexpected. The "tracked folder" is just whichever folder you last told the welcome
screen to browse; each book is a single, ordinary `.bkf` file inside it that you can copy, move,
back up, or sync with cloud storage like any other file.
