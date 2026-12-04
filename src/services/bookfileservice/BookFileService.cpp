#include "BookFileService.h"

#include "../../models/AppVersion.h"
#include "../../models/BookFormatVersion.h"
#include "../../models/Book.h"
#include "../logger/Logger.h"

#include <quazip/JlCompress.h>

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUuid>

#include <filesystem>
#include <memory>
#include <system_error>

namespace {

// One JSON file per group holding a simple collection (as opposed to
// chapters, which get one file each) -- see BookItem.h for why.
const QStringList &collectionFileNames()
{
    static const QStringList names = {
        QLatin1String(BookFileService::kCharactersFileName),
        QLatin1String(BookFileService::kLocationsFileName),
        QLatin1String(BookFileService::kNotesFileName),
        QStringLiteral("chronology.json"),
        QStringLiteral("subplots.json"),
        QLatin1String(BookFileService::kWordCountGoalsFileName),
        QLatin1String(BookFileService::kWordCountHistoryFileName),
        QLatin1String(BookFileService::kCharacterTemplatesFileName),
        QLatin1String(BookFileService::kLocationTemplatesFileName),
    };
    return names;
}

QByteArray toJsonBytes(const QJsonObject &json)
{
    return QJsonDocument(json).toJson(QJsonDocument::Indented);
}

std::optional<QJsonObject> parseJsonObject(const QByteArray &bytes)
{
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        return std::nullopt;

    return doc.object();
}

std::optional<QJsonArray> parseJsonArray(const QByteArray &bytes)
{
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &error);
    if (error.error != QJsonParseError::NoError || !doc.isArray())
        return std::nullopt;

    return doc.array();
}

// Compresses `sourceDir` into `destinationPath`, writing to a sibling
// temporary file first so a failed/interrupted write never destroys an
// existing, valid archive at `destinationPath`.
bool zipDirectory(const QString &sourceDir, const QString &destinationPath)
{
    const QString tmpPath = destinationPath + QStringLiteral(".tmp");
    QFile::remove(tmpPath);

    if (!JlCompress::compressDir(tmpPath, sourceDir, true)) {
        QFile::remove(tmpPath);
        return false;
    }

    // A single replace-in-place rename, not remove-then-rename: there is no
    // moment at which `destinationPath` does not hold a complete archive,
    // old or new, even if the process dies right here.
    std::error_code error;
    std::filesystem::rename(std::filesystem::path(tmpPath.toStdU16String()),
                            std::filesystem::path(destinationPath.toStdU16String()), error);
    if (error) {
        qCWarning(lcBookFileService) << "Could not move saved archive into place:" << destinationPath
                                     << QString::fromStdString(error.message());
        QFile::remove(tmpPath);
        return false;
    }
    return true;
}

bool extractZip(const QString &zipPath, const QString &destinationDir)
{
    QDir().mkpath(destinationDir);
    return !JlCompress::extractDir(zipPath, destinationDir).isEmpty();
}

} // namespace

BookFileService::BookFileService() = default;

BookFileService::~BookFileService()
{
    for (auto it = m_locks.constBegin(); it != m_locks.constEnd(); ++it) {
        it.value()->unlock();
        delete it.value();
    }
}

QString BookFileService::lockFilePathFor(const QString &path) const
{
    const QString canonical = QFileInfo(path).canonicalFilePath();
    const QString key = canonical.isEmpty() ? path : canonical;

    const QString root = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/locks");
    QDir().mkpath(root);

    const QString hash = QString::fromLatin1(
        QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha256).toHex());
    return root + QLatin1Char('/') + hash + QStringLiteral(".lock");
}

void BookFileService::releaseLock(const QString &sessionId)
{
    if (QLockFile *lock = m_locks.take(sessionId)) {
        lock->unlock();
        delete lock;
    }
}

bool BookFileService::isLocked(const QString &path) const
{
    QLockFile probe(lockFilePathFor(path));
    if (probe.tryLock(0)) {
        probe.unlock();
        return false;
    }
    return probe.error() == QLockFile::LockFailedError;
}

std::optional<BookFileService::LockOwner> BookFileService::lockOwner(const QString &path) const
{
    QLockFile probe(lockFilePathFor(path));
    LockOwner owner;
    if (!probe.getLockInfo(&owner.pid, &owner.hostname, &owner.appName))
        return std::nullopt;
    return owner;
}

QString BookFileService::sessionsRoot() const
{
    const QString root = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/sessions");
    QDir().mkpath(root);
    return root;
}

QString BookFileService::sessionDirFor(const QString &sessionId) const
{
    return sessionsRoot() + QLatin1Char('/') + sessionId;
}

void BookFileService::writeSessionManifest(const QString &sessionDir, const QString &sessionId,
                                            const QString &sourcePath) const
{
    QJsonObject manifest;
    manifest["sessionId"] = sessionId;
    manifest["sourcePath"] = sourcePath;
    manifest["openedAt"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    manifest["appVersion"] = currentAppVersion();

    // Dot-prefixed: not meant to be seen by the writer, just read back by us
    // to tell a properly-closed session (directory gone) from one that was
    // abandoned (directory, and this file, still there).
    m_files.createFile(sessionDir + QStringLiteral("/.session.json"), toJsonBytes(manifest));
}

bool BookFileService::createBook(const QString &path, const QString &title, const QString &author)
{
    if (QFile::exists(path))
        return false;

    QTemporaryDir staging;
    if (!staging.isValid())
        return false;

    const QString root = staging.path();

    Book book(title, author);
    if (!m_files.createFile(root + QStringLiteral("/book.json"), toJsonBytes(book.toJson())))
        return false;

    if (!QDir().mkpath(root + QStringLiteral("/chapters")))
        return false;
    // Shared image pool for the whole book -- chapter images, the cover,
    // character/location portraits all live here; see kImagesDirName.
    if (!QDir().mkpath(root + QLatin1Char('/') + kImagesDirName))
        return false;
    // See kWorkbenchDirName -- WorkbenchStorage manages everything under it
    // from here on, this just needs the directory to exist.
    if (!QDir().mkpath(root + QLatin1Char('/') + kWorkbenchDirName))
        return false;

    for (const QString &fileName : collectionFileNames()) {
        if (!m_files.createFile(root + QLatin1Char('/') + fileName, QByteArrayLiteral("[]")))
            return false;
    }

    return zipDirectory(root, path);
}

bool BookFileService::deleteBook(const QString &path)
{
    if (isLocked(path)) {
        qCWarning(lcBookFileService) << "Refusing to delete a book that is currently open:" << path;
        return false;
    }

    return QFile::remove(path);
}

std::optional<BookFileService::Session> BookFileService::openBook(const QString &path)
{
    if (!QFile::exists(path))
        return std::nullopt;

    auto lock = std::make_unique<QLockFile>(lockFilePathFor(path));
    if (!lock->tryLock(0)) {
        qCWarning(lcBookFileService) << "Book already open elsewhere:" << path;
        return std::nullopt;
    }

    const QString sessionId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString sessionDir = sessionDirFor(sessionId);
    if (!QDir().mkpath(sessionDir))
        return std::nullopt;

    const QString archiveCopy = sessionDir + QStringLiteral("/archive.bkf");
    if (!QFile::copy(path, archiveCopy)) {
        QDir(sessionDir).removeRecursively();
        return std::nullopt;
    }

    const QString contentDir = sessionDir + QStringLiteral("/content");
    if (!extractZip(archiveCopy, contentDir)) {
        QDir(sessionDir).removeRecursively();
        return std::nullopt;
    }

    writeSessionManifest(sessionDir, sessionId, path);
    backupBook(path);

    Session session{sessionId, path, contentDir};
    m_activeSessions.insert(sessionId, session);
    m_locks.insert(sessionId, lock.release());
    return session;
}

bool BookFileService::saveBook(const QString &sessionId, const QString &destinationPath)
{
    const auto it = m_activeSessions.constFind(sessionId);
    if (it == m_activeSessions.constEnd())
        return false;

    const QString &contentDir = it->contentDir;

    const QString bookJsonPath = contentDir + QStringLiteral("/book.json");

    QJsonObject bookJson;
    if (const auto bytes = m_files.readFile(bookJsonPath)) {
        if (const auto parsed = parseJsonObject(*bytes))
            bookJson = *parsed;
    }
    bookJson["appVersion"] = currentAppVersion();
    bookJson[QLatin1String(BookFormatVersion::kBookJsonKey)] = BookFormatVersion::kCurrent;

    const QByteArray updatedBytes = toJsonBytes(bookJson);
    if (m_files.fileExists(bookJsonPath))
        m_files.updateFile(bookJsonPath, updatedBytes);
    else
        m_files.createFile(bookJsonPath, updatedBytes);

    return zipDirectory(contentDir, destinationPath);
}

std::optional<QJsonObject> BookFileService::readBookJson(const QString &contentDir) const
{
    const auto bytes = m_files.readFile(contentDir + QStringLiteral("/book.json"));
    if (!bytes)
        return std::nullopt;
    return parseJsonObject(*bytes);
}

bool BookFileService::writeBookJson(const QString &contentDir, const QJsonObject &json) const
{
    const QString path = contentDir + QStringLiteral("/book.json");
    const QByteArray bytes = toJsonBytes(json);
    return m_files.fileExists(path) ? m_files.updateFile(path, bytes) : m_files.createFile(path, bytes);
}

std::optional<QJsonArray> BookFileService::readCollection(const QString &contentDir, const QString &fileName) const
{
    const auto bytes = m_files.readFile(contentDir + QLatin1Char('/') + fileName);
    if (!bytes)
        return std::nullopt;
    return parseJsonArray(*bytes);
}

bool BookFileService::writeCollection(const QString &contentDir, const QString &fileName, const QJsonArray &json) const
{
    const QString path = contentDir + QLatin1Char('/') + fileName;
    const QByteArray bytes = QJsonDocument(json).toJson(QJsonDocument::Indented);
    return m_files.fileExists(path) ? m_files.updateFile(path, bytes) : m_files.createFile(path, bytes);
}

namespace {
QString manuscriptItemPath(const QString &contentDir, int id)
{
    return contentDir + QLatin1Char('/') + BookFileService::kManuscriptDirName
        + QLatin1Char('/') + QString::number(id) + QStringLiteral(".json");
}
}

std::optional<QJsonObject> BookFileService::readManuscriptItem(const QString &contentDir, int id) const
{
    const auto bytes = m_files.readFile(manuscriptItemPath(contentDir, id));
    if (!bytes)
        return std::nullopt;
    return parseJsonObject(*bytes);
}

bool BookFileService::writeManuscriptItem(const QString &contentDir, int id, const QJsonObject &json) const
{
    const QString path = manuscriptItemPath(contentDir, id);
    const QByteArray bytes = toJsonBytes(json);
    return m_files.fileExists(path) ? m_files.updateFile(path, bytes) : m_files.createFile(path, bytes);
}

bool BookFileService::deleteManuscriptItem(const QString &contentDir, int id) const
{
    return m_files.deleteFile(manuscriptItemPath(contentDir, id));
}

QVector<int> BookFileService::manuscriptItemIdsOnDisk(const QString &contentDir) const
{
    QVector<int> ids;
    const QDir dir(contentDir + QLatin1Char('/') + kManuscriptDirName);
    for (const QFileInfo &info : dir.entryInfoList({QStringLiteral("*.json")}, QDir::Files)) {
        bool ok = false;
        const int id = info.completeBaseName().toInt(&ok);
        if (ok)
            ids.append(id);
    }
    return ids;
}

bool BookFileService::closeBook(const QString &sessionId)
{
    const auto it = m_activeSessions.constFind(sessionId);
    if (it == m_activeSessions.constEnd())
        return false;

    const bool removed = QDir(sessionDirFor(sessionId)).removeRecursively();
    m_activeSessions.remove(sessionId);
    releaseLock(sessionId);
    return removed;
}

QString BookFileService::backupDirFor(const QString &path) const
{
    const QString canonical = QFileInfo(path).canonicalFilePath();
    const QString key = canonical.isEmpty() ? path : canonical;
    const QString hash = QString::fromLatin1(
        QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha256).toHex().left(12));

    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/backups/") + QFileInfo(path).completeBaseName() + QLatin1Char('-') + hash;
    QDir().mkpath(dir);
    return dir;
}

bool BookFileService::backupBook(const QString &path) const
{
    const QFileInfo source(path);
    if (!source.exists())
        return false;

    const QDir dir(backupDirFor(path));

    // Named after the book's own last-modified time, so opening a book that
    // has not changed since its last backup does not pile up identical copies.
    const QString name = source.lastModified().toString(QStringLiteral("yyyyMMdd-HHmmss")) + QStringLiteral(".bkf");
    if (!dir.exists(name) && !QFile::copy(path, dir.filePath(name))) {
        qCWarning(lcBookFileService) << "Could not write backup of" << path << "to" << dir.filePath(name);
        return false;
    }

    // Names sort chronologically -- drop the oldest beyond kMaxBackupsPerBook.
    QStringList backups = dir.entryList({QStringLiteral("*.bkf")}, QDir::Files, QDir::Name);
    while (backups.size() > kMaxBackupsPerBook)
        QFile::remove(dir.filePath(backups.takeFirst()));
    return true;
}

QVector<BookFileService::Backup> BookFileService::backupsFor(const QString &path) const
{
    QVector<Backup> result;
    const QDir dir(backupDirFor(path));
    const QFileInfoList files = dir.entryInfoList({QStringLiteral("*.bkf")}, QDir::Files, QDir::Name | QDir::Reversed);
    for (const QFileInfo &info : files) {
        Backup backup;
        backup.path = info.absoluteFilePath();
        backup.takenAt = QDateTime::fromString(info.completeBaseName(), QStringLiteral("yyyyMMdd-HHmmss"));
        backup.sizeBytes = info.size();
        result.append(backup);
    }
    return result;
}

void BookFileService::releaseSession(const QString &sessionId)
{
    m_activeSessions.remove(sessionId);
    releaseLock(sessionId);
}

bool BookFileService::discardUnclosedSession(const QString &unclosedSessionId)
{
    if (unclosedSessionId.isEmpty() || m_activeSessions.contains(unclosedSessionId))
        return false;
    return QDir(sessionDirFor(unclosedSessionId)).removeRecursively();
}

QVector<BookFileService::UnclosedSession> BookFileService::findUnclosedSessions() const
{
    QVector<UnclosedSession> result;

    const QDir root(sessionsRoot());
    for (const QString &sessionId : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (m_activeSessions.contains(sessionId))
            continue;

        const QString manifestPath = root.filePath(sessionId) + QStringLiteral("/.session.json");
        const auto bytes = m_files.readFile(manifestPath);
        if (!bytes)
            continue;

        const auto manifest = parseJsonObject(*bytes);
        if (!manifest)
            continue;

        const QString sourcePath = manifest->value("sourcePath").toString();
        if (isLocked(sourcePath))
            continue; // still owned by a live process elsewhere -- not abandoned

        UnclosedSession unclosed;
        unclosed.sessionId = sessionId;
        unclosed.sourcePath = sourcePath;
        unclosed.openedAt = QDateTime::fromString(manifest->value("openedAt").toString(), Qt::ISODate);
        result.append(unclosed);
    }

    return result;
}

std::optional<BookFileService::Session> BookFileService::adoptUnclosedSession(const QString &unclosedSessionId)
{
    const QString sessionDir = sessionDirFor(unclosedSessionId);
    const auto bytes = m_files.readFile(sessionDir + QStringLiteral("/.session.json"));
    if (!bytes)
        return std::nullopt;

    const auto manifest = parseJsonObject(*bytes);
    if (!manifest)
        return std::nullopt;

    const QString contentDir = sessionDir + QStringLiteral("/content");
    if (!QFileInfo::exists(contentDir))
        return std::nullopt;

    const QString sourcePath = manifest->value("sourcePath").toString();

    auto lock = std::make_unique<QLockFile>(lockFilePathFor(sourcePath));
    if (!lock->tryLock(0)) {
        qCWarning(lcBookFileService) << "Cannot adopt session, book locked elsewhere:" << sourcePath;
        return std::nullopt;
    }

    Session session{unclosedSessionId, sourcePath, contentDir};
    m_activeSessions.insert(unclosedSessionId, session);
    m_locks.insert(unclosedSessionId, lock.release());
    return session;
}
