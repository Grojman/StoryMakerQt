#pragma once

#include <QCoreApplication>
#include <QString>
#include <QStringList>

class BookFileService;

// Converts a book saved by the old .NET/WPF/WebView2 StoryMaker app (see
// NewStoryMaker/StoryMaker in the repo root) into a new-format .bkf this app
// can open. Both apps agree that a .bkf is a zip archive and nothing else --
// everything inside it (a hand-rolled line-oriented metadata file plus one
// pointer-table "chunk" file per data group, versus this app's book.json +
// one JSON file/collection) is completely different. There is no schema for
// the old format beyond its own source, so the field mapping implemented in
// the .cpp was reverse-engineered directly from ProyectManager.cs/
// ChunkProcessor.cs/DataParser.cs and the per-page client/*.js files (the
// only place the actual per-group header field order is defined, since the
// C# side only ever treats it as an opaque object[]).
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
        // filesystem path, or note positions that are only approximate (see
        // the .cpp for why). Shown alongside a *successful* import, not
        // treated as a failure.
        QStringList warnings;
    };

    // Reads the old-format book at legacyBkfPath and writes a new-format
    // book to destinationBkfPath via bookFileService. destinationBkfPath
    // must not already exist -- same contract as
    // BookFileService::createBook(), which this uses internally to lay out
    // the new archive before populating it.
    Result import(const QString &legacyBkfPath, const QString &destinationBkfPath,
                  BookFileService &bookFileService) const;
};
