#include "FileService.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>

bool FileService::createFile(const QString &path, const QByteArray &content) const
{
    if (QFile::exists(path))
        return false;

    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        return false;

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;

    return file.write(content) == content.size();
}

std::optional<QByteArray> FileService::readFile(const QString &path) const
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return std::nullopt;

    return file.readAll();
}

bool FileService::updateFile(const QString &path, const QByteArray &content) const
{
    if (!QFile::exists(path))
        return false;

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;

    return file.write(content) == content.size();
}

bool FileService::deleteFile(const QString &path) const
{
    if (!QFile::exists(path))
        return true;

    return QFile::remove(path);
}

bool FileService::fileExists(const QString &path) const
{
    return QFile::exists(path);
}
