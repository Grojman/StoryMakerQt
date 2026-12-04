#pragma once

#include "../../models/GroupID.h"

#include <QHash>
#include <QWidget>

#include <memory>

class QStackedWidget;
class QTimer;

class AppSettings;
class BookContentPage;
class BookSession;
class CharactersPage;
class LocationsPage;
class PlotsPage;
class LanguageManager;
class RadialNavDialog;
class ThemeManager;
class TopNavBar;

// The page shown once a book is open: TopNavBar along the top (the
// "classical" navigation option) plus a RadialNavDialog reachable by
// holding Ctrl and tapping Tab (the "rounded circle" option, replicating
// the C# app's client/main.js addSearchWheel/wheelKeyDown/wheelKeyUp) --
// both drive the same QStackedWidget of per-GroupID pages. Every GroupID
// now has a real page.
//
// Owns the BookSession for as long as this workspace is open. MainWindow is
// responsible for prompting to save before destroying a dirty one (see
// MainWindow::closeEvent).
//
// Also owns the autosave timer: a single-shot QTimer restarted on every
// BookSession::changed() (fired on every edit, not just the clean-to-dirty
// edge -- see that signal's own doc comment), so it always fires
// AppSettings::autosaveDelaySeconds() after the *last* edit rather than the
// first. On timeout, if AppSettings::autosaveEnabled() is still true (it is
// re-checked at fire time, not latched when the timer started, so toggling
// the setting off mid-countdown correctly cancels the pending save's
// effect), it calls BookSession::save() -- exactly the same save path the
// toolbar's Save button and MainWindow::closeEvent's prompt use, so an
// autosave is indistinguishable from a manual one once written.
class BookWorkspace : public QWidget
{
    Q_OBJECT

public:
    explicit BookWorkspace(std::unique_ptr<BookSession> session, AppSettings &appSettings,
                            ThemeManager &themeManager, LanguageManager &languageManager, QWidget *parent = nullptr);
    ~BookWorkspace() override;

    BookSession &session() { return *m_session; }

    // Saves the book, telling the writer if that fails. Every save started
    // from inside the workspace (the Save button, Ctrl+S, autosave) goes
    // through here, so a failed save is never silent. A failing autosave
    // only interrupts once: it would otherwise raise the same dialog every
    // few seconds while the writer is trying to deal with the problem.
    //
    // While the book file on disk is still in an older format than the one
    // a save writes (see BookFormatMigrator), a manual save first asks
    // (confirmFormatChangeBeforeSave()) and an autosave does nothing: the
    // file only changes format when the writer saves it themselves.
    bool save(bool isAutosave = false);

    // If the book file on disk is in an older format than a save would
    // write, tells the writer and asks whether to go ahead. True if there is
    // nothing to ask, or they agreed.
    bool confirmFormatChangeBeforeSave();

signals:
    // Relayed from SettingsPage::restartRequested() -- MainWindow is what
    // actually owns the restart (it knows the open book's path and runs the
    // save/discard/cancel prompt).
    void restartRequested();

    // The writer asked to close this book and return to the welcome page --
    // MainWindow owns that too (same save/discard/cancel prompt as quitting).
    void closeRequested();

protected:
    // Installed on qApp (not just this widget) so the Ctrl/Tab hold is
    // detected regardless of which child widget currently has focus --
    // the same reason the C# version's equivalent listeners are attached
    // to `document`, not any one element.
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    void navigateTo(GroupID id);
    void openSearch();
    void setFocusMode(bool enabled);

    std::unique_ptr<BookSession> m_session;
    AppSettings &m_appSettings;

    TopNavBar *m_navBar = nullptr;
    QStackedWidget *m_pagesStack = nullptr;
    RadialNavDialog *m_wheel = nullptr;
    QHash<GroupID, int> m_pageIndex;
    GroupID m_currentPage = GroupID::Chapters;

    QTimer *m_autosaveTimer = nullptr;
    bool m_autosaveFailureReported = false;

    // Format version of the book file on disk, read once and then kept up
    // to date by save(); see fileNeedsFormatChange().
    int m_fileFormatVersion = -2;
    bool fileNeedsFormatChange();

    BookContentPage *m_bookContentPage = nullptr;
    CharactersPage *m_charactersPage = nullptr;
    LocationsPage *m_locationsPage = nullptr;
    PlotsPage *m_plotsPage = nullptr;

    bool m_focusMode = false;
    bool m_wasFullScreenBeforeFocus = false;

    bool m_ctrlPressed = false;
    bool m_tabPressed = false;
};
