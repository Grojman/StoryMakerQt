#pragma once

#include "services/bookfileservice/BookFileService.h"

#include <QMainWindow>

class QCloseEvent;
class QStackedWidget;

class AppSettings;
class BookWorkspace;
class FileTracker;
class LanguageManager;
class MainPage;
class ThemeManager;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(FileTracker &fileTracker, AppSettings &appSettings, BookFileService &bookFileService,
                         ThemeManager &themeManager, LanguageManager &languageManager, QWidget *parent = nullptr);

    // Loads `session` via BookSession::load() and switches the window to
    // the resulting BookWorkspace, replacing any workspace already open.
    // Used both by MainPage::bookOpened and by main.cpp's CLI-argument
    // startup path. Returns false (leaving whatever was showing alone) if
    // the session's book.json couldn't be loaded.
    bool enterBookWorkspace(const BookFileService::Session &session);

    // Closes the current book (via close() -> closeEvent()'s usual
    // save/discard/cancel prompt if it has unsaved changes) and, if that
    // wasn't cancelled, relaunches the app as a brand new process --
    // reopening the same book, if one was open, exactly like double-clicking
    // its .bkf would -- then quits this process. Used after a language
    // change: nothing in this app retranslates already-built widgets live,
    // so a full relaunch is the only way to apply a new language everywhere
    // without the user having to close and reopen StoryMaker by hand.
    // Returns false, leaving everything open, if the user cancelled the
    // save prompt.
    bool restartApplication();

    // Looks for books left open by a run that never shut down properly (a
    // crash, a killed process, a power cut) and asks, one at a time, whether
    // to recover the unsaved work, throw it away, or decide later. Returns
    // true if one was recovered and is now open in the workspace. Call once
    // at startup, after show().
    bool offerCrashRecovery();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    // The save/discard/cancel prompt for the open book's unsaved changes.
    // True if it is now safe to let go of the book (nothing was pending, it
    // was saved, or the writer chose to discard); false if they cancelled,
    // or the save failed and they chose to stay.
    bool resolveUnsavedChanges();

    // Closes the open book (after resolveUnsavedChanges()) and returns to
    // the welcome page, leaving the app running.
    void closeCurrentBook();

    void updateWindowTitle();

    BookFileService &m_bookFileService;
    AppSettings &m_appSettings;
    ThemeManager &m_themeManager;
    LanguageManager &m_languageManager;

    QStackedWidget *m_stack = nullptr;
    MainPage *m_mainPage = nullptr;
    BookWorkspace *m_workspace = nullptr;
};
