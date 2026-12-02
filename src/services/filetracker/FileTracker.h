#pragma once

#include <QDateTime>
#include <QFileSystemWatcher>
#include <QObject>
#include <QString>
#include <QVector>

#include <optional>

class QWidget;

// Watches one folder (non-recursive) for additions, removals, and edits to
// its .bkf project files, and bundles the handful of OS-native dialogs and
// filesystem operations the file-browser panel needs around that folder.
// This is the Qt-side equivalent of the C# app's services/filetracker/FileTracker.cs.
//
// Unlike the C# version, which takes a callback into StartTracking(), this
// exposes changed() as a normal Qt signal -- connect to it however many
// listeners you need, the Qt-idiomatic way.
class FileTracker : public QObject
{
    Q_OBJECT

public:
    struct TrackedFileData
    {
        QString name;
        QString fullPath;
        QDateTime lastModified;
        bool isDirectory;
    };

    explicit FileTracker(QObject *parent = nullptr);

    // Starts watching `path`. A no-op if already tracking something --
    // use updatePath()/moveUp() to redirect an active tracker instead.
    void startTracking(const QString &path);
    void stopTracking();

    void updatePath(const QString &newPath);
    void moveUp();

    bool isTracking() const;
    QString path() const;

    // .bkf files and subdirectories directly inside the tracked folder --
    // not recursive.
    QVector<TrackedFileData> files() const;

    std::optional<QString> askNewFolder(QWidget *parentWidget = nullptr) const;
    std::optional<QString> askNewFile(const QString &nameFilter, QWidget *parentWidget = nullptr) const;
    std::optional<QString> askFilePath(const QString &nameFilter, QWidget *parentWidget = nullptr) const;

    std::optional<TrackedFileData> createFolder(const QString &folderName) const;
    bool deleteFile(const QString &fullPath) const;

    // Opens `path` with whatever application the OS associates with it.
    bool tryOpenFile(const QString &path) const;

signals:
    // Something inside the tracked folder was added, removed, or (for a
    // watched .bkf file) modified. Fires once per underlying OS event --
    // not debounced, same as the C# FileSystemWatcher-based version.
    void changed();

private slots:
    void onDirectoryChanged(const QString &changedPath);
    void onFileChanged(const QString &changedPath);

private:
    // (Re)watches m_path itself plus every .bkf file directly inside it.
    // Needed after every directoryChanged signal too: QFileSystemWatcher
    // drops a file's watch automatically once it's deleted, but never adds
    // one for a file that just appeared.
    void watchDirectoryContents();

    QFileSystemWatcher m_watcher;
    QString m_path;
};
