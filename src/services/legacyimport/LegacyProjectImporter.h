#pragma once

#include <QCoreApplication>
#include <QString>
#include <QStringList>

// "Import a book from the old StoryMaker": writes a converted *copy* of a
// book saved by the old .NET/WPF StoryMaker for Windows, leaving the
// original file untouched.
//
// Opening an old book directly converts it too (see BookFormatMigrator,
// which MainWindow runs on every book it opens); this is for writers who
// want to keep the old file usable by the old app. Both go through the
// same conversion, LegacyToJsonMigration.
class LegacyProjectImporter
{
    Q_DECLARE_TR_FUNCTIONS(LegacyProjectImporter)

public:
    struct Result
    {
        bool success = false;

        // Set (and meant for a user-facing dialog) iff !success.
        QString errorMessage;

        // Non-fatal notes about data that could not be carried over exactly
        // -- e.g. a cover image that no longer exists at its original
        // filesystem path, or note positions that are only approximate.
        // Shown alongside a *successful* import, not treated as a failure.
        QStringList warnings;
    };

    // Reads the old-format book at legacyBkfPath and writes the converted
    // book to destinationBkfPath, which must not already exist.
    Result import(const QString &legacyBkfPath, const QString &destinationBkfPath) const;
};
