#pragma once

#include "../../services/bookfileservice/BookFileService.h"

#include <QWidget>

class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QStackedWidget;
class QToolButton;

class AppSettings;
class FileTracker;
class ThemeManager;

// The app's start page: browse the tracked folder for .bkf books and
// subfolders, create/open/delete them, and show recently-opened books.
// Mirrors the C# app's client/mainpage (mainpage.html/js/css) -- greeting
// plus app branding header, folder navigation, a grid of file/folder tiles
// -- with one deliberate addition the C# app never had: a recent-files
// panel, backed by AppSettings::recentFiles().
//
// The tracked folder is persisted (AppSettings::trackedFolderPath())
// immediately on every change that moves it -- never batched, never only
// on close -- the same fix already applied throughout AppSettings for the
// C# app's GoDirectoryBack() bug (mutated settings.FilePath, never saved
// it). See navigateTo().
class MainPage : public QWidget
{
    Q_OBJECT

public:
    explicit MainPage(FileTracker &fileTracker, AppSettings &appSettings, BookFileService &bookFileService,
                       ThemeManager &themeManager, QWidget *parent = nullptr);

    // Re-reads the folder listing and the recent-files panel. For when the
    // page is shown again after a book was closed.
    void refresh();

signals:
    // Emitted once BookFileService::openBook() actually succeeds, carrying
    // the full Session (not just the path) -- MainWindow needs sessionId
    // and contentDir to actually load the book, not just where it came
    // from.
    void bookOpened(const BookFileService::Session &session);

private slots:
    void onChangeFolderClicked();
    void onGoBackClicked();
    void onCreateFolderClicked();
    void onCreateBookClicked();
    void onImportLegacyClicked();
    void onNewElementNameChanged(const QString &text);
    void onFileItemActivated(QListWidgetItem *item);
    void onFileItemContextMenuRequested(const QPoint &pos);
    void onRecentFileActivated(QListWidgetItem *item);
    void onThemeChanged();

private:
    // Central point for moving the tracked folder: updates FileTracker,
    // persists the new path via AppSettings immediately, and refreshes the
    // list. Every navigation path (change folder, go back, click into a
    // subfolder) funnels through this -- kept to one place specifically so
    // "persist on every change" can't be forgotten at one of the call sites.
    void navigateTo(const QString &path);

    void refreshFileList();
    void refreshRecentFiles();
    void updateNavigationState();
    void openBook(const QString &path);
    void applyThemeFonts();

    FileTracker &m_fileTracker;
    AppSettings &m_appSettings;
    BookFileService &m_bookFileService;
    ThemeManager &m_themeManager;

    QLabel *m_greetingTitle = nullptr;
    QLabel *m_greetingSubtitle = nullptr;
    QLabel *m_appTitleLabel = nullptr;
    QLabel *m_appTaglineLabel = nullptr;

    QToolButton *m_changeFolderButton = nullptr;
    QToolButton *m_goBackButton = nullptr;
    QLabel *m_currentPathLabel = nullptr;

    QLineEdit *m_newElementNameEdit = nullptr;
    QToolButton *m_createFolderButton = nullptr;
    QToolButton *m_createBookButton = nullptr;
    QToolButton *m_importLegacyButton = nullptr;

    QStackedWidget *m_filesStack = nullptr;
    QListWidget *m_filesList = nullptr;
    QLabel *m_emptyStateLabel = nullptr;

    QListWidget *m_recentFilesList = nullptr;
};
