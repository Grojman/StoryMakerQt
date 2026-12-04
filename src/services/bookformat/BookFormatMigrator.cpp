#include "BookFormatMigrator.h"

#include "migrations/LegacyToJsonMigration.h"

#include <quazip/quazip.h>
#include <quazip/quazipfile.h>

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QSaveFile>

Q_LOGGING_CATEGORY(lcBookFormat, "storymaker.bookformat")

namespace {

const QString kBookJson = QStringLiteral("book.json");
const QString kLegacyMetadata = QStringLiteral("metadata");

// The version in a book.json's bytes: its "formatVersion", 1 when it has
// none (every book saved before the number was written), unknown when the
// file is not a JSON object or the number is not a whole number.
int versionFromBookJson(const QByteArray &bytes)
{
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        return BookFormatVersion::kUnknown;

    const QJsonValue value = doc.object().value(QLatin1String(BookFormatVersion::kBookJsonKey));
    if (value.isUndefined())
        return BookFormatVersion::kFirstJson;
    const double number = value.toDouble(-1.0);
    if (!value.isDouble() || number < BookFormatVersion::kFirstJson || number != static_cast<int>(number))
        return BookFormatVersion::kUnknown;
    return static_cast<int>(number);
}

bool copyDirectory(const QString &sourceDir, const QString &destinationDir)
{
    if (!QDir().mkpath(destinationDir))
        return false;
    const QDir source(sourceDir);
    QDirIterator it(sourceDir, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        const QFileInfo info = it.fileInfo();
        const QString target = destinationDir + QLatin1Char('/') + source.relativeFilePath(path);
        if (info.isDir() && !info.isSymLink()) {
            if (!QDir().mkpath(target))
                return false;
        } else if (!QFile::copy(path, target)) {
            return false;
        }
    }
    return true;
}

bool writeVersion(const QString &contentDir, int version)
{
    const QString path = contentDir + QLatin1Char('/') + kBookJson;
    QFile in(path);
    if (!in.open(QIODevice::ReadOnly))
        return false;
    QJsonObject json = QJsonDocument::fromJson(in.readAll()).object();
    in.close();

    json[QLatin1String(BookFormatVersion::kBookJsonKey)] = version;

    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly))
        return false;
    out.write(QJsonDocument(json).toJson(QJsonDocument::Indented));
    return out.commit();
}

}

int BookFormat::detectVersion(const QString &contentDir)
{
    const QDir dir(contentDir);
    QFile bookJson(dir.filePath(kBookJson));
    if (bookJson.open(QIODevice::ReadOnly))
        return versionFromBookJson(bookJson.readAll());
    if (QFileInfo(dir.filePath(kLegacyMetadata)).isFile())
        return BookFormatVersion::kLegacy;
    return BookFormatVersion::kUnknown;
}

int BookFormat::detectArchiveVersion(const QString &bkfPath)
{
    QuaZip zip(bkfPath);
    if (!zip.open(QuaZip::mdUnzip))
        return BookFormatVersion::kUnknown;

    if (zip.setCurrentFile(kBookJson)) {
        QuaZipFile file(&zip);
        if (!file.open(QIODevice::ReadOnly))
            return BookFormatVersion::kUnknown;
        return versionFromBookJson(file.readAll());
    }
    if (zip.setCurrentFile(kLegacyMetadata))
        return BookFormatVersion::kLegacy;
    return BookFormatVersion::kUnknown;
}

const BookFormatMigrator &BookFormatMigrator::standard()
{
    static const BookFormatMigrator migrator = [] {
        std::vector<std::unique_ptr<BookFormatMigration>> steps;
        // One line per format version, in order. Never edit a released
        // step: add the next one.
        steps.push_back(std::make_unique<LegacyToJsonMigration>()); // 0 -> 1
        return BookFormatMigrator(std::move(steps), BookFormatVersion::kCurrent);
    }();
    return migrator;
}

BookFormatMigrator::BookFormatMigrator(std::vector<std::unique_ptr<BookFormatMigration>> steps, int currentVersion)
    : m_steps(std::move(steps))
    , m_currentVersion(currentVersion)
{
}

const BookFormatMigration *BookFormatMigrator::stepFrom(int version) const
{
    for (const auto &step : m_steps) {
        if (step->fromVersion() == version)
            return step.get();
    }
    return nullptr;
}

bool BookFormatMigrator::canMigrateFrom(int version) const
{
    if (version < 0 || version > m_currentVersion)
        return false;
    for (int v = version; v < m_currentVersion; ++v) {
        if (!stepFrom(v))
            return false;
    }
    return true;
}

QStringList BookFormatMigrator::stepDescriptions(int version) const
{
    QStringList descriptions;
    for (int v = qMax(0, version); v < m_currentVersion; ++v) {
        if (const BookFormatMigration *step = stepFrom(v))
            descriptions.append(step->description());
    }
    return descriptions;
}

BookFormatMigrator::Result BookFormatMigrator::migrate(const QString &contentDir) const
{
    Result result;
    result.fromVersion = BookFormat::detectVersion(contentDir);
    result.toVersion = m_currentVersion;

    if (result.fromVersion == BookFormatVersion::kUnknown) {
        result.errorMessage = tr("This is not a StoryMaker book, or it is damaged.");
        return result;
    }
    if (result.fromVersion > m_currentVersion) {
        result.errorMessage = tr("This book was saved by a newer version of StoryMaker (book format %1); "
                                 "this version only reads up to format %2.")
                                  .arg(result.fromVersion)
                                  .arg(m_currentVersion);
        return result;
    }
    if (result.fromVersion == m_currentVersion) {
        result.success = true;
        return result;
    }
    if (!canMigrateFrom(result.fromVersion)) {
        result.errorMessage = tr("This version of StoryMaker cannot convert books in format %1.").arg(result.fromVersion);
        return result;
    }

    // Work on a copy next to the content directory: the original is only
    // replaced once every step has succeeded.
    const QString staging = contentDir + QStringLiteral(".migrating");
    const QString previous = contentDir + QStringLiteral(".previous");
    QDir(staging).removeRecursively();
    QDir(previous).removeRecursively();

    auto fail = [&](const QString &message) {
        QDir(staging).removeRecursively();
        result.errorMessage = message;
        return result;
    };

    if (!copyDirectory(contentDir, staging))
        return fail(tr("Could not make a working copy of the book to convert. Check that the disk is not full."));

    for (int version = result.fromVersion; version < m_currentVersion; ++version) {
        const BookFormatMigration *step = stepFrom(version);
        QString error;
        if (!step->migrate(staging, result.warnings, error)) {
            qCWarning(lcBookFormat) << "Migration from format" << version << "failed:" << error;
            return fail(error.isEmpty() ? tr("The book could not be converted from format %1.").arg(version) : error);
        }
        if (!writeVersion(staging, step->toVersion()))
            return fail(tr("The converted book could not be written. Check that the disk is not full."));
        qCInfo(lcBookFormat) << "Converted" << contentDir << "from format" << version << "to" << step->toVersion();
    }

    if (!QDir().rename(contentDir, previous))
        return fail(tr("The converted book could not replace the original working copy."));
    if (!QDir().rename(staging, contentDir)) {
        QDir().rename(previous, contentDir);
        return fail(tr("The converted book could not replace the original working copy."));
    }
    QDir(previous).removeRecursively();

    result.success = true;
    return result;
}
