#include "MainPage.h"

#include "../../services/appsettings/AppSettings.h"
#include "../../services/bookfileservice/BookFileService.h"
#include "../../services/filetracker/FileTracker.h"
#include "../../services/legacyimport/LegacyProjectImporter.h"
#include "../../services/thememanager/ThemeManager.h"
#include "../../widgets/AboutDialog.h"

#include <QAction>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QStackedWidget>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

namespace {

constexpr int kIconTileSize = 64;

QFrame *makeSeparator()
{
    auto *line = new QFrame;
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    return line;
}

}

MainPage::MainPage(FileTracker &fileTracker, AppSettings &appSettings, BookFileService &bookFileService,
                    ThemeManager &themeManager, QWidget *parent)
    : QWidget(parent)
    , m_fileTracker(fileTracker)
    , m_appSettings(appSettings)
    , m_bookFileService(bookFileService)
    , m_themeManager(themeManager)
{
    // --- Header: greeting (left) + app branding (right) ---
    m_greetingTitle = new QLabel(tr("Welcome"));
    m_greetingSubtitle = new QLabel(tr("Choose a file, or create a new one"));
    auto *greetingLayout = new QVBoxLayout;
    greetingLayout->addWidget(m_greetingTitle);
    greetingLayout->addWidget(m_greetingSubtitle);

    m_appTitleLabel = new QLabel(tr("Story Maker"));
    m_appTitleLabel->setAlignment(Qt::AlignRight);
    m_appTaglineLabel = new QLabel(tr("Give life to your stories"));
    m_appTaglineLabel->setAlignment(Qt::AlignRight);
    auto *brandingLayout = new QVBoxLayout;
    brandingLayout->addWidget(m_appTitleLabel);
    brandingLayout->addWidget(m_appTaglineLabel);

    // The app icon doubles as the way into the About window (version,
    // licenses, where logs and backups live).
    auto *aboutButton = new QToolButton;
    aboutButton->setIcon(QIcon(QStringLiteral(":/icons/app-icon.svg")));
    aboutButton->setIconSize(QSize(56, 56));
    aboutButton->setAutoRaise(true);
    aboutButton->setToolTip(tr("About StoryMaker"));
    connect(aboutButton, &QToolButton::clicked, this, [this] { AboutDialog::show(this); });

    auto *headerLayout = new QHBoxLayout;
    headerLayout->addLayout(greetingLayout);
    headerLayout->addStretch();
    headerLayout->addLayout(brandingLayout);
    headerLayout->addWidget(aboutButton);

    // --- Nav row: folder controls (left) + new-element controls (right) ---
    m_changeFolderButton = new QToolButton;
    m_changeFolderButton->setIcon(QIcon(QStringLiteral(":/icons/change-folder.svg")));
    m_changeFolderButton->setToolTip(tr("Change folder"));

    m_goBackButton = new QToolButton;
    m_goBackButton->setIcon(QIcon(QStringLiteral(":/icons/go_back_folder.svg")));
    m_goBackButton->setToolTip(tr("Go up one level"));
    m_goBackButton->setEnabled(false);

    m_currentPathLabel = new QLabel;
    m_currentPathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

    auto *folderControlsLayout = new QHBoxLayout;
    folderControlsLayout->addWidget(m_changeFolderButton);
    folderControlsLayout->addWidget(m_goBackButton);
    folderControlsLayout->addWidget(new QLabel(tr("You are in:")));
    folderControlsLayout->addWidget(m_currentPathLabel, 1);

    m_newElementNameEdit = new QLineEdit;
    m_newElementNameEdit->setPlaceholderText(tr("Type a name..."));
    m_newElementNameEdit->setEnabled(false);

    m_createFolderButton = new QToolButton;
    m_createFolderButton->setIcon(QIcon(QStringLiteral(":/icons/new-folder.svg")));
    m_createFolderButton->setToolTip(tr("Create folder"));
    m_createFolderButton->setEnabled(false);

    m_createBookButton = new QToolButton;
    m_createBookButton->setIcon(QIcon(QStringLiteral(":/icons/new-file.svg")));
    m_createBookButton->setToolTip(tr("New book"));
    m_createBookButton->setEnabled(false);

    // Unlike create-folder/create-book, this doesn't consume
    // m_newElementNameEdit's text (the source file's own name becomes the
    // destination's), so it stays enabled independent of that field --
    // only a tracked folder to import into is required, checked in the
    // handler itself.
    m_importLegacyButton = new QToolButton;
    m_importLegacyButton->setIcon(QIcon(QStringLiteral(":/icons/new-file.svg")));
    m_importLegacyButton->setToolTip(tr("Import a book from the old StoryMaker"));

    auto *newElementLayout = new QHBoxLayout;
    newElementLayout->addWidget(m_newElementNameEdit);
    newElementLayout->addWidget(m_createFolderButton);
    newElementLayout->addWidget(m_createBookButton);
    newElementLayout->addWidget(m_importLegacyButton);

    auto *navLayout = new QHBoxLayout;
    navLayout->addLayout(folderControlsLayout, 1);
    navLayout->addLayout(newElementLayout);

    // --- Files area: grid of tiles, or an empty-state message ---
    m_filesList = new QListWidget;
    m_filesList->setViewMode(QListView::IconMode);
    m_filesList->setIconSize(QSize(kIconTileSize, kIconTileSize));
    m_filesList->setResizeMode(QListView::Adjust);
    m_filesList->setMovement(QListView::Static);
    m_filesList->setWordWrap(true);
    m_filesList->setSpacing(12);
    m_filesList->setContextMenuPolicy(Qt::CustomContextMenu);

    m_emptyStateLabel = new QLabel(tr("No folder selected. Choose one on your computer to open or create a new project."));
    m_emptyStateLabel->setAlignment(Qt::AlignCenter);
    m_emptyStateLabel->setWordWrap(true);
    QFont emptyStateFont = m_emptyStateLabel->font();
    emptyStateFont.setPointSize(emptyStateFont.pointSize() + 4);
    emptyStateFont.setBold(true);
    m_emptyStateLabel->setFont(emptyStateFont);

    m_filesStack = new QStackedWidget;
    m_filesStack->addWidget(m_filesList);       // index 0: has a tracked folder
    m_filesStack->addWidget(m_emptyStateLabel); // index 1: nothing tracked / folder missing

    // --- Recent files panel (not present in the C# app) ---
    auto *recentFilesHeader = new QLabel(tr("Recent Files"));
    QFont headerFont = recentFilesHeader->font();
    headerFont.setBold(true);
    recentFilesHeader->setFont(headerFont);

    m_recentFilesList = new QListWidget;
    m_recentFilesList->setSpacing(4);

    auto *recentFilesLayout = new QVBoxLayout;
    recentFilesLayout->setContentsMargins(0, 0, 0, 0);
    recentFilesLayout->addWidget(recentFilesHeader);
    recentFilesLayout->addWidget(m_recentFilesList, 1);
    auto *recentFilesPanel = new QWidget;
    recentFilesPanel->setLayout(recentFilesLayout);
    recentFilesPanel->setFixedWidth(260);

    auto *bodyLayout = new QHBoxLayout;
    bodyLayout->addWidget(m_filesStack, 1);
    bodyLayout->addWidget(recentFilesPanel);

    // --- Assemble ---
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addLayout(headerLayout);
    mainLayout->addWidget(makeSeparator());
    mainLayout->addLayout(navLayout);
    mainLayout->addWidget(makeSeparator());
    mainLayout->addLayout(bodyLayout, 1);

    // --- Wiring ---
    connect(m_changeFolderButton, &QToolButton::clicked, this, &MainPage::onChangeFolderClicked);
    connect(m_goBackButton, &QToolButton::clicked, this, &MainPage::onGoBackClicked);
    connect(m_createFolderButton, &QToolButton::clicked, this, &MainPage::onCreateFolderClicked);
    connect(m_createBookButton, &QToolButton::clicked, this, &MainPage::onCreateBookClicked);
    connect(m_importLegacyButton, &QToolButton::clicked, this, &MainPage::onImportLegacyClicked);
    connect(m_newElementNameEdit, &QLineEdit::textChanged, this, &MainPage::onNewElementNameChanged);
    // Both itemClicked (single mouse click -- the actual ask: open on one
    // click, not two) and itemActivated (Enter/Return via keyboard nav,
    // and double-click on styles where single-click activation isn't the
    // platform default) route to the same handler. If the first click of
    // a double-click already opened the item and navigated away, the
    // second click's itemActivated either lands on a different page
    // (harmless) or re-opens/re-navigates to the same target (idempotent).
    connect(m_filesList, &QListWidget::itemClicked, this, &MainPage::onFileItemActivated);
    connect(m_filesList, &QListWidget::itemActivated, this, &MainPage::onFileItemActivated);
    connect(m_filesList, &QListWidget::customContextMenuRequested, this, &MainPage::onFileItemContextMenuRequested);
    connect(m_recentFilesList, &QListWidget::itemClicked, this, &MainPage::onRecentFileActivated);
    connect(m_recentFilesList, &QListWidget::itemActivated, this, &MainPage::onRecentFileActivated);
    connect(&m_fileTracker, &FileTracker::changed, this, &MainPage::refreshFileList);
    connect(&m_themeManager, &ThemeManager::themeChanged, this, &MainPage::onThemeChanged);

    applyThemeFonts();

    // --- Initial state: resume the persisted tracked folder, if any/still valid ---
    const QString savedPath = m_appSettings.trackedFolderPath();
    if (!savedPath.isEmpty() && QDir(savedPath).exists())
        m_fileTracker.startTracking(savedPath);

    refreshFileList();
    refreshRecentFiles();
}

void MainPage::navigateTo(const QString &path)
{
    if (!m_fileTracker.isTracking())
        m_fileTracker.startTracking(path);
    else if (m_fileTracker.path() != path)
        m_fileTracker.updatePath(path);

    // Persisted immediately, not batched or deferred to app close -- see
    // the class-level comment on why.
    m_appSettings.setTrackedFolderPath(m_fileTracker.path());
    refreshFileList();
}

void MainPage::onChangeFolderClicked()
{
    const auto chosen = m_fileTracker.askNewFolder(this);
    if (chosen)
        navigateTo(*chosen);
}

void MainPage::onGoBackClicked()
{
    m_fileTracker.moveUp();
    navigateTo(m_fileTracker.path());
}

void MainPage::onCreateFolderClicked()
{
    const QString name = m_newElementNameEdit->text().trimmed();
    if (name.isEmpty())
        return;

    if (m_fileTracker.createFolder(name)) {
        m_newElementNameEdit->clear();
        refreshFileList();
    }
}

void MainPage::onCreateBookClicked()
{
    QString name = m_newElementNameEdit->text().trimmed();
    if (name.isEmpty())
        return;

    if (!name.endsWith(QStringLiteral(".bkf"), Qt::CaseInsensitive))
        name += QStringLiteral(".bkf");

    const QString path = QDir(m_fileTracker.path()).filePath(name);
    if (m_bookFileService.createBook(path, QFileInfo(name).completeBaseName(), QString())) {
        m_newElementNameEdit->clear();
        refreshFileList();
    } else {
        QMessageBox::warning(this, tr("Cannot Create Book"), tr("A file already exists at that location."));
    }
}

void MainPage::onImportLegacyClicked()
{
    if (!m_fileTracker.isTracking()) {
        QMessageBox::information(this, tr("Import Book"),
            tr("Choose a folder first (see \"Change folder\" above) -- that's where the imported book will be created."));
        return;
    }

    const QString sourcePath = QFileDialog::getOpenFileName(
        this, tr("Select an old StoryMaker book to import"), QString(), tr("StoryMaker Book (*.bkf)"));
    if (sourcePath.isEmpty())
        return;

    const QString destinationPath =
        QDir(m_fileTracker.path()).filePath(QStringLiteral("imported_") + QFileInfo(sourcePath).completeBaseName()
                                            + QStringLiteral(".bkf"));
    if (QFile::exists(destinationPath)) {
        QMessageBox::warning(this, tr("Cannot Import Book"),
            tr("A file named \"%1\" already exists in this folder. Rename or remove it, then try again.")
                .arg(QFileInfo(destinationPath).fileName()));
        return;
    }

    const LegacyProjectImporter::Result result =
        LegacyProjectImporter{}.import(sourcePath, destinationPath, m_bookFileService);

    if (!result.success) {
        QMessageBox::warning(this, tr("Cannot Import Book"), result.errorMessage);
        return;
    }

    QString message = tr("\"%1\" was imported successfully.").arg(QFileInfo(destinationPath).fileName());
    if (!result.warnings.isEmpty())
        message += QStringLiteral("\n\n") + result.warnings.join(QStringLiteral("\n"));
    QMessageBox::information(this, tr("Import Book"), message);

    refreshFileList();
}

void MainPage::onNewElementNameChanged(const QString &text)
{
    Q_UNUSED(text)
    updateNavigationState();
}

void MainPage::onFileItemActivated(QListWidgetItem *item)
{
    const QString path = item->data(Qt::UserRole).toString();
    const bool isDirectory = item->data(Qt::UserRole + 1).toBool();

    if (isDirectory)
        navigateTo(path);
    else
        openBook(path);
}

void MainPage::onFileItemContextMenuRequested(const QPoint &pos)
{
    QListWidgetItem *item = m_filesList->itemAt(pos);
    if (!item)
        return;

    const QString path = item->data(Qt::UserRole).toString();
    const bool isDirectory = item->data(Qt::UserRole + 1).toBool();

    QMenu menu(this);
    QAction *backupsAction = isDirectory ? nullptr : menu.addAction(tr("Show Backups"));
    QAction *deleteAction = menu.addAction(tr("Delete"));
    QAction *chosen = menu.exec(m_filesList->mapToGlobal(pos));
    if (!chosen)
        return;

    if (chosen == backupsAction) {
        // One dated copy per session the book was opened in -- to restore
        // one, copy it back out of this folder and open it like any book.
        QDesktopServices::openUrl(QUrl::fromLocalFile(m_bookFileService.backupDirFor(path)));
        return;
    }
    if (chosen != deleteAction)
        return;

    if (!isDirectory && m_bookFileService.isLocked(path)) {
        QMessageBox::warning(this, tr("Cannot Delete Book"), tr("This book is currently open and cannot be deleted."));
        return;
    }

    const auto confirmed = QMessageBox::question(this, tr("Delete"),
        tr("Delete \"%1\"? This cannot be undone.").arg(item->text()));
    if (confirmed != QMessageBox::Yes)
        return;

    if (m_fileTracker.deleteFile(path))
        refreshFileList();
}

void MainPage::onRecentFileActivated(QListWidgetItem *item)
{
    openBook(item->data(Qt::UserRole).toString());
}

void MainPage::onThemeChanged()
{
    applyThemeFonts();
}

void MainPage::refreshFileList()
{
    m_filesList->clear();

    if (m_fileTracker.isTracking()) {
        for (const auto &data : m_fileTracker.files()) {
            auto *item = new QListWidgetItem(
                QIcon(data.isDirectory ? QStringLiteral(":/icons/folder-closed.svg") : QStringLiteral(":/icons/book-file.svg")),
                data.name);
            item->setData(Qt::UserRole, data.fullPath);
            item->setData(Qt::UserRole + 1, data.isDirectory);
            item->setToolTip(QLocale().toString(data.lastModified, QLocale::ShortFormat));
            m_filesList->addItem(item);
        }
    }

    updateNavigationState();
}

void MainPage::refreshRecentFiles()
{
    m_recentFilesList->clear();

    for (const auto &recent : m_appSettings.recentFiles()) {
        const QString name = QFileInfo(recent.path).completeBaseName();
        auto *item = new QListWidgetItem(
            tr("%1\n%2\nOpened: %3")
                .arg(name, recent.path, QLocale().toString(recent.openedAt, QLocale::ShortFormat)));
        item->setData(Qt::UserRole, recent.path);
        m_recentFilesList->addItem(item);
    }
}

void MainPage::updateNavigationState()
{
    const bool tracking = m_fileTracker.isTracking();

    m_goBackButton->setEnabled(tracking);
    m_currentPathLabel->setText(tracking ? m_fileTracker.path() : QString());
    m_newElementNameEdit->setEnabled(tracking);

    m_filesStack->setCurrentWidget(tracking ? static_cast<QWidget *>(m_filesList) : static_cast<QWidget *>(m_emptyStateLabel));

    const QString name = m_newElementNameEdit->text().trimmed();
    bool nameCollides = false;
    if (tracking) {
        for (const auto &f : m_fileTracker.files()) {
            if (f.name.compare(name, Qt::CaseInsensitive) == 0
                || f.name.compare(name + QStringLiteral(".bkf"), Qt::CaseInsensitive) == 0) {
                nameCollides = true;
                break;
            }
        }
    }
    const bool nameValid = tracking && !name.isEmpty() && !nameCollides;
    m_createFolderButton->setEnabled(nameValid);
    m_createBookButton->setEnabled(nameValid);
}

void MainPage::refresh()
{
    refreshFileList();
    refreshRecentFiles();
    updateNavigationState();
}

void MainPage::openBook(const QString &path)
{
    if (m_bookFileService.isLocked(path)) {
        const auto owner = m_bookFileService.lockOwner(path);
        const QString detail = owner
            ? tr("It is currently open in %1 on %2.").arg(owner->appName, owner->hostname)
            : tr("It is currently open elsewhere.");
        QMessageBox::warning(this, tr("Cannot Open Book"), detail);
        return;
    }

    const auto session = m_bookFileService.openBook(path);
    if (!session) {
        QMessageBox::warning(this, tr("Cannot Open Book"),
                              tr("The book could not be opened. The file may be missing or corrupted."));
        return;
    }

    m_appSettings.addRecentFile(path);
    refreshRecentFiles();
    emit bookOpened(*session);
}

void MainPage::applyThemeFonts()
{
    const Theme &theme = m_themeManager.current();
    if (theme.name.isEmpty())
        return;

    const QString titleFamily = theme.titleFontFamily.isEmpty() ? font().family() : theme.titleFontFamily;

    QFont titleFont(titleFamily);
    titleFont.setBold(true);
    titleFont.setPointSize(22);

    QFont subtitleFont(titleFamily);
    subtitleFont.setPointSize(14);

    m_greetingTitle->setFont(titleFont);
    m_appTitleLabel->setFont(titleFont);
    m_greetingSubtitle->setFont(subtitleFont);
    m_appTaglineLabel->setFont(subtitleFont);
}
