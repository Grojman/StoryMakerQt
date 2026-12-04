#pragma once

#include "../BookFormatMigrator.h"

// Format 0 -> 1: a book saved by the old .NET/WPF StoryMaker for Windows
// (see NewStoryMaker/StoryMaker in the repo root) becomes this app's first
// JSON layout.
//
// Both agree that a .bkf is a zip archive and nothing else -- everything
// inside it (a hand-rolled line-oriented metadata file plus one
// pointer-table "chunk" file per data group, versus book.json + one JSON
// file per item or collection) is completely different. There is no
// schema for the old format beyond its own source, so the field mapping
// was reverse-engineered from ProyectManager.cs, ChunkProcessor.cs,
// DataParser.cs and the per-page client/*.js files (the only place the
// per-group header field order is defined, since the C# side only ever
// treats it as an opaque object[]).
//
// What it writes is format 1 exactly as it was when this app first
// shipped, spelled out field by field here rather than produced by the
// current model classes -- see BookFormatMigration.
class LegacyToJsonMigration : public BookFormatMigration
{
    Q_DECLARE_TR_FUNCTIONS(LegacyToJsonMigration)

public:
    int fromVersion() const override { return 0; }
    QString description() const override;
    bool migrate(const QString &contentDir, QStringList &warnings, QString &error) const override;
};
