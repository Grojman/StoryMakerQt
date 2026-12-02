#pragma once

#include <QByteArray>
#include <QString>

#include <optional>

// Generic CRUD over individual files on disk. It knows nothing about books,
// sessions, or JSON -- just bytes in and out of a path -- so it works the
// same way for a chapter's JSON file, a character portrait, or a book cover.
// Anything that needs to read or write a single file (BookFileService among
// others) goes through this instead of touching QFile directly.
class FileService
{
public:
    FileService() = default;

    // Writes `content` to a new file at `path`, creating any missing parent
    // directories along the way. Fails if a file already exists there.
    bool createFile(const QString &path, const QByteArray &content) const;

    // Reads the whole file at `path`. Returns nullopt if it doesn't exist or
    // can't be opened for reading.
    std::optional<QByteArray> readFile(const QString &path) const;

    // Overwrites the file at `path` with `content`. Fails if it doesn't
    // already exist -- use createFile() to make a new one.
    bool updateFile(const QString &path, const QByteArray &content) const;

    // Removes the file at `path`. Returns true if it no longer exists
    // afterwards, whether this call deleted it or it was already gone.
    bool deleteFile(const QString &path) const;

    bool fileExists(const QString &path) const;
};
