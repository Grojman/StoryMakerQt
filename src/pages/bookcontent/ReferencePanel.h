#pragma once

#include <QWidget>

class QLabel;
class QLineEdit;
class QListWidget;
class QStackedWidget;
class QTabWidget;
class QTextBrowser;
class QTextEdit;

class BookSession;

// The side panel next to the manuscript editor: everything a writer wants
// in view while writing a chapter, without leaving it.
//
// - "Chapter": the selected chapter's own Summary and Notes -- the only
//   place Chapter::summary()/notes() are edited.
// - "Characters" / "Locations": a read-only look at any character or
//   location sheet. Entries whose name appears in the chapter being edited
//   are listed first and marked, so "who is in this scene" is one glance.
//   Editing a sheet still happens on its own page.
//
// Follows the same discipline as every page: it holds ids, never pointers
// into Book's vectors, and re-reads the book whenever it is shown or told
// the chapter changed (refresh()).
class ReferencePanel : public QWidget
{
    Q_OBJECT

public:
    explicit ReferencePanel(BookSession &session, QWidget *parent = nullptr);

    // Which manuscript item the panel is about; -1 for none.
    void setItem(int itemId);

    // Re-reads the character/location lists and which of them the current
    // item mentions. Cheap enough to call when the panel is shown and when
    // a different item is selected -- not on every keystroke.
    void refresh();

protected:
    void showEvent(QShowEvent *event) override;

private:
    enum class Kind { Characters, Locations };

    struct ElementTab
    {
        QLineEdit *filterEdit = nullptr;
        QListWidget *list = nullptr;
        QTextBrowser *details = nullptr;
    };

    QWidget *makeElementTab(Kind kind, ElementTab &tab);
    void refreshElementTab(Kind kind, ElementTab &tab);
    void showDetails(Kind kind, ElementTab &tab);
    void applyFilter(ElementTab &tab);
    void loadChapterFields();

    BookSession &m_session;
    int m_itemId = -1;

    QTabWidget *m_tabs = nullptr;
    QStackedWidget *m_chapterStack = nullptr;
    QTextEdit *m_summaryEdit = nullptr;
    QTextEdit *m_notesEdit = nullptr;
    ElementTab m_characters;
    ElementTab m_locations;
};
