#include "BookWorkspace.h"

#include "RadialNavDialog.h"
#include "SearchDialog.h"
#include "TopNavBar.h"
#include "../NavPages.h"
#include "../bookcontent/BookContentPage.h"
#include "../characters/CharactersPage.h"
#include "../chronology/ChronologyPage.h"
#include "../export/ExportPage.h"
#include "../export/PdfExportPage.h"
#include "../locations/LocationsPage.h"
#include "../notes/NotesPage.h"
#include "../plots/PlotsPage.h"
#include "../settings/SettingsPage.h"
#include "../wordcounter/WordCounterPage.h"
#include "../workbench/WorkbenchPage.h"
#include "../../services/appsettings/AppSettings.h"
#include "../../services/bookformat/BookFormatMigrator.h"
#include "../../services/booksession/BookSession.h"
#include "../../widgets/BookFormatPrompts.h"

#include <QApplication>
#include <QDir>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QShortcut>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

BookWorkspace::BookWorkspace(std::unique_ptr<BookSession> session, AppSettings &appSettings,
                              ThemeManager &themeManager, LanguageManager &languageManager, QWidget *parent)
    : QWidget(parent)
    , m_session(std::move(session))
    , m_appSettings(appSettings)
{
    m_navBar = new TopNavBar;

    m_pagesStack = new QStackedWidget;
    for (const NavPageInfo &page : NavPages::all()) {
        QWidget *pageWidget = nullptr;
        if (page.id == GroupID::Chapters) {
            m_bookContentPage = new BookContentPage(*m_session, themeManager);
            connect(m_bookContentPage, &BookContentPage::focusModeToggleRequested, this,
                    [this] { setFocusMode(!m_focusMode); });
            pageWidget = m_bookContentPage;
        } else if (page.id == GroupID::Characters) {
            pageWidget = m_charactersPage = new CharactersPage(*m_session);
        } else if (page.id == GroupID::Locations) {
            pageWidget = m_locationsPage = new LocationsPage(*m_session);
        } else if (page.id == GroupID::Notes) {
            pageWidget = new NotesPage(*m_session);
        } else if (page.id == GroupID::Chronology) {
            pageWidget = new ChronologyPage(*m_session, themeManager);
        } else if (page.id == GroupID::Plots) {
            pageWidget = m_plotsPage = new PlotsPage(*m_session, themeManager);
        } else if (page.id == GroupID::Workbench) {
            pageWidget = new WorkbenchPage(*m_session);
        } else if (page.id == GroupID::WordCounter) {
            pageWidget = new WordCounterPage(*m_session);
        } else if (page.id == GroupID::Settings) {
            auto *settingsPage = new SettingsPage(*m_session, m_appSettings, themeManager, languageManager);
            connect(settingsPage, &SettingsPage::restartRequested, this, &BookWorkspace::restartRequested);
            pageWidget = settingsPage;
        } else if (page.id == GroupID::ExportEpub) {
            pageWidget = new ExportPage(*m_session);
        } else if (page.id == GroupID::ExportPdf) {
            pageWidget = new PdfExportPage(*m_session);
        } else {
            auto *placeholder = new QLabel(tr("%1 — coming soon").arg(page.label));
            placeholder->setAlignment(Qt::AlignCenter);
            pageWidget = placeholder;
        }
        m_pageIndex.insert(page.id, m_pagesStack->addWidget(pageWidget));
    }

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_navBar);
    layout->addWidget(m_pagesStack, 1);

    m_wheel = new RadialNavDialog(this);

    navigateTo(GroupID::Chapters);

    connect(m_navBar, &TopNavBar::pageSelected, this, &BookWorkspace::navigateTo);
    connect(m_navBar, &TopNavBar::saveRequested, this, [this] { save(); });
    connect(m_navBar, &TopNavBar::searchRequested, this, &BookWorkspace::openSearch);
    connect(m_navBar, &TopNavBar::closeBookRequested, this, &BookWorkspace::closeRequested);
    connect(m_wheel, &RadialNavDialog::picked, this, &BookWorkspace::navigateTo);
    connect(m_session.get(), &BookSession::dirtyChanged, m_navBar, &TopNavBar::setDirty);

    auto *saveShortcut = new QShortcut(QKeySequence::Save, this);
    connect(saveShortcut, &QShortcut::activated, this, [this] { save(); });

    auto *searchShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F), this);
    connect(searchShortcut, &QShortcut::activated, this, &BookWorkspace::openSearch);

    auto *focusShortcut = new QShortcut(QKeySequence(Qt::Key_F11), this);
    connect(focusShortcut, &QShortcut::activated, this, [this] { setFocusMode(!m_focusMode); });

    m_autosaveTimer = new QTimer(this);
    m_autosaveTimer->setSingleShot(true);
    connect(m_autosaveTimer, &QTimer::timeout, this, [this] {
        if (m_appSettings.autosaveEnabled())
            save(true);
    });
    connect(m_session.get(), &BookSession::changed, this, [this] {
        if (m_appSettings.autosaveEnabled())
            m_autosaveTimer->start(m_appSettings.autosaveDelaySeconds() * 1000);
    });

    qApp->installEventFilter(this);
}

BookWorkspace::~BookWorkspace()
{
    qApp->removeEventFilter(this);
}

bool BookWorkspace::fileNeedsFormatChange()
{
    if (m_fileFormatVersion == -2)
        m_fileFormatVersion = BookFormat::detectArchiveVersion(m_session->fileSession().sourcePath);
    // Unknown (e.g. the file was deleted meanwhile): nothing to warn about.
    return m_fileFormatVersion >= 0 && m_fileFormatVersion < BookFormatVersion::kCurrent;
}

bool BookWorkspace::confirmFormatChangeBeforeSave()
{
    if (!fileNeedsFormatChange())
        return true;
    return BookFormatPrompts::confirmConversionOnSave(this, m_session->fileSession().sourcePath, m_fileFormatVersion,
                                                      m_session->backupDirectory());
}

bool BookWorkspace::save(bool isAutosave)
{
    if (fileNeedsFormatChange()) {
        if (isAutosave || !confirmFormatChangeBeforeSave())
            return false;
    }

    if (m_session->save()) {
        m_fileFormatVersion = BookFormatVersion::kCurrent;
        m_autosaveFailureReported = false;
        return true;
    }

    if (isAutosave && m_autosaveFailureReported)
        return false;
    m_autosaveFailureReported = true;

    QMessageBox::critical(this, tr("Save Failed"),
        tr("The book could not be saved to \"%1\".\n\n"
           "Your changes are still open here but are NOT on disk yet. Check that the folder still "
           "exists, that you can write to it, and that the disk is not full, then save again. "
           "Keep StoryMaker open until a save succeeds.")
            .arg(QDir::toNativeSeparators(m_session->fileSession().sourcePath)));
    return false;
}

void BookWorkspace::openSearch()
{
    const auto hit = SearchDialog::search(*m_session, this);
    if (!hit)
        return;

    if (m_focusMode && hit->page != GroupID::Chapters)
        setFocusMode(false);
    navigateTo(hit->page);

    if (hit->page == GroupID::Chapters && m_bookContentPage)
        m_bookContentPage->revealItem(hit->id, hit->searchText);
    else if (hit->page == GroupID::Characters && m_charactersPage)
        m_charactersPage->selectById(hit->id);
    else if (hit->page == GroupID::Locations && m_locationsPage)
        m_locationsPage->selectById(hit->id);
    else if (hit->page == GroupID::Plots && m_plotsPage && hit->id != -1)
        m_plotsPage->selectById(hit->id);
}

void BookWorkspace::setFocusMode(bool enabled)
{
    if (enabled == m_focusMode || !m_bookContentPage)
        return;
    m_focusMode = enabled;

    if (enabled)
        navigateTo(GroupID::Chapters);
    m_navBar->setVisible(!enabled);
    m_bookContentPage->setFocusMode(enabled);

    QWidget *topLevel = window();
    if (enabled) {
        m_wasFullScreenBeforeFocus = topLevel->isFullScreen();
        topLevel->showFullScreen();
    } else if (!m_wasFullScreenBeforeFocus) {
        topLevel->showNormal();
    }
}

void BookWorkspace::navigateTo(GroupID id)
{
    const auto it = m_pageIndex.constFind(id);
    if (it == m_pageIndex.constEnd())
        return;

    m_pagesStack->setCurrentIndex(it.value());
    m_navBar->setCurrentPage(id);
    m_currentPage = id;
}

bool BookWorkspace::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::KeyPress) {
        auto *keyEvent = static_cast<QKeyEvent *>(event);

        if (keyEvent->key() == Qt::Key_Control)
            m_ctrlPressed = true;

        if (keyEvent->key() == Qt::Key_Tab) {
            m_tabPressed = true;
            if (m_ctrlPressed && !m_focusMode && !m_wheel->isVisible()) {
                m_wheel->openFor(m_currentPage);
                return true; // swallow this one Tab so it doesn't also move focus
            }
        }

        if (keyEvent->key() == Qt::Key_Escape && m_wheel->isVisible()) {
            m_wheel->hide();
            m_ctrlPressed = false;
            m_tabPressed = false;
        }
    } else if (event->type() == QEvent::KeyRelease) {
        auto *keyEvent = static_cast<QKeyEvent *>(event);

        if (keyEvent->key() == Qt::Key_Control)
            m_ctrlPressed = false;
        if (keyEvent->key() == Qt::Key_Tab)
            m_tabPressed = false;

        if ((!m_ctrlPressed || !m_tabPressed) && m_wheel->isVisible()) {
            const auto hovered = m_wheel->hoveredPage();
            m_wheel->hide();
            if (hovered)
                navigateTo(*hovered);
        }
    }

    return QWidget::eventFilter(obj, event);
}
