#include "NotesPage.h"

#include "ConnectionItem.h"
#include "NoteItem.h"
#include "NotesScene.h"
#include "../../models/items/Note.h"
#include "../../services/booksession/BookSession.h"

#include <QColorDialog>
#include <QHBoxLayout>
#include <QIcon>
#include <QPainter>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

void NotesGraphicsView::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    emit resized();
}

NotesPage::NotesPage(BookSession &session, QWidget *parent)
    : QWidget(parent)
    , m_session(session)
{
    auto *addButton = new QToolButton;
    addButton->setIcon(QIcon(QStringLiteral(":/icons/add.svg")));
    addButton->setToolTip(tr("Add Note"));

    auto *toolbarLayout = new QHBoxLayout;
    toolbarLayout->addStretch();
    toolbarLayout->addWidget(addButton);

    m_scene = new NotesScene(this);

    m_view = new NotesGraphicsView;
    m_view->setScene(m_scene);
    m_view->setRenderHint(QPainter::Antialiasing);
    m_view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_view->setDragMode(QGraphicsView::NoDrag);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->addLayout(toolbarLayout);
    mainLayout->addWidget(m_view, 1);

    connect(addButton, &QToolButton::clicked, this, &NotesPage::onAddNoteClicked);
    connect(m_scene, &NotesScene::connectionRequested, this, &NotesPage::onConnectionRequested);
    connect(m_view, &NotesGraphicsView::resized, this, &NotesPage::repositionAllNotes);

    for (Note &note : m_session.book().notes())
        createNoteItem(note);

    for (const Note &note : m_session.book().notes()) {
        NoteItem *fromItem = m_noteItems.value(note.id());
        if (!fromItem)
            continue;

        for (const Connection &connection : note.connections()) {
            NoteItem *toItem = m_noteItems.value(connection.value().targetId());
            if (!toItem)
                continue;

            ConnectorHandle *fromHandle = fromItem->handleForSide(connection.key());
            ConnectorHandle *toHandle = toItem->handleForSide(connection.value().connector());
            if (fromHandle && toHandle)
                createConnectionItem(fromHandle, toHandle);
        }
    }
}

Note *NotesPage::findNoteById(int id)
{
    QVector<Note> &notes = m_session.book().notes();
    for (Note &note : notes) {
        if (note.id() == id)
            return &note;
    }
    return nullptr;
}

void NotesPage::createNoteItem(Note &note)
{
    auto *item = new NoteItem(note.id());
    item->setColor(note.color());
    item->setText(note.name());
    m_scene->addItem(item);

    const QSizeF viewportSize = m_view->viewport()->size();
    item->setPos(note.xFraction() * viewportSize.width(), note.yFraction() * viewportSize.height());
    if (note.width() > 0 && note.height() > 0)
        item->setManualSize(note.width(), note.height());

    const int id = note.id();

    connect(item, &NoteItem::moved, this, [this, id] {
        NoteItem *noteItem = m_noteItems.value(id);
        Note *n = findNoteById(id);
        if (!noteItem || !n)
            return;

        const QSizeF vp = m_view->viewport()->size();
        if (vp.width() > 0)
            n->setXFraction(noteItem->pos().x() / vp.width());
        if (vp.height() > 0)
            n->setYFraction(noteItem->pos().y() / vp.height());
        m_session.markDirty();
    });

    connect(item, &NoteItem::resized, this, [this, id] {
        NoteItem *noteItem = m_noteItems.value(id);
        Note *n = findNoteById(id);
        if (!noteItem || !n)
            return;

        n->setWidth(noteItem->manualWidth());
        n->setHeight(noteItem->manualHeight());
        m_session.markDirty();
    });

    connect(item, &NoteItem::textChanged, this, [this, id] {
        NoteItem *noteItem = m_noteItems.value(id);
        Note *n = findNoteById(id);
        if (!noteItem || !n)
            return;
        n->setName(noteItem->text());
        m_session.markDirty();
    });

    connect(item, &NoteItem::colorChangeRequested, this, [this, id] {
        NoteItem *noteItem = m_noteItems.value(id);
        Note *n = findNoteById(id);
        if (!noteItem || !n)
            return;

        const QColor chosen = QColorDialog::getColor(noteItem->color(), this, tr("Choose Note Color"));
        if (!chosen.isValid())
            return;

        n->setColor(chosen.name());
        noteItem->setColor(chosen.name());
        m_session.markDirty();
    });

    connect(item, &NoteItem::deleteRequested, this, [this, id] {
        removeNote(id);
    });

    m_noteItems.insert(note.id(), item);
}

void NotesPage::createConnectionItem(ConnectorHandle *from, ConnectorHandle *to)
{
    auto *connection = new ConnectionItem(from, to);
    m_scene->addItem(connection);
    connect(connection, &ConnectionItem::deleteRequested, this, &NotesPage::removeConnection);
    m_connections.append(connection);
}

void NotesPage::onAddNoteClicked()
{
    const int id = m_session.allocateNoteId();

    Note note(id, QString());
    note.setColor(QStringLiteral("#FFF59D"));
    // A little cascade so repeated clicks don't stack notes exactly on top
    // of one another.
    const double offset = 0.03 * static_cast<double>(m_noteItems.size() % 6);
    note.setXFraction(0.45 + offset);
    note.setYFraction(0.4 + offset);

    m_session.book().notes().append(note);
    createNoteItem(m_session.book().notes().last());
    m_session.markDirty();
}

void NotesPage::onConnectionRequested(ConnectorHandle *from, ConnectorHandle *to)
{
    if (!from || !to || from->noteItem() == to->noteItem())
        return;

    createConnectionItem(from, to);

    Note *fromNote = findNoteById(from->noteItem()->noteId());
    if (!fromNote)
        return;

    QVector<Connection> connections = fromNote->connections();
    connections.append(Connection(from->side(), ConnectionInfo(to->side(), to->noteItem()->noteId())));
    fromNote->setConnections(connections);
    m_session.markDirty();
}

void NotesPage::removeConnection(ConnectionItem *connection)
{
    NoteItem *fromNoteItem = connection->fromHandle()->noteItem();
    const QString fromSide = connection->fromHandle()->side();
    const QString toSide = connection->toHandle()->side();
    const int toId = connection->toHandle()->noteItem()->noteId();

    if (Note *fromNote = findNoteById(fromNoteItem->noteId())) {
        QVector<Connection> remaining = fromNote->connections();
        const auto it = std::find_if(remaining.begin(), remaining.end(), [&](const Connection &c) {
            return c.key() == fromSide && c.value().connector() == toSide && c.value().targetId() == toId;
        });
        if (it != remaining.end()) {
            remaining.erase(it);
            fromNote->setConnections(remaining);
        }
    }

    m_connections.removeOne(connection);
    m_scene->removeItem(connection);
    delete connection;

    m_session.markDirty();
}

void NotesPage::removeNote(int id)
{
    NoteItem *item = m_noteItems.value(id);
    if (!item)
        return;

    QVector<ConnectionItem *> toRemove;
    for (ConnectionItem *connection : std::as_const(m_connections)) {
        if (connection->fromHandle()->noteItem() == item || connection->toHandle()->noteItem() == item)
            toRemove.append(connection);
    }
    for (ConnectionItem *connection : std::as_const(toRemove))
        removeConnection(connection);

    // Purge dangling references to this note from every other note's own
    // connections list -- it may have started a line ending here.
    for (Note &other : m_session.book().notes()) {
        if (other.id() == id)
            continue;

        QVector<Connection> remaining = other.connections();
        const qsizetype before = remaining.size();
        remaining.erase(std::remove_if(remaining.begin(), remaining.end(),
                                        [id](const Connection &c) { return c.value().targetId() == id; }),
                        remaining.end());
        if (remaining.size() != before)
            other.setConnections(remaining);
    }

    auto &notes = m_session.book().notes();
    notes.erase(std::remove_if(notes.begin(), notes.end(),
                                [id](const Note &n) { return n.id() == id; }),
                notes.end());

    m_noteItems.remove(id);
    m_scene->removeItem(item);
    delete item;

    m_session.markDirty();
}

void NotesPage::repositionAllNotes()
{
    const QSizeF vp = m_view->viewport()->size();
    if (vp.width() <= 0 || vp.height() <= 0)
        return;

    m_scene->setSceneRect(0, 0, vp.width(), vp.height());

    for (const Note &note : m_session.book().notes()) {
        if (NoteItem *item = m_noteItems.value(note.id()))
            item->setPos(note.xFraction() * vp.width(), note.yFraction() * vp.height());
    }
}
