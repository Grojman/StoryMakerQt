#include "WorkbenchStorage.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>

WorkbenchStorage::WorkbenchStorage(QString rootDir)
    : m_rootDir(std::move(rootDir))
{
}

void WorkbenchStorage::ensureRootExists() const
{
    QDir().mkpath(m_rootDir);
}

QVector<WorkbenchStorage::Entry> WorkbenchStorage::entries(const QString &dirPath) const
{
    QVector<Entry> result;

    const QDir dir(dirPath);
    const QFileInfoList infos = dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot,
                                                   QDir::DirsFirst | QDir::Name | QDir::IgnoreCase);
    for (const QFileInfo &info : infos) {
        if (info.isDir()) {
            result.append({ info.absoluteFilePath(), info.fileName(), true });
        } else if (info.fileName().endsWith(QLatin1String(kFileSuffix), Qt::CaseInsensitive)) {
            result.append({ info.absoluteFilePath(), info.completeBaseName(), false });
        }
        // Anything else (a stray non-.md file dropped into the folder by
        // hand, say) is simply not shown -- this page never created it and
        // has no title/content model for it.
    }

    return result;
}

QString WorkbenchStorage::uniqueTitle(const QString &parentDir, const QString &desiredTitle, bool isFolder) const
{
    const QString suffix = isFolder ? QString() : QLatin1String(kFileSuffix);
    const QDir dir(parentDir);

    QString candidate = desiredTitle;
    int attempt = 1;
    while (dir.exists(candidate + suffix))
        candidate = QStringLiteral("%1 (%2)").arg(desiredTitle).arg(++attempt);

    return candidate;
}

std::optional<WorkbenchStorage::Entry> WorkbenchStorage::createFile(const QString &parentDir, const QString &desiredTitle) const
{
    const QString title = uniqueTitle(parentDir, desiredTitle, false);
    const QString path = parentDir + QLatin1Char('/') + title + QLatin1String(kFileSuffix);

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return std::nullopt;
    file.close();

    return Entry{ path, title, false };
}

std::optional<WorkbenchStorage::Entry> WorkbenchStorage::createFolder(const QString &parentDir, const QString &desiredTitle) const
{
    const QString title = uniqueTitle(parentDir, desiredTitle, true);
    const QString path = parentDir + QLatin1Char('/') + title;

    if (!QDir().mkpath(path))
        return std::nullopt;

    return Entry{ path, title, true };
}

std::optional<QString> WorkbenchStorage::rename(const QString &path, const QString &newTitle) const
{
    const QFileInfo info(path);
    if (!info.exists())
        return std::nullopt;

    const bool isFolder = info.isDir();
    const QString currentTitle = isFolder ? info.fileName() : info.completeBaseName();
    if (newTitle == currentTitle)
        return path; // no-op, not a collision with itself

    const QString parentDir = info.absolutePath();
    const QString title = uniqueTitle(parentDir, newTitle, isFolder);
    const QString newPath = parentDir + QLatin1Char('/') + title + (isFolder ? QString() : QLatin1String(kFileSuffix));

    if (!QDir().rename(path, newPath))
        return std::nullopt;

    return newPath;
}

bool WorkbenchStorage::remove(const QString &path) const
{
    const QFileInfo info(path);
    if (info.isDir())
        return QDir(path).removeRecursively();
    return QFile::remove(path);
}

QString WorkbenchStorage::readContent(const QString &filePath) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    return stream.readAll();
}

bool WorkbenchStorage::writeContent(const QString &filePath, const QString &content) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate))
        return false;

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream << content;
    return true;
}
