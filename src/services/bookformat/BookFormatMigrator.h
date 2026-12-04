#pragma once

#include "../../models/BookFormatVersion.h"

#include <QCoreApplication>
#include <QString>
#include <QStringList>

#include <memory>
#include <vector>

// Which layout version a book is in, read from the files themselves.
namespace BookFormat {

// For an extracted book (a session's content directory): the
// "formatVersion" in book.json (1 when it has none), kLegacy for the old
// Windows layout, kUnknown for anything else.
int detectVersion(const QString &contentDir);

// The same, read straight out of a .bkf file without extracting it.
int detectArchiveVersion(const QString &bkfPath);

}

// One step of the chain: upgrades an extracted book from fromVersion() to
// fromVersion() + 1, in place.
//
// A step works on the raw files only, never through the app's model
// classes (Book, Chapter...): those change as the app evolves, and a step
// written against them would silently start producing a different layout
// than the one it claims to. Each step is a frozen description of how
// version N becomes version N + 1, and is never edited once released.
//
// The step does not write the new version number; BookFormatMigrator does
// that after it succeeds.
class BookFormatMigration
{
public:
    virtual ~BookFormatMigration() = default;

    virtual int fromVersion() const = 0;
    int toVersion() const { return fromVersion() + 1; }

    // One sentence for the writer about what changes, shown before
    // converting.
    virtual QString description() const = 0;

    // False, with `error` set, if the book could not be converted. Notes
    // about data that could not be carried over exactly go in `warnings`.
    virtual bool migrate(const QString &contentDir, QStringList &warnings, QString &error) const = 0;
};

// Brings an extracted book up to the current layout by running every step
// between its version and the current one, in order.
//
// The steps run on a copy of the content directory, which replaces the
// original only once every step has succeeded: a failure, or the app dying
// halfway, leaves the book exactly as it was.
class BookFormatMigrator
{
    Q_DECLARE_TR_FUNCTIONS(BookFormatMigrator)

public:
    struct Result
    {
        bool success = false;
        int fromVersion = BookFormatVersion::kUnknown;
        int toVersion = BookFormatVersion::kUnknown;
        QStringList warnings;
        QString errorMessage;
    };

    // Every step this build knows, up to BookFormatVersion::kCurrent.
    static const BookFormatMigrator &standard();

    BookFormatMigrator(std::vector<std::unique_ptr<BookFormatMigration>> steps, int currentVersion);

    BookFormatMigrator(const BookFormatMigrator &) = delete;
    BookFormatMigrator &operator=(const BookFormatMigrator &) = delete;

    int currentVersion() const { return m_currentVersion; }

    // True if a book in `version` can be brought up to currentVersion():
    // there is a step for every version in between. True for
    // currentVersion() itself.
    bool canMigrateFrom(int version) const;

    // What each step from `version` up will do, in order.
    QStringList stepDescriptions(int version) const;

    // Converts the book in `contentDir`. Succeeds without changing
    // anything if it is already current; fails for an unknown layout or one
    // newer than currentVersion().
    Result migrate(const QString &contentDir) const;

private:
    const BookFormatMigration *stepFrom(int version) const;

    std::vector<std::unique_ptr<BookFormatMigration>> m_steps;
    int m_currentVersion = BookFormatVersion::kCurrent;
};
