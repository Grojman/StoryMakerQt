#include "LegacyProjectImporter.h"

#include "../bookformat/BookFormatMigrator.h"

#include <quazip/JlCompress.h>

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QTemporaryDir>

LegacyProjectImporter::Result LegacyProjectImporter::import(const QString &legacyBkfPath,
                                                              const QString &destinationBkfPath) const
{
    Result result;
    const QString sourceName = QFileInfo(legacyBkfPath).fileName();

    if (!QFile::exists(legacyBkfPath)) {
        result.errorMessage = tr("The selected file does not exist.");
        return result;
    }
    if (QFile::exists(destinationBkfPath)) {
        result.errorMessage = tr("Could not create \"%1\" -- a file already exists there.")
                                  .arg(QFileInfo(destinationBkfPath).fileName());
        return result;
    }

    QTemporaryDir workDir;
    const QString contentDir = workDir.path() + QStringLiteral("/content");
    if (!workDir.isValid() || JlCompress::extractDir(legacyBkfPath, contentDir).isEmpty()) {
        result.errorMessage = tr("\"%1\" could not be opened -- it may not be a valid StoryMaker book.").arg(sourceName);
        return result;
    }

    if (BookFormat::detectVersion(contentDir) != BookFormatVersion::kLegacy) {
        result.errorMessage = tr("\"%1\" does not look like an old-format StoryMaker book (no metadata file).")
                                  .arg(sourceName);
        return result;
    }

    const BookFormatMigrator::Result migration = BookFormatMigrator::standard().migrate(contentDir);
    result.warnings = migration.warnings;
    if (!migration.success) {
        result.errorMessage = migration.errorMessage;
        return result;
    }

    // The old app's title is optional; the file name is the best stand-in.
    const QString bookJsonPath = contentDir + QStringLiteral("/book.json");
    QFile bookJsonFile(bookJsonPath);
    if (bookJsonFile.open(QIODevice::ReadOnly)) {
        QJsonObject bookJson = QJsonDocument::fromJson(bookJsonFile.readAll()).object();
        bookJsonFile.close();
        if (bookJson["title"].toString().trimmed().isEmpty()) {
            bookJson["title"] = QFileInfo(legacyBkfPath).completeBaseName();
            QSaveFile out(bookJsonPath);
            if (out.open(QIODevice::WriteOnly)) {
                out.write(QJsonDocument(bookJson).toJson(QJsonDocument::Indented));
                out.commit();
            }
        }
    }

    const QString tmpPath = destinationBkfPath + QStringLiteral(".tmp");
    QFile::remove(tmpPath);
    if (!JlCompress::compressDir(tmpPath, contentDir, true) || !QFile::rename(tmpPath, destinationBkfPath)) {
        QFile::remove(tmpPath);
        result.errorMessage = tr("The imported book could not be saved.");
        return result;
    }

    result.success = true;
    return result;
}
