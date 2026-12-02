#pragma once

#include <QWidget>

#include <memory>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QTextEdit;
class QToolButton;

class BookItem;
class BookSession;
class FindReplaceBar;
class ReferencePanel;
class ReviewPanel;
class ThemeManager;

// The book's first/default tab: Book::items() (Chapter + Interstitial, in
// reading order) as a reorderable list on the left, with add/delete/
// state-change, plus a text editor on the right that edits the selected
// item's content directly -- BookItem::reviewContent()/setReviewContent(),
// the field already generic across Chapter/Interstitial (see BookItem.h).
// The "+" button offers a small menu to add either kind (more may join it
// later, per BookItem's design intent -- see BookItem.h).
//
// The editor pane's header row holds the item's name as an editable field,
// a colored Chapter::State badge (see chapterStateColor(), Theme::Accents,
// Chapter-only), and a "Create Review" button -- the same action also
// reachable from the list's context menu, kept here too since it was easy
// to miss there. When the selected item is an Interstitial, an extra flags
// row appears between the header and the content editor exposing its
// kind/title/page-break/TOC/page-numbering fields (see Interstitial.h) --
// nothing Chapter has, so it's hidden entirely for a Chapter selection.
// Symmetrically, selecting a Chapter shows a chronology panel there instead,
// exposing Chapter::includedInChronology()/duration()/position() -- this is
// the only place those get edited; ChronologyPage (a different tab) only
// ever reads them, never writes them. A "Create Review" action still swaps
// in the separate diff-style ReviewPanel. Every mutation here goes through
// BookSession::markDirty() -- nothing is written to disk until the user
// explicitly saves (see TopNavBar/BookWorkspace).
class BookContentPage : public QWidget
{
    Q_OBJECT

public:
    explicit BookContentPage(BookSession &session, ThemeManager &themeManager, QWidget *parent = nullptr);

    // Selects the manuscript item with this id and, if `searchText` is not
    // empty, opens the find bar on its first occurrence -- how a book-wide
    // search result lands here.
    void revealItem(int itemId, const QString &searchText = QString());

    // Distraction-free writing: hides the chapter list, the item's header
    // fields and the reference panel, leaving the editor, its toolbar and
    // the word count. BookWorkspace owns the other half (hiding the
    // navigation bar, going full screen) and calls this to match.
    void setFocusMode(bool enabled);

signals:
    // The writer clicked the editor toolbar's Focus button.
    void focusModeToggleRequested();

    // Whether there is an item loaded in the editor -- the formatting
    // toolbar enables/disables itself off this.
    void editorAvailabilityChanged(bool available);

private slots:
    void onAddChapterClicked();
    void onAddInterstitialClicked();
    void onImportManuscriptClicked();
    void onContextMenuRequested(const QPoint &pos);
    void onListReordered();
    void onCurrentItemChanged(QListWidgetItem *current, QListWidgetItem *previous);
    void onEditorTextChanged();
    void onTitleEdited(const QString &text);
    void onInterstitialKindChanged(int index);
    void onInterstitialTitleEdited(const QString &text);
    void onReviewConfirmed(const QString &draftContent);
    void onReviewDiscarded();

private:
    void refreshList();
    void startReview(int itemId);
    BookItem *findItemById(int id);
    // Adds a freshly-constructed item, selects it for editing, and refreshes.
    void addItem(std::unique_ptr<BookItem> item);
    // Points the editor pane at item (or clears/disables it for nullptr),
    // including showing/hiding the Interstitial-only flags row. Blocks
    // every editor-side widget's signals while loading so this never
    // itself counts as a user edit.
    void loadEditorFor(BookItem *item);
    // Refreshes just the visible text/icon/tooltip of one list row from its
    // BookItem, without rebuilding the whole list (used while typing a
    // rename so the list updates live without disturbing selection/focus).
    void updateListItemText(QListWidgetItem *listItem, BookItem *item);
    // Applies the current theme's accent colors to the editor pane's state
    // badge and the list's per-row state icons.
    void refreshStateColors();
    // Writes the chronology panel's current field values into the Chapter
    // being edited -- shared by the duration/position spin box and unit
    // combo signal connections (see the constructor), each of which needs
    // the same "read every field, write the whole pair back" behavior.
    void applyChronologyFields();
    void updateWordCountLabel();

    BookSession &m_session;
    ThemeManager &m_themeManager;

    QStackedWidget *m_stack = nullptr;
    QListWidget *m_list = nullptr;
    QLineEdit *m_editorTitleEdit = nullptr;
    QLabel *m_editorStateBadge = nullptr;
    QPushButton *m_reviewButton = nullptr;

    // Interstitial-only flags row, shown only while editing one (see
    // loadEditorFor()); nullptr Chapter has none of these fields.
    QWidget *m_interstitialFlagsPanel = nullptr;
    QComboBox *m_interstitialKindCombo = nullptr;
    QLineEdit *m_interstitialTitleEdit = nullptr;
    QCheckBox *m_pageBreakBeforeCheck = nullptr;
    QCheckBox *m_pageBreakAfterCheck = nullptr;
    QCheckBox *m_includeInTocCheck = nullptr;
    QCheckBox *m_includeInPageNumberingCheck = nullptr;

    // Chapter-only chronology panel, shown only while editing a Chapter --
    // see the class doc comment above and Chapter::includedInChronology().
    QWidget *m_chronologyPanel = nullptr;
    QCheckBox *m_chronologyIncludedCheck = nullptr;
    QWidget *m_chronologyFieldsRow = nullptr;
    QSpinBox *m_chronologyDurationSpin = nullptr;
    QComboBox *m_chronologyDurationUnitCombo = nullptr;
    QSpinBox *m_chronologyPositionSpin = nullptr;
    QComboBox *m_chronologyPositionUnitCombo = nullptr;

    QTextEdit *m_editor = nullptr;
    FindReplaceBar *m_findBar = nullptr;
    QLabel *m_wordCountLabel = nullptr;

    // Hidden as a group in focus mode.
    QWidget *m_listPane = nullptr;
    QWidget *m_headerPane = nullptr;
    ReferencePanel *m_referencePanel = nullptr;
    QToolButton *m_referenceButton = nullptr;
    QToolButton *m_focusButton = nullptr;
    bool m_focusMode = false;
    ReviewPanel *m_reviewPanel = nullptr;

    // Id of the item currently loaded into m_editor, -1 if none. Lets
    // refreshList() re-select/reload the same item after a list rebuild
    // (add/delete/reorder/state-change), and lets onEditorTextChanged()
    // know which item to write keystrokes into.
    int m_editingItemId = -1;

    // -1 while no review is pending -- only one at a time, see startReview().
    int m_reviewingItemId = -1;
};
