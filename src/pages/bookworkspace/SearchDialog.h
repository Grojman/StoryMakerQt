#pragma once

#include "../../models/GroupID.h"

#include <QDialog>
#include <QString>

#include <optional>

class QLabel;
class QLineEdit;
class QListWidget;

class BookSession;

// Search across the whole book (Ctrl+Shift+F): manuscript text, chapter
// summaries and notes, characters, locations, the notes board, chronology
// events, plots and workbench files. Each hit says where it is and shows
// the text around the match; choosing one closes the dialog and hands the
// caller where to go (see BookWorkspace, which does the actual navigation).
//
// This only ever reads the in-memory Book (plus the workbench folder, which
// has no in-memory model) -- nothing here mutates anything.
class SearchDialog : public QDialog
{
    Q_OBJECT

public:
    struct Hit
    {
        GroupID page = GroupID::Chapters;
        int id = -1;        // element id on that page; -1 where the page has no per-element selection
        QString searchText; // what was searched for, so the destination can highlight it
    };

    // nullopt if the dialog was dismissed without choosing a result.
    static std::optional<Hit> search(BookSession &session, QWidget *parent);

private:
    SearchDialog(BookSession &session, QWidget *parent);

    void runSearch();
    void addHit(GroupID page, int id, const QString &where, const QString &text, const QString &needle);
    void searchWorkbench(const QString &dirPath, const QString &needle);

    BookSession &m_session;
    QLineEdit *m_edit = nullptr;
    QListWidget *m_results = nullptr;
    QLabel *m_statusLabel = nullptr;
    std::optional<Hit> m_chosen;
};
