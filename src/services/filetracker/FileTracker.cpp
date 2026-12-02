#include "FileTracker.h"

#include "../logger/Logger.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QUrl>

namespace {

bool isTrackedFile(const QFileInfo &info)
{
    return info.isFile() && info.suffix().compare(QStringLiteral("bkf"), Qt::CaseInsensitive) == 0;
}

}

FileTracker::FileTracker(QObject *parent)
    : QObject(parent)
{
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &FileTracker::onDirectoryChanged);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &FileTracker::onFileChanged);
}

void FileTracker::startTracking(const QString &path)
{
    if (isTracking())
        return;

    m_path = path;
    watchDirectoryContents();
}

void FileTracker::stopTracking()
{
    const QStringList watchedDirs = m_watcher.directories();
    const QStringList watchedFiles = m_watcher.files();

    if (!watchedDirs.isEmpty())
        m_watcher.removePaths(watchedDirs);
    if (!watchedFiles.isEmpty())
        m_watcher.removePaths(watchedFiles);
}

void FileTracker::updatePath(const QString &newPath)
{
    stopTracking();
    m_path = newPath;
    watchDirectoryContents();
}

void FileTracker::moveUp()
{
    QDir dir(m_path);
    if (dir.cdUp())
        updatePath(dir.absolutePath());
}

bool FileTracker::isTracking() const
{
    return !m_watcher.directories().isEmpty();
}

QString FileTracker::path() const
{
    return m_path;
}

void FileTracker::watchDirectoryContents()
{
    if (!QDir(m_path).exists()) {
        qCWarning(lcFileTracker) << "Directory does not exist:" << m_path;
        return;
    }

    m_watcher.addPath(m_path);

    QStringList filePaths;
    const auto entries = QDir(m_path).entryInfoList(QDir::Files);
    for (const auto &entry : entries) {
        if (isTrackedFile(entry))
            filePaths << entry.absoluteFilePath();
    }

    if (!filePaths.isEmpty())
        m_watcher.addPaths(filePaths);
}

void FileTracker::onDirectoryChanged(const QString &changedPath)
{
    Q_UNUSED(changedPath)

    watchDirectoryContents();
    emit changed();
}

void FileTracker::onFileChanged(const QString &changedPath)
{
    Q_UNUSED(changedPath)

    emit changed();
}

QVector<FileTracker::TrackedFileData> FileTracker::files() const
{
    QVector<TrackedFileData> result;

    QDir dir(m_path);
    if (!dir.exists()) {
        qCWarning(lcFileTracker) << "Directory does not exist:" << m_path;
        return result;
    }

    const auto fileEntries = dir.entryInfoList(QDir::Files);
    for (const auto &info : fileEntries) {
        if (isTrackedFile(info))
            result.append({info.fileName(), info.absoluteFilePath(), info.lastModified(), false});
    }

    const auto dirEntries = dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const auto &info : dirEntries)
        result.append({info.fileName(), info.absoluteFilePath(), info.lastModified(), true});

    return result;
}

std::optional<QString> FileTracker::askNewFolder(QWidget *parentWidget) const
{
    const QString folder = QFileDialog::getExistingDirectory(parentWidget, tr("Select Folder"));
    return folder.isEmpty() ? std::nullopt : std::make_optional(folder);
}

std::optional<QString> FileTracker::askNewFile(const QString &nameFilter, QWidget *parentWidget) const
{
    const QString file = QFileDialog::getSaveFileName(parentWidget, tr("Save File"), QString(), nameFilter);
    return file.isEmpty() ? std::nullopt : std::make_optional(file);
}

std::optional<QString> FileTracker::askFilePath(const QString &nameFilter, QWidget *parentWidget) const
{
    const QString file = QFileDialog::getOpenFileName(parentWidget, tr("Open File"), QString(), nameFilter);
    return file.isEmpty() ? std::nullopt : std::make_optional(file);
}

std::optional<FileTracker::TrackedFileData> FileTracker::createFolder(const QString &folderName) const
{
    if (folderName.isEmpty())
        return std::nullopt;

    QDir dir(m_path);
    if (dir.exists(folderName))
        return std::nullopt;

    if (!dir.mkpath(folderName))
        return std::nullopt;

    const QFileInfo info(dir.absoluteFilePath(folderName));
    return TrackedFileData{info.fileName(), info.absoluteFilePath(), info.lastModified(), true};
}

bool FileTracker::deleteFile(const QString &fullPath) const
{
    const QFileInfo info(fullPath);
    if (!info.exists())
        return false;

    if (info.isDir())
        return QDir(fullPath).removeRecursively();

    return QFile::remove(fullPath);
}

bool FileTracker::tryOpenFile(const QString &path) const
{
    const bool opened = QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    if (!opened)
        qCWarning(lcFileTracker) << "Error opening file:" << path;

    return opened;
}
