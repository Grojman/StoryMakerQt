#pragma once

#include "../fileservice/FileService.h"

#include <QDateTime>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QVector>

#include <optional>

class QLockFile;

// A book file (.bkf) is a zip archive. This service owns every filesystem
// operation around that archive: creating one, deleting one, opening one
// into a private working copy, saving that working copy back out, and
// detecting/recovering working copies left behind by a previous run that
// never closed cleanly (e.g. the app was killed or the machine lost power).
//
// It only moves bytes and files around -- it knows nothing about chapters,
// characters, etc. Parsing/writing the JSON inside a session's content
// directory is a different layer's job.
//
// Opening a book does not touch the original file in place: it copies the
// archive and extracts that copy into a fresh, per-open "session" directory,
// so several *different* books can be open at once without stepping on each
// other. The same book cannot be opened twice at once -- by this process or
// another instance of the app -- openBook() holds an advisory QLockFile for
// as long as the session stays open, so two sessions never race to overwrite
// the same destination file. Closing a session deletes its directory and
// releases the lock.
class BookFileService
{
public:
    // A single open book: sessionId identifies it for the other calls below,
    // contentDir is where its extracted files live (chapters/, *.json, ...)
    // and is what the rest of the app should read/write while it is open.
    struct Session
    {
        QString sessionId;
        QString sourcePath;
        QString contentDir;
    };

    // A session directory left behind by a run that did not call closeBook()
    // on it -- found on disk, not currently tracked by this instance.
    struct UnclosedSession
    {
        QString sessionId;
        QString sourcePath;
        QDateTime openedAt;
    };

    // Name of the folder, relative to a book's content directory, that holds
    // every image the book owns -- a chapter's header image, the book cover,
    // a character portrait, a location photo, whatever. It is one shared
    // pool rather than one folder per element type; each element just keeps
    // a path into it (e.g. Character::imagePath()).
    static constexpr const char *kImagesDirName = "images";

    // Name of the folder, relative to a book's content directory, that holds
    // one JSON file per manuscript item (Book::items() -- Chapter and
    // Interstitial alike), named "<id>.json". Which concrete subclass a
    // file should be parsed as comes from book.json's own "items" array
    // (Book::ItemRef::type), not from anything in the file itself, so one
    // shared, untyped directory is enough -- see BookSession::load().
    static constexpr const char *kManuscriptDirName = "chapters";

    // Name of the folder, relative to a book's content directory, that
    // holds the writer's free-form scratch tree for the Workbench page --
    // unlike every other collection here, these are real nested folders and
    // real ".md" files on disk (see WorkbenchStorage), not one JSON blob, so
    // there is no matching kWorkbenchFileName/readCollection() pair -- the
    // filesystem itself is the format. createBook() only needs to make sure
    // this directory exists; everything under it is managed directly by
    // WorkbenchStorage.
    static constexpr const char *kWorkbenchDirName = "workbench";

    // Name of the file, relative to a book's content directory, holding
    // every Character as a single JSON array -- see Character.h's own doc
    // comment on why these share one file instead of one each like
    // kManuscriptDirName's items. Read/written via readCollection()/
    // writeCollection() below.
    static constexpr const char *kCharactersFileName = "characters.json";

    // Same idea as kCharactersFileName, for Location.
    static constexpr const char *kLocationsFileName = "locations.json";

    // Same idea as kCharactersFileName, for Note.
    static constexpr const char *kNotesFileName = "notes.json";

    // Same idea as kCharactersFileName, for ChronologyEvent.
    static constexpr const char *kChronologyFileName = "chronology.json";

    // Same idea as kCharactersFileName, for Subplot.
    static constexpr const char *kSubplotsFileName = "subplots.json";

    // Same idea as kCharactersFileName, for FieldTemplate (Character
    // flavor -- see Book::characterTemplates()).
    static constexpr const char *kCharacterTemplatesFileName = "charactertemplates.json";

    // Same idea, for FieldTemplate (Location flavor -- see
    // Book::locationTemplates()).
    static constexpr const char *kLocationTemplatesFileName = "locationtemplates.json";

    // Same idea as kCharactersFileName, for WordCountGoal.
    static constexpr const char *kWordCountGoalsFileName = "wordcountgoals.json";

    // Same idea as kCharactersFileName, for WordCountSample. Kept in its
    // own file rather than folded into kWordCountGoalsFileName -- goals are
    // a handful of author-edited settings, history is an ever-growing,
    // machine-written log; different shapes, different lifecycles.
    static constexpr const char *kWordCountHistoryFileName = "wordcounthistory.json";

    // Who currently holds the advisory lock on a book, if anyone -- read via
    // isLocked()/lockOwner() without needing to hold or even attempt the
    // lock. For a UI to say "already open by <appName> on <hostname>".
    struct LockOwner
    {
        qint64 pid = 0;
        QString hostname;
        QString appName;
    };

    BookFileService();
    ~BookFileService();

    // Creates a new, empty book at `path`. Fails if a file already exists there.
    bool createBook(const QString &path, const QString &title, const QString &author);

    // Deletes the book file at `path`. Fails if a session (this process's or
    // another instance's) currently holds it open. Does not touch any open
    // session otherwise.
    bool deleteBook(const QString &path);

    // Opens the book at `path`: copies it and extracts that copy into a new
    // session directory. Returns nullopt if `path` does not exist, is
    // already locked by another session (this process's or another
    // instance's -- see isLocked()), or the archive could not be extracted.
    std::optional<Session> openBook(const QString &path);

    // True if some session -- this process's or another instance of the
    // app's -- currently holds the lock for the book at `path`. openBook()
    // already enforces this; exposed separately so a caller can check and
    // warn *before* attempting to open.
    bool isLocked(const QString &path) const;

    // Details of whoever holds the lock on `path`, if anyone. nullopt if the
    // book is not currently locked (or has never been opened).
    std::optional<LockOwner> lockOwner(const QString &path) const;

    // Compresses the session's content directory and writes it out to
    // `destinationPath` (the original path for a normal save, a different
    // one for "save as"/export), replacing whatever is already there. Also
    // re-stamps book.json with the app's current version and book format
    // version (BookFormatVersion::kCurrent).
    bool saveBook(const QString &sessionId, const QString &destinationPath);

    // Deletes the session's temporary directory. This is what marks a
    // session as having been closed properly: findUnclosedSessions() only
    // ever sees session directories that were *not* removed this way.
    bool closeBook(const QString &sessionId);

    // Session directories that exist on disk, were not opened by this
    // BookFileService instance, were not cleanly closed, AND whose source
    // book is not currently locked by a still-running instance -- i.e. left
    // over from a previous run that did not shut down properly, as opposed
    // to one that is simply open right now in another process.
    QVector<UnclosedSession> findUnclosedSessions() const;

    // Takes over a session found by findUnclosedSessions() as if it had just
    // been opened by this instance, using its leftover content as-is instead
    // of re-extracting a fresh copy from sourcePath -- that leftover content
    // is presumed to hold edits newer than what was last saved. Returns
    // nullopt if the source book is (now) locked elsewhere.
    std::optional<Session> adoptUnclosedSession(const QString &unclosedSessionId);

    // Stops tracking a session and releases its lock WITHOUT deleting its
    // directory -- the opposite of closeBook(). For an adopted session that
    // then turned out to be unloadable: its files stay on disk, and it shows
    // up in findUnclosedSessions() again next time.
    void releaseSession(const QString &sessionId);

    // Where a session's files live on disk, for showing to the writer.
    QString sessionDirectory(const QString &sessionId) const { return sessionDirFor(sessionId); }

    // Throws away a session found by findUnclosedSessions() -- the writer
    // chose not to recover it. False if it is one of this instance's own
    // open sessions (use closeBook() for those).
    bool discardUnclosedSession(const QString &unclosedSessionId);

    // A dated copy of a book file, kept outside the writer's own folder.
    struct Backup
    {
        QString path;
        QDateTime takenAt;
        qint64 sizeBytes = 0;
    };

    // How many backups are kept per book before the oldest is dropped.
    static constexpr int kMaxBackupsPerBook = 15;

    // Copies the book at `path`, as it is on disk right now, into its backup
    // folder. openBook() does this on every open, so each working session
    // starts from a restorable copy of the book as it was before the session
    // touched it. A no-op if that exact version is already backed up.
    bool backupBook(const QString &path) const;

    // Existing backups of the book at `path`, newest first.
    QVector<Backup> backupsFor(const QString &path) const;

    // Folder holding the backups of the book at `path` (created on demand).
    QString backupDirFor(const QString &path) const;

    // Byte-level read/write/list over book.json and the per-item files
    // under kManuscriptDirName -- no knowledge of Book/BookItem, same
    // "just bytes" boundary as FileService, just JSON-shaped and aware of
    // this format's file-naming convention. BookSession is the layer that
    // knows what a Chapter or Interstitial actually is.
    std::optional<QJsonObject> readBookJson(const QString &contentDir) const;
    bool writeBookJson(const QString &contentDir, const QJsonObject &json) const;

    std::optional<QJsonObject> readManuscriptItem(const QString &contentDir, int id) const;
    bool writeManuscriptItem(const QString &contentDir, int id, const QJsonObject &json) const;
    bool deleteManuscriptItem(const QString &contentDir, int id) const;

    // Ids currently on disk under kManuscriptDirName -- lets a save step
    // find and delete files for items that no longer exist in memory.
    QVector<int> manuscriptItemIdsOnDisk(const QString &contentDir) const;

    // Byte-level read/write over a whole-collection JSON array file (e.g.
    // kCharactersFileName) -- same "just bytes" boundary as readBookJson()/
    // writeBookJson() above, just array- instead of object-shaped.
    // BookSession is the layer that knows what the entries actually are.
    std::optional<QJsonArray> readCollection(const QString &contentDir, const QString &fileName) const;
    bool writeCollection(const QString &contentDir, const QString &fileName, const QJsonArray &json) const;

private:
    QString sessionsRoot() const;
    QString sessionDirFor(const QString &sessionId) const;
    void writeSessionManifest(const QString &sessionDir, const QString &sessionId, const QString &sourcePath) const;

    // Where the advisory lock for a given book path lives -- centralized
    // under AppDataLocation rather than a sibling file next to the user's
    // .bkf, so locking never needs write access to the tracked folder and
    // never shows up in FileTracker's listing of it.
    QString lockFilePathFor(const QString &path) const;
    void releaseLock(const QString &sessionId);

    FileService m_files;
    QHash<QString, Session> m_activeSessions;
    QHash<QString, QLockFile *> m_locks;
};
