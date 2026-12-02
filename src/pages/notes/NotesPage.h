#pragma once

#include <QGraphicsView>
#include <QHash>
#include <QWidget>

class QResizeEvent;

class BookSession;
class Note;
class NoteItem;
class ConnectorHandle;
class ConnectionItem;
class NotesScene;

// QGraphicsView that tells NotesPage whenever its own size changes -- the
// one signal NotesPage needs to keep note positions proportional to the
// board's current size (see repositionAllNotes()).
class NotesGraphicsView : public QGraphicsView
{
    Q_OBJECT

public:
    using QGraphicsView::QGraphicsView;

signals:
    void resized();

protected:
    void resizeEvent(QResizeEvent *event) override;
};

// Notes tab: a freeform corkboard -- Book::notes() as colored, draggable,
// content-sized NoteItems on a NotesScene/NotesGraphicsView, connectable by
// lines via their ConnectorHandles (see ConnectionItem/NotesScene). A
// deliberate departure from the list+form split every other collection page
// (CharactersPage, LocationsPage, BookContentPage) uses -- notes are
// positioned, not listed, so the whole page *is* the canvas.
//
// Position is stored on Note as xFraction()/yFraction() (see Note.h) rather
// than pixels: repositionAllNotes() re-derives every note's actual on-screen
// position from its fraction times the view's *current* size, called once at
// startup and again on every NotesGraphicsView::resized -- so the layout's
// rough shape survives being opened at a different window size. Only
// position scales this way; a note's own size is raw pixels (Note::width()/
// height(), applied via NoteItem::setManualSize()) that default to exactly
// fitting its text and can be enlarged by dragging a NoteItem corner handle,
// but never scaled by the view.
class NotesPage : public QWidget
{
    Q_OBJECT

public:
    explicit NotesPage(BookSession &session, QWidget *parent = nullptr);

private slots:
    void onAddNoteClicked();
    void onConnectionRequested(ConnectorHandle *from, ConnectorHandle *to);
    void repositionAllNotes();

private:
    // Builds the NoteItem for an existing model Note (list, load-time or
    // onAddNoteClicked) and wires its signals back into the model. note is
    // used only synchronously here -- see findNoteById()'s own docs on why
    // nothing holds onto a Note& longer than one call.
    void createNoteItem(Note &note);
    // Builds the visual line only -- does not touch the model. Used both for
    // connections loaded from disk (already in the model) and for brand new
    // ones from onConnectionRequested (which adds the model side itself,
    // right after calling this).
    void createConnectionItem(ConnectorHandle *from, ConnectorHandle *to);
    void removeNote(int id);
    void removeConnection(ConnectionItem *connection);
    // Never cached past a single call -- Book::notes() is a QVector, so
    // adding/removing notes can reallocate and invalidate any pointer held
    // across such a call. Every slot re-resolves through this instead.
    Note *findNoteById(int id);

    BookSession &m_session;

    NotesGraphicsView *m_view = nullptr;
    NotesScene *m_scene = nullptr;

    QHash<int, NoteItem *> m_noteItems;
    QVector<ConnectionItem *> m_connections;
};
