#pragma once

// Version numbers of the on-disk book layout -- what is inside a .bkf.
//
// Not the app version (AppVersion.h): most releases do not change the
// layout, and the number only goes up when they do. Each version is
// reached from the previous one by a BookFormatMigration, so a book in any
// older layout can be opened (see BookFormatMigrator).
//
// To change the layout: bump kCurrentBookFormatVersion, write the
// migration from the previous version, and register it in
// BookFormatMigrator::standard(). See docs/ARCHITECTURE.md, "Book format
// versions".
namespace BookFormatVersion {

// Not a StoryMaker book, or not one any version can read.
constexpr int kUnknown = -1;

// The old .NET StoryMaker for Windows: a "metadata" file plus one
// pointer-table "chunk" file per data group, no book.json.
constexpr int kLegacy = 0;

// The first layout of this app: book.json, chapters/<id>.json, one JSON
// array per collection, images/ and workbench/. Books saved before the
// version number was written have no "formatVersion" in book.json and are
// this version.
constexpr int kFirstJson = 1;

// What this build writes.
constexpr int kCurrent = 1;

// Key of the version number in book.json.
constexpr const char *kBookJsonKey = "formatVersion";

}
