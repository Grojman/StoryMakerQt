#pragma once

#include "../bookfileservice/BookFileService.h"
#include "../booksettings/BookSettings.h"
#include "../../models/Book.h"

#include <QHash>
#include <QObject>

#include <memory>

// The type-aware layer between an opened BookFileService::Session (bytes on
// disk) and the in-memory Book the UI edits. BookFileService knows nothing
// about Chapter/Interstitial; this class does the dispatch load() needs
// (Book::ItemRef::type -> which fromJson() to call) and is what the UI talks
// to for the "everything is pending until Save" model: every mutation the
// UI makes goes through markDirty(), and nothing reaches disk until save().
class BookSession : public QObject
{
    Q_OBJECT

public:
    // Loads book.json plus every manuscript item it lists, in reading
    // order. Returns nullptr if book.json is missing or unparsable --
    // fileSession itself is assumed already open/valid (BookFileService's
    // job, not this class's).
    static std::unique_ptr<BookSession> load(BookFileService &fileService,
                                              const BookFileService::Session &fileSession);

    Book &book() { return m_book; }
    const Book &book() const { return m_book; }

    const BookFileService::Session &fileSession() const { return m_fileSession; }

    // Where the dated backups of this book's file are kept.
    QString backupDirectory() const { return m_fileService.backupDirFor(m_fileSession.sourcePath); }

    // Per-book export/measurement settings (settings.ini inside this
    // session's content dir) -- see BookSettings.
    BookSettings &settings() { return m_settings; }

    bool isDirty() const { return m_dirty; }
    // Marks pending changes present. Idempotent as far as dirtyChanged goes
    // (only emitted on the false -> true edge, so callers can call this
    // after every mutation without worrying about signal spam) but changed()
    // fires every single call -- see that signal's own doc comment.
    void markDirty();

    // Writes book.json and every current item's file, deletes any manuscript
    // file for an id no longer present in book().items(), then re-zips via
    // BookFileService::saveBook(). Clears the dirty flag on success only.
    bool save();

    // 1 + the highest id currently in book().items(), 0 if empty -- no
    // persisted counter, ids only need to be unique among live items.
    int allocateItemId() const;

    // Same idea as allocateItemId(), scoped to book().characters() instead
    // -- a Character's id lives in the same namespace as no other
    // collection, so it needs its own counter rather than sharing items()'s.
    int allocateCharacterId() const;

    // Same idea, scoped to book().locations().
    int allocateLocationId() const;

    // Same idea, scoped to book().notes().
    int allocateNoteId() const;

    // Same idea, scoped to book().chronology().
    int allocateChronologyId() const;

    // Same idea, scoped to book().subplots().
    int allocateSubplotId() const;

    // Same idea, scoped to book().wordCountGoals().
    int allocateWordCountGoalId() const;

    // Same idea, scoped to book().characterTemplates().
    int allocateCharacterTemplateId() const;

    // Same idea, scoped to book().locationTemplates().
    int allocateLocationTemplateId() const;

    // Sums every Book::items() entry's current BookItem::reviewContent()
    // length and either updates today's Book::wordCountHistory() entry (if
    // one already exists -- e.g. a second edit later the same day) or
    // appends a new one. Called after every chapter/interstitial content
    // edit (see BookContentPage::onEditorTextChanged()) and once at the end
    // of load() -- the load()-time call is what keeps a day the book was
    // merely opened, but never edited, correctly recorded as "0 written"
    // instead of silently missing (see WordCountSample's own doc comment on
    // why a missing day is otherwise indistinguishable from one where
    // nothing happened). Does not call markDirty() itself: the edit-path
    // caller already does, and the load()-time call deliberately does not
    // -- see the .cpp for why that is safe.
    void recordWordCountSample();

    // Real word count (see TextStats) of one manuscript item / of the whole
    // manuscript. Cached per item and recounted only when that item's
    // content has actually changed, so this is cheap to call on every
    // keystroke. 0 for an id that is not in book().items().
    int wordCountOf(int itemId);
    int totalWordCount();

    // Releases the underlying BookFileService session (deletes its temp
    // dir, releases the file lock). Does not save -- callers decide that
    // first, same as MainWindow::closeEvent's save/discard/cancel prompt.
    void close();

signals:
    void dirtyChanged(bool dirty);
    // Fired at the end of every markDirty() call, unlike dirtyChanged()
    // (edge-triggered, silent once already dirty) -- see
    // BookWorkspace's autosave timer, the one listener that actually needs
    // "an edit just happened" on every keystroke rather than just the
    // clean-to-dirty transition, so it can debounce a save to some time
    // after the *last* edit rather than the first.
    void changed();

private:
    BookSession(BookFileService &fileService, BookFileService::Session fileSession, Book book);

    BookFileService &m_fileService;
    BookFileService::Session m_fileSession;
    BookSettings m_settings;
    Book m_book;
    bool m_dirty = false;

    struct CachedWordCount
    {
        QString content; // implicitly shared with the item's own copy -- no extra memory until it changes
        int words = 0;
    };
    QHash<int, CachedWordCount> m_wordCountCache;
};
