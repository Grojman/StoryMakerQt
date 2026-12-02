#include "WorkbenchPage.h"

#include "../../services/booksession/BookSession.h"
#include "../../services/bookfileservice/BookFileService.h"
#include "../../widgets/RichTextShortcuts.h"

#include <QFileInfo>
#include <QFont>
#include <QHBoxLayout>
#include <QIcon>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStyle>
#include <QTextEdit>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

WorkbenchPage::WorkbenchPage(BookSession &session, QWidget *parent)
    : QWidget(parent)
    , m_session(session)
    , m_storage(session.fileSession().contentDir + QLatin1Char('/') + QLatin1String(BookFileService::kWorkbenchDirName))
{
    m_storage.ensureRootExists();

    auto *addButton = new QToolButton;
    addButton->setIcon(QIcon(QStringLiteral(":/icons/add.svg")));
    addButton->setToolTip(tr("New File or Folder"));
    addButton->setPopupMode(QToolButton::InstantPopup);

    auto *addMenu = new QMenu(addButton);
    QAction *addFileAction = addMenu->addAction(tr("File"));
    QAction *addFolderAction = addMenu->addAction(tr("Folder"));
    addButton->setMenu(addMenu);

    auto *toolbarLayout = new QHBoxLayout;
    toolbarLayout->addStretch();
    toolbarLayout->addWidget(addButton);

    m_tree = new QTreeWidget;
    m_tree->setHeaderHidden(true);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);

    auto *treeLayout = new QVBoxLayout;
    treeLayout->setContentsMargins(0, 0, 0, 0);
    treeLayout->addLayout(toolbarLayout);
    treeLayout->addWidget(m_tree, 1);
    auto *treePane = new QWidget;
    treePane->setLayout(treeLayout);

    m_titleEdit = new QLineEdit;
    m_titleEdit->setPlaceholderText(tr("File title"));
    QFont titleFont = m_titleEdit->font();
    titleFont.setBold(true);
    titleFont.setPointSize(titleFont.pointSize() + 4);
    m_titleEdit->setFont(titleFont);

    m_contentEdit = new QTextEdit;
    m_contentEdit->setAcceptRichText(true);
    m_contentEdit->setPlaceholderText(tr("Start writing..."));
    installRichTextShortcuts(m_contentEdit);

    auto *editorLayout = new QVBoxLayout;
    editorLayout->addWidget(m_titleEdit);
    editorLayout->addWidget(m_contentEdit, 1);

    m_editorPane = new QWidget;
    m_editorPane->setLayout(editorLayout);
    m_editorPane->setEnabled(false);

    auto *splitter = new QSplitter;
    splitter->addWidget(treePane);
    splitter->addWidget(m_editorPane);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({ 260, 640 });

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->addWidget(splitter);

    connect(addFileAction, &QAction::triggered, this, [this] { addNewEntry(false); });
    connect(addFolderAction, &QAction::triggered, this, [this] { addNewEntry(true); });
    connect(m_tree, &QTreeWidget::customContextMenuRequested, this, &WorkbenchPage::onContextMenuRequested);
    connect(m_tree, &QTreeWidget::currentItemChanged, this, &WorkbenchPage::onCurrentItemChanged);
    connect(m_tree, &QTreeWidget::itemChanged, this, &WorkbenchPage::onTreeItemChanged);
    connect(m_titleEdit, &QLineEdit::editingFinished, this, &WorkbenchPage::onTitleEditingFinished);
    connect(m_contentEdit, &QTextEdit::textChanged, this, &WorkbenchPage::onContentChanged);

    refreshTree();
}

QString WorkbenchPage::folderForNewItem() const
{
    QTreeWidgetItem *current = m_tree->currentItem();
    if (!current)
        return m_storage.rootDir();

    const QString path = current->data(0, Qt::UserRole).toString();
    return QFileInfo(path).isDir() ? path : QFileInfo(path).absolutePath();
}

void WorkbenchPage::populateChildren(QTreeWidgetItem *parentItem, const QString &dirPath)
{
    for (const WorkbenchStorage::Entry &entry : m_storage.entries(dirPath)) {
        auto *item = new QTreeWidgetItem;
        item->setData(0, Qt::UserRole, entry.path);
        item->setText(0, entry.title);
        item->setIcon(0, style()->standardIcon(entry.isFolder ? QStyle::SP_DirIcon : QStyle::SP_FileIcon));
        if (entry.isFolder)
            item->setFlags(item->flags() | Qt::ItemIsEditable);

        if (parentItem)
            parentItem->addChild(item);
        else
            m_tree->addTopLevelItem(item);

        m_itemsByPath.insert(entry.path, item);

        if (entry.isFolder)
            populateChildren(item, entry.path);
    }
}

void WorkbenchPage::refreshTree(const QString &selectPath)
{
    QString target = selectPath;
    if (target.isEmpty() && m_tree->currentItem())
        target = m_tree->currentItem()->data(0, Qt::UserRole).toString();

    const QSignalBlocker treeBlocker(m_tree);
    m_tree->clear();
    m_itemsByPath.clear();
    populateChildren(nullptr, m_storage.rootDir());

    if (QTreeWidgetItem *item = m_itemsByPath.value(target))
        m_tree->setCurrentItem(item);
}

void WorkbenchPage::loadEditorFor(QTreeWidgetItem *item)
{
    const QSignalBlocker titleBlocker(m_titleEdit);
    const QSignalBlocker contentBlocker(m_contentEdit);

    const QString path = item ? item->data(0, Qt::UserRole).toString() : QString();
    const bool isFile = !path.isEmpty() && !QFileInfo(path).isDir();

    if (!isFile) {
        m_editingFilePath.clear();
        m_titleEdit->clear();
        m_contentEdit->clear();
        m_editorPane->setEnabled(false);
        return;
    }

    m_editingFilePath = path;
    m_titleEdit->setText(QFileInfo(path).completeBaseName());
    m_contentEdit->setMarkdown(escapeMarkdownAngleBracketHazard(m_storage.readContent(path)));
    m_editorPane->setEnabled(true);
}

void WorkbenchPage::onCurrentItemChanged(QTreeWidgetItem *current, QTreeWidgetItem *previous)
{
    Q_UNUSED(previous)
    loadEditorFor(current);
}

void WorkbenchPage::onContentChanged()
{
    if (m_editingFilePath.isEmpty())
        return;

    m_storage.writeContent(m_editingFilePath, escapeMarkdownAngleBracketHazard(m_contentEdit->toMarkdown()));
    m_session.markDirty();
}

void WorkbenchPage::onTitleEditingFinished()
{
    if (m_editingFilePath.isEmpty())
        return;

    const QString newTitle = m_titleEdit->text().trimmed();
    if (newTitle.isEmpty()) {
        m_titleEdit->setText(QFileInfo(m_editingFilePath).completeBaseName());
        return;
    }

    const auto newPath = m_storage.rename(m_editingFilePath, newTitle);
    if (!newPath || *newPath == m_editingFilePath)
        return;

    m_editingFilePath = *newPath;
    m_session.markDirty();
    refreshTree(m_editingFilePath);
}

void WorkbenchPage::onTreeItemChanged(QTreeWidgetItem *item, int column)
{
    Q_UNUSED(column)

    const QString oldPath = item->data(0, Qt::UserRole).toString();
    // Only folders are inline-renamed in the tree -- files are renamed via
    // the editor pane's title field (see the class doc comment).
    if (oldPath.isEmpty() || !QFileInfo(oldPath).isDir())
        return;

    const QString newTitle = item->text(0).trimmed();
    if (newTitle.isEmpty() || newTitle == QFileInfo(oldPath).fileName()) {
        const QSignalBlocker blocker(m_tree);
        item->setText(0, QFileInfo(oldPath).fileName());
        return;
    }

    const auto newPath = m_storage.rename(oldPath, newTitle);
    if (!newPath) {
        const QSignalBlocker blocker(m_tree);
        item->setText(0, QFileInfo(oldPath).fileName());
        return;
    }

    m_session.markDirty();
    refreshTree(*newPath);
}

void WorkbenchPage::addNewEntry(bool isFolder)
{
    const QString parentDir = folderForNewItem();
    const auto entry = isFolder ? m_storage.createFolder(parentDir, tr("New Folder"))
                                 : m_storage.createFile(parentDir, tr("New File"));
    if (!entry)
        return;

    m_session.markDirty();
    refreshTree(entry->path);

    QTreeWidgetItem *item = m_itemsByPath.value(entry->path);
    if (!item)
        return;

    if (item->parent())
        item->parent()->setExpanded(true);
    m_tree->setCurrentItem(item);

    // Jump straight into renaming so the writer can type a real title
    // immediately, without a separate "now go rename it" step.
    if (isFolder)
        m_tree->editItem(item, 0);
    else {
        m_titleEdit->setFocus();
        m_titleEdit->selectAll();
    }
}

void WorkbenchPage::deleteEntry(QTreeWidgetItem *item)
{
    if (!item)
        return;

    const QString path = item->data(0, Qt::UserRole).toString();
    const bool isFolder = QFileInfo(path).isDir();

    const QString message = isFolder
        ? tr("Delete \"%1\" and everything inside it? This cannot be undone.").arg(item->text(0))
        : tr("Delete \"%1\"? This cannot be undone.").arg(item->text(0));
    if (QMessageBox::question(this, tr("Delete"), message) != QMessageBox::Yes)
        return;

    if (!m_storage.remove(path))
        return;

    if (m_editingFilePath == path || m_editingFilePath.startsWith(path + QLatin1Char('/')))
        loadEditorFor(nullptr);

    m_session.markDirty();
    refreshTree();
}

void WorkbenchPage::onContextMenuRequested(const QPoint &pos)
{
    QTreeWidgetItem *item = m_tree->itemAt(pos);
    if (item)
        m_tree->setCurrentItem(item);

    const QString path = item ? item->data(0, Qt::UserRole).toString() : QString();
    const bool canHoldChildren = item == nullptr || QFileInfo(path).isDir();

    QMenu menu(this);
    QAction *newFileAction = canHoldChildren ? menu.addAction(tr("New File")) : nullptr;
    QAction *newFolderAction = canHoldChildren ? menu.addAction(tr("New Folder")) : nullptr;
    QAction *renameAction = item ? menu.addAction(tr("Rename")) : nullptr;
    QAction *deleteAction = item ? menu.addAction(tr("Delete")) : nullptr;

    QAction *chosen = menu.exec(m_tree->viewport()->mapToGlobal(pos));
    if (!chosen)
        return;

    if (chosen == newFileAction) {
        addNewEntry(false);
    } else if (chosen == newFolderAction) {
        addNewEntry(true);
    } else if (chosen == renameAction) {
        if (QFileInfo(path).isDir())
            m_tree->editItem(item, 0);
        else {
            m_titleEdit->setFocus();
            m_titleEdit->selectAll();
        }
    } else if (chosen == deleteAction) {
        deleteEntry(item);
    }
}
