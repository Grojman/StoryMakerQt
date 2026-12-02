#pragma once

#include "WorkbenchStorage.h"

#include <QHash>
#include <QWidget>

class QLineEdit;
class QTextEdit;
class QTreeWidget;
class QTreeWidgetItem;

class BookSession;

// Workbench tab: a free-form scratch tree the writer can organize however
// they like -- folders and files, nested arbitrarily, each file holding a
// title and rich-text content (same markdown-via-QTextEdit storage as
// Chapter/Character/Subplot). The C# reference modeled this the same way as
// every other collection (an id/parentId "header" per node plus a separate
// "chunk" holding its content, opened lazily on click) -- effectively its
// own miniature chunk-editor clone. That indirection buys nothing here: a
// scratch folder has no reason not to just be a real folder, and a scratch
// note has no reason not to just be a real file, so this page skips the
// model layer entirely and talks straight to disk through WorkbenchStorage.
// One consequence worth knowing: Workbench edits are not staged in the
// in-memory Book the way every other page's are -- they're written to the
// session's working copy immediately (see onContentChanged()/rename
// handling below) and only reach the saved .bkf when BookSession::save()
// re-zips that working copy, same as everything else -- so
// BookSession::markDirty() is still called on every edit, purely so the
// "unsaved changes" indicator stays accurate.
//
// Layout: a QTreeWidget of the folder structure on the left, an editor pane
// on the right showing the selected file's title (editable, renames the
// file on disk on editingFinished -- not on every keystroke, since a
// filesystem rename is a more disruptive operation than a plain field
// write) and content (rich text, saved on every change). Folders have no
// content to show in that pane, so they're renamed in place in the tree
// instead (double-click, F2, or the context menu) -- see
// onTreeItemChanged().
class WorkbenchPage : public QWidget
{
    Q_OBJECT

public:
    explicit WorkbenchPage(BookSession &session, QWidget *parent = nullptr);

private slots:
    void onContextMenuRequested(const QPoint &pos);
    void onCurrentItemChanged(QTreeWidgetItem *current, QTreeWidgetItem *previous);
    void onTreeItemChanged(QTreeWidgetItem *item, int column);
    void onTitleEditingFinished();
    void onContentChanged();

private:
    // Rebuilds the tree from disk. Re-selects `selectPath` afterward if
    // given (used after a rename/create, where the path just changed so the
    // pre-rebuild selection can't be recovered by reading it back off the
    // now-stale QTreeWidgetItem -- see onTitleEditingFinished()/
    // onTreeItemChanged()); otherwise falls back to whatever path the
    // current item held before the rebuild.
    void refreshTree(const QString &selectPath = QString());
    void populateChildren(QTreeWidgetItem *parentItem, const QString &dirPath);
    // Directory a new file/folder should be created into: the selected
    // folder, the selected file's parent folder, or the workbench root if
    // nothing is selected.
    QString folderForNewItem() const;
    void addNewEntry(bool isFolder);
    void deleteEntry(QTreeWidgetItem *item);
    // Points the editor pane at item's file (or clears/disables it for
    // nullptr or a folder -- folders have no content, see the class doc
    // comment). Blocks the editor widgets' signals while loading so this
    // never itself counts as a user edit.
    void loadEditorFor(QTreeWidgetItem *item);

    BookSession &m_session;
    WorkbenchStorage m_storage;

    QTreeWidget *m_tree = nullptr;
    QHash<QString, QTreeWidgetItem *> m_itemsByPath;

    QWidget *m_editorPane = nullptr;
    QLineEdit *m_titleEdit = nullptr;
    QTextEdit *m_contentEdit = nullptr;

    // Absolute path of the file currently loaded in the editor pane, empty
    // if none (nothing selected, or a folder is selected).
    QString m_editingFilePath;
};
