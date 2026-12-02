#pragma once

#include <QWidget>

class QComboBox;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QTextEdit;

class BookSession;
class Subplot;
class ThemeManager;

// Plots tab: Book::mainPlotSummary()/mainPlotStatus() as a fixed header
// section (the manuscript's single central throughline, always visible,
// never deletable -- see Book.h's own doc comment on why it is not just
// subplots()[0] the way the C# reference modeled it), followed by
// Book::subplots() as a list+editor split (mirrors CharactersPage) rather
// than the C# reference's single scrolling column of <details> accordions --
// more comfortable once a book has more than two or three threads, and lets
// every subplot carry a status badge visible right in the list instead of
// only inside its own expanded accordion.
//
// Each subplot also carries a status (Subplot::Status -- Planned/
// InProgress/Resolved/Abandoned, same idiom as Chapter::State/
// chapterStateColor()) and a set of linked character ids (resolved against
// Book::characters(), by id rather than free text so a rename never desyncs
// it -- same chip-list idiom as Character::tags(), see
// refreshLinkedCharacters()) -- neither field existed in the C# reference;
// both directly answer questions a novelist juggling several threads
// actually asks: "did I forget to resolve this?" and "whose arc is this?"
class PlotsPage : public QWidget
{
    Q_OBJECT

public:
    explicit PlotsPage(BookSession &session, ThemeManager &themeManager, QWidget *parent = nullptr);

    // Selects the subplot with this id -- how a book-wide search result
    // lands here.
    void selectById(int id);

private slots:
    void onAddSubplotClicked();
    void onContextMenuRequested(const QPoint &pos);
    void onCurrentItemChanged(QListWidgetItem *current, QListWidgetItem *previous);
    void onTitleEdited(const QString &text);
    void onSummaryChanged();
    void onStatusChanged(int index);
    void onMainPlotSummaryChanged();
    void onMainPlotStatusChanged(int index);
    void onAddLinkedCharacter(int index);
    void onLinkedCharacterChipClicked(QListWidgetItem *item);
    void refreshThemeColors();

private:
    void refreshList();
    // Never cached past a single call -- Book::subplots() is a QVector, so
    // adding/removing entries can reallocate and invalidate any pointer
    // held across such a call. Every slot re-resolves through this instead
    // (same discipline as CharactersPage::findCharacterById()).
    Subplot *findSubplotById(int id);
    void updateListItemText(QListWidgetItem *listItem, const Subplot *subplot);
    // Points the editor pane at subplot (or clears/disables it for
    // nullptr). Blocks every editor-side widget's signals while loading so
    // this never itself counts as a user edit.
    void loadEditorFor(Subplot *subplot);
    // Rebuilds the chip list and the "add character" combo from
    // subplot->linkedCharacterIds() against the book's *current*
    // Book::characters() -- any id that no longer resolves to a character
    // (e.g. that character was since deleted) is silently dropped from the
    // model here, per Subplot::linkedCharacterIds()'s documented contract.
    void refreshLinkedCharacters(Subplot *subplot);
    QString characterName(int characterId) const;

    BookSession &m_session;
    ThemeManager &m_themeManager;

    // --- Main plot: singleton, always visible, no list entry of its own ---
    QComboBox *m_mainPlotStatusCombo = nullptr;
    QTextEdit *m_mainPlotEditor = nullptr;

    // --- Subplots: list + editor pane, same split as CharactersPage ---
    QListWidget *m_list = nullptr;
    QWidget *m_editorPane = nullptr;
    QLineEdit *m_titleEdit = nullptr;
    QComboBox *m_statusCombo = nullptr;
    QListWidget *m_linkedCharactersList = nullptr;
    QComboBox *m_addCharacterCombo = nullptr;
    QTextEdit *m_summaryEdit = nullptr;

    int m_editingId = -1;
};
