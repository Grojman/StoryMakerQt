#pragma once

#include <QString>
#include <QVector>

#include <optional>

// Thin wrapper around real files/folders under one book's Workbench
// directory (BookFileService::kWorkbenchDirName under the session's content
// dir) -- see WorkbenchPage's own doc comment on why these are real
// filesystem entries rather than one more JSON-collection model like every
// other page in this app: the point of this feature is a writer's free-form
// scratch space, and real files/folders (which round-trip through the
// book's zip archive exactly like kManuscriptDirName's chapter files
// already do -- no extra wiring needed there) serve that better than
// another id/header/chunk model to keep in sync.
//
// Every method here takes the relevant path explicitly rather than this
// class keeping its own cursor/selection state -- WorkbenchPage's
// QTreeWidget is the only thing that needs that.
class WorkbenchStorage
{
public:
    struct Entry
    {
        QString path;     // absolute
        QString title;    // display name: kFileSuffix stripped for files, as-is for folders
        bool isFolder = false;
    };

    // Extension every workbench file is given on disk (chosen because
    // content is stored as Markdown -- see WorkbenchPage), stripped from
    // Entry::title/rename()'s newTitle wherever a title is displayed or
    // edited so the writer only ever sees/types a plain title, never the
    // extension.
    static constexpr const char *kFileSuffix = ".md";

    explicit WorkbenchStorage(QString rootDir);

    const QString &rootDir() const { return m_rootDir; }

    // Creates the root directory itself if missing -- an older book saved
    // before this feature existed has no Workbench folder yet.
    void ensureRootExists() const;

    // Direct children of `dirPath` (folders before files, both
    // alphabetical) -- not recursive; WorkbenchPage recurses by calling
    // this again for each folder Entry it gets back.
    QVector<Entry> entries(const QString &dirPath) const;

    // Creates a new file/folder under `parentDir` titled `desiredTitle`,
    // disambiguated with " (2)", " (3)", ... if that title is already taken
    // there -- see uniqueTitle(). Returns the created Entry, or nullopt if
    // the underlying filesystem operation failed.
    std::optional<Entry> createFile(const QString &parentDir, const QString &desiredTitle) const;
    std::optional<Entry> createFolder(const QString &parentDir, const QString &desiredTitle) const;

    // Renames the file/folder at `path` to `newTitle`, disambiguated the
    // same way createFile()/createFolder() are if another sibling already
    // has that title (renaming to the title it already has is a no-op, not
    // a collision). Returns the new absolute path, or nullopt if `path`
    // doesn't exist or the rename failed.
    std::optional<QString> rename(const QString &path, const QString &newTitle) const;

    // Deletes the file, or the folder and everything inside it.
    bool remove(const QString &path) const;

    QString readContent(const QString &filePath) const;
    bool writeContent(const QString &filePath, const QString &content) const;

private:
    QString uniqueTitle(const QString &parentDir, const QString &desiredTitle, bool isFolder) const;

    QString m_rootDir;
};
