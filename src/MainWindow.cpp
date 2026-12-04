#include "MainWindow.h"

#include "pages/mainpage/MainPage.h"
#include "pages/bookworkspace/BookWorkspace.h"
#include "services/appsettings/AppSettings.h"
#include "services/bookformat/BookFormatMigrator.h"
#include "services/booksession/BookSession.h"
#include "widgets/BookFormatPrompts.h"

#include <QApplication>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QStackedWidget>

MainWindow::MainWindow(FileTracker &fileTracker, AppSettings &appSettings, BookFileService &bookFileService,
                        ThemeManager &themeManager, LanguageManager &languageManager, QWidget *parent)
    : QMainWindow(parent)
    , m_bookFileService(bookFileService)
    , m_appSettings(appSettings)
    , m_themeManager(themeManager)
    , m_languageManager(languageManager)
{
    setWindowTitle(tr("StoryMaker"));
    resize(1024, 768);

    m_mainPage = new MainPage(fileTracker, appSettings, bookFileService, themeManager, this);
    connect(m_mainPage, &MainPage::bookOpened, this, [this](const BookFileService::Session &session) {
        bool reported = false;
        if (enterBookWorkspace(session, &reported))
            return;
        // Without this the session would stay locked for the rest of the run
        // ("already open") and its directory would be left behind to be
        // offered as crash recovery on the next launch.
        m_bookFileService.closeBook(session.sessionId);
        if (!reported) {
            QMessageBox::warning(this, tr("Cannot Open Book"),
                tr("\"%1\" could not be loaded. The file may be damaged, or not a StoryMaker book.")
                    .arg(QFileInfo(session.sourcePath).fileName()));
        }
    });

    m_stack = new QStackedWidget(this);
    m_stack->addWidget(m_mainPage);
    setCentralWidget(m_stack);
}

bool MainWindow::prepareBookFormat(const BookFileService::Session &session, bool *alreadyReported, bool *converted,
                                   QStringList *notes)
{
    const BookFormatMigrator &migrator = BookFormatMigrator::standard();
    const int version = BookFormat::detectVersion(session.contentDir);

    if (version == BookFormatVersion::kUnknown || version == migrator.currentVersion())
        return true;

    if (alreadyReported)
        *alreadyReported = true;

    if (version > migrator.currentVersion() || !migrator.canMigrateFrom(version)) {
        BookFormatPrompts::showTooNew(this, session.sourcePath, version);
        return false;
    }

    if (!BookFormatPrompts::confirmConversionOnOpen(this, session.sourcePath, version,
                                                    migrator.stepDescriptions(version),
                                                    m_bookFileService.backupDirFor(session.sourcePath)))
        return false;

    QApplication::setOverrideCursor(Qt::WaitCursor);
    const BookFormatMigrator::Result result = migrator.migrate(session.contentDir);
    QApplication::restoreOverrideCursor();

    if (!result.success) {
        BookFormatPrompts::showConversionFailed(this, session.sourcePath, result.errorMessage);
        return false;
    }

    if (alreadyReported)
        *alreadyReported = false;
    *converted = true;
    *notes = result.warnings;
    return true;
}

bool MainWindow::enterBookWorkspace(const BookFileService::Session &session, bool *alreadyReported)
{
    if (alreadyReported)
        *alreadyReported = false;

    bool converted = false;
    QStringList conversionNotes;
    if (!prepareBookFormat(session, alreadyReported, &converted, &conversionNotes))
        return false;

    auto bookSession = BookSession::load(m_bookFileService, session);
    if (!bookSession)
        return false;

    if (converted && bookSession->book().title().trimmed().isEmpty()) {
        // The old app's title was optional; the file name stands in for it.
        bookSession->book().setTitle(QFileInfo(session.sourcePath).completeBaseName());
    }

    if (m_workspace) {
        m_workspace->session().close();
        m_stack->removeWidget(m_workspace);
        m_workspace->deleteLater();
        m_workspace = nullptr;
    }

    m_workspace = new BookWorkspace(std::move(bookSession), m_appSettings, m_themeManager, m_languageManager, this);
    connect(m_workspace, &BookWorkspace::restartRequested, this, &MainWindow::restartApplication);
    connect(m_workspace, &BookWorkspace::closeRequested, this, &MainWindow::closeCurrentBook);
    connect(&m_workspace->session(), &BookSession::dirtyChanged, this, &MainWindow::updateWindowTitle);
    m_stack->addWidget(m_workspace);
    m_stack->setCurrentWidget(m_workspace);
    updateWindowTitle();

    if (converted) {
        // The conversion only exists in the working copy: closing now asks
        // whether to save it, like any other change.
        m_workspace->session().markDirty();
        BookFormatPrompts::showConversionNotes(this, session.sourcePath, conversionNotes);
    }
    return true;
}

void MainWindow::updateWindowTitle()
{
    if (!m_workspace) {
        setWindowModified(false);
        setWindowTitle(tr("StoryMaker"));
        return;
    }

    const QString bookName = QFileInfo(m_workspace->session().fileSession().sourcePath).completeBaseName();
    // "[*]" is Qt's placeholder for the platform's unsaved-changes marker.
    setWindowTitle(tr("%1[*] - StoryMaker").arg(bookName));
    setWindowModified(m_workspace->session().isDirty());
}

bool MainWindow::resolveUnsavedChanges()
{
    if (!m_workspace || !m_workspace->session().isDirty())
        return true;

    const auto choice = QMessageBox::question(this, tr("Unsaved Changes"),
        tr("Save changes before closing?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
        QMessageBox::Save);

    if (choice == QMessageBox::Cancel)
        return false;
    if (choice == QMessageBox::Discard)
        return true;
    if (!m_workspace->confirmFormatChangeBeforeSave())
        return false;
    if (m_workspace->session().save())
        return true;

    // Closing now would delete the only remaining copy of the unsaved work,
    // so staying open is the default.
    const auto closeAnyway = QMessageBox::critical(this, tr("Save Failed"),
        tr("The book could not be saved to \"%1\". Check that the folder still exists, "
           "that you can write to it, and that the disk is not full.\n\n"
           "Close anyway and lose the unsaved changes?")
            .arg(QDir::toNativeSeparators(m_workspace->session().fileSession().sourcePath)),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    return closeAnyway == QMessageBox::Yes;
}

void MainWindow::closeCurrentBook()
{
    if (!m_workspace || !resolveUnsavedChanges())
        return;

    if (isFullScreen())
        showNormal();

    m_workspace->session().close();
    m_stack->removeWidget(m_workspace);
    m_workspace->deleteLater();
    m_workspace = nullptr;

    m_mainPage->refresh();
    m_stack->setCurrentWidget(m_mainPage);
    updateWindowTitle();
}

bool MainWindow::offerCrashRecovery()
{
    for (const BookFileService::UnclosedSession &unclosed : m_bookFileService.findUnclosedSessions()) {
        // A session with no book.json never got past loading (e.g. an
        // old-format .bkf), so it cannot hold any edits and could never be
        // recovered anyway -- clear it instead of prompting every launch.
        const QString contentDir = m_bookFileService.sessionDirectory(unclosed.sessionId) + QStringLiteral("/content");
        if (!m_bookFileService.readBookJson(contentDir)) {
            m_bookFileService.discardUnclosedSession(unclosed.sessionId);
            continue;
        }

        QMessageBox box(this);
        box.setIcon(QMessageBox::Warning);
        box.setWindowTitle(tr("Recover Unsaved Work"));
        box.setText(tr("StoryMaker did not close properly the last time \"%1\" was open (%2).")
            .arg(QFileInfo(unclosed.sourcePath).fileName(),
                 QLocale().toString(unclosed.openedAt, QLocale::ShortFormat)));
        box.setInformativeText(tr("Recover the work from that session? Recovering opens the book with those "
                                  "changes still unsaved, so you can check them before saving. Discarding "
                                  "deletes them for good."));
        QPushButton *recoverButton = box.addButton(tr("Recover"), QMessageBox::AcceptRole);
        QPushButton *discardButton = box.addButton(tr("Discard"), QMessageBox::DestructiveRole);
        box.addButton(tr("Decide Later"), QMessageBox::RejectRole);
        box.setDefaultButton(recoverButton);
        box.exec();

        if (box.clickedButton() == discardButton) {
            m_bookFileService.discardUnclosedSession(unclosed.sessionId);
            continue;
        }
        if (box.clickedButton() != recoverButton)
            continue;

        const auto session = m_bookFileService.adoptUnclosedSession(unclosed.sessionId);
        bool reported = false;
        if (session && enterBookWorkspace(*session, &reported)) {
            // Whatever is in the recovered session was never written to the
            // book file -- it stays pending until the writer saves.
            m_workspace->session().markDirty();
            m_appSettings.addRecentFile(session->sourcePath);
            return true;
        }

        // Left on disk untouched: a failed recovery must not destroy the
        // only copy of the work, and it will be offered again next launch.
        if (session)
            m_bookFileService.releaseSession(session->sessionId);
        if (!reported) {
            QMessageBox::warning(this, tr("Recover Unsaved Work"),
                tr("That session could not be recovered. Its files were left in place at:\n%1")
                    .arg(QDir::toNativeSeparators(m_bookFileService.sessionDirectory(unclosed.sessionId))));
        }
    }
    return false;
}

bool MainWindow::restartApplication()
{
    // Grab this before close(), which tears the workspace down on acceptance.
    const QString bookPath = m_workspace ? m_workspace->session().fileSession().sourcePath : QString();

    if (!close()) // reuses closeEvent()'s save/discard/cancel prompt
        return false;

    QStringList args;
    if (!bookPath.isEmpty())
        args << bookPath;

    // Inside an AppImage the executable lives on a mount that goes away with
    // this process, so the AppImage itself has to be relaunched. Checking
    // APPDIR too: both variables are also inherited when some *other*
    // AppImage (a file manager, say) launched an ordinary install.
    QString program = QCoreApplication::applicationFilePath();
    const QString appImage = qEnvironmentVariable("APPIMAGE");
    const QString appDir = qEnvironmentVariable("APPDIR");
    if (!appImage.isEmpty() && !appDir.isEmpty() && program.startsWith(appDir + QLatin1Char('/')))
        program = appImage;
    QProcess::startDetached(program, args);

    QCoreApplication::quit();
    return true;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (!resolveUnsavedChanges()) {
        event->ignore();
        return;
    }

    if (m_workspace)
        m_workspace->session().close();

    event->accept();
}
