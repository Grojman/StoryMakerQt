#pragma once

#include <QGraphicsLineItem>
#include <QObject>

class ConnectorHandle;

// A line between two notes' ConnectorHandles -- created by NotesScene once a
// connector-to-connector drag completes. QObject+QGraphicsLineItem for the
// same reason as NoteItem: it needs to react to signals (each endpoint
// note's geometryChanged) without polling.
class ConnectionItem : public QObject, public QGraphicsLineItem
{
    Q_OBJECT

public:
    ConnectionItem(ConnectorHandle *from, ConnectorHandle *to);

    ConnectorHandle *fromHandle() const { return m_from; }
    ConnectorHandle *toHandle() const { return m_to; }

signals:
    void deleteRequested(ConnectionItem *self);

public slots:
    // Recomputes both endpoints from the handles' current scene positions --
    // connected to both notes' geometryChanged so the line follows either
    // end while its note is dragged or resized by a text edit.
    void updatePosition();

protected:
    void contextMenuEvent(QGraphicsSceneContextMenuEvent *event) override;
    void hoverEnterEvent(QGraphicsSceneHoverEvent *event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent *event) override;

private:
    ConnectorHandle *m_from;
    ConnectorHandle *m_to;
};
