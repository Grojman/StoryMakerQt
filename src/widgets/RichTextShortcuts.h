#pragma once

class QString;
class QTextEdit;

// Installs the standard rich-text formatting shortcuts onto an editable
// QTextEdit: bold/italic/underline via Qt's cross-platform QKeySequence
// StandardKeys (Ctrl+B/I/U on Windows/Linux, Cmd+B/I/U on macOS), plus the
// Ctrl+L/E/R/J paragraph-alignment set shared by most word processors
// (Qt has no StandardKey for these). Shared between the main content editor
// and the review draft editor -- see BookContentPage/ReviewPanel -- now that
// a Chapter/Interstitial's content round-trips as rich text via
// QTextEdit::toMarkdown()/setMarkdown() instead of plain text (see
// docs/decisions.md).
//
// Shortcuts are scoped to `editor` (Qt::WidgetWithChildrenShortcut) so they
// only fire while it has focus -- otherwise Ctrl+B typed into, say, the
// chapter title field would reach into an unfocused editor elsewhere.
void installRichTextShortcuts(QTextEdit *editor);

// Works around a QTextDocument markdown round-trip bug: QTextMarkdownWriter
// escapes only the first '<' in a run of consecutive '<' characters (plain
// prose like "<<quoted>>" is written out as "\<<quoted>>"), and the
// CommonMark reader behind setMarkdown() then treats that second, unescaped
// '<' as the start of an inline raw-HTML tag. Because text like "quoted>>"
// never closes such a tag, the reader silently discards everything after it
// -- a chapter can lose everything past a stray "<<" the next time it's
// parsed back into a QTextEdit. Every field that round-trips through
// toMarkdown()/setMarkdown() (see installRichTextShortcuts above) should
// pass its markdown through this first -- on the way out, so what's written
// to disk is already safe, and on the way in, so markdown saved by an older,
// unpatched build still loads intact.
QString escapeMarkdownAngleBracketHazard(const QString &markdown);
