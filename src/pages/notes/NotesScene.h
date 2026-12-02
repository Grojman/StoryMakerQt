#pragma once

#include <QGraphicsScene>

class QGraphicsLineItem;
class ConnectorHandle;

// Owns the connector-to-connector drag-to-connect interaction: pressing on a
// ConnectorHandle draws a dashed line following the cursor instead of
// starting the usual item drag, and releasing over a *different* note's
// handle emits connectionRequested() for NotesPage to turn into a real
// ConnectionItem plus a Note::Connection. Any press that isn't on a handle
// falls through to normal QGraphicsScene handling, which is what lets
// NoteItem's own ItemIsMovable dragging keep working everywhere else.
class NotesScene : public QGraphicsScene
{
    Q_OBJECT

public:
    explicit NotesScene(QObject *parent = nullptr);

signals:
    void connectionRequested(ConnectorHandle *from, ConnectorHandle *to);

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;

private:
    ConnectorHandle *handleAt(const QPointF &scenePos) const;

    ConnectorHandle *m_activeHandle = nullptr;
    QGraphicsLineItem *m_tempLine = nullptr;
};
