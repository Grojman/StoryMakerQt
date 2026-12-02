#include "NotesScene.h"

#include "NoteItem.h"

#include <QGraphicsLineItem>
#include <QGraphicsSceneMouseEvent>
#include <QPen>

NotesScene::NotesScene(QObject *parent)
    : QGraphicsScene(parent)
{
}

ConnectorHandle *NotesScene::handleAt(const QPointF &scenePos) const
{
    return dynamic_cast<ConnectorHandle *>(itemAt(scenePos, QTransform()));
}

void NotesScene::mousePressEvent(QGraphicsSceneMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        if (ConnectorHandle *handle = handleAt(event->scenePos())) {
            m_activeHandle = handle;
            const QPointF start = handle->mapToScene(handle->rect().center());
            m_tempLine = addLine(QLineF(start, event->scenePos()), QPen(Qt::DashLine));
            m_tempLine->setZValue(2);
            event->accept();
            return;
        }
    }

    QGraphicsScene::mousePressEvent(event);
}

void NotesScene::mouseMoveEvent(QGraphicsSceneMouseEvent *event)
{
    if (m_activeHandle) {
        QLineF line = m_tempLine->line();
        line.setP2(event->scenePos());
        m_tempLine->setLine(line);
        event->accept();
        return;
    }

    QGraphicsScene::mouseMoveEvent(event);
}

void NotesScene::mouseReleaseEvent(QGraphicsSceneMouseEvent *event)
{
    if (m_activeHandle) {
        delete m_tempLine;
        m_tempLine = nullptr;

        if (ConnectorHandle *target = handleAt(event->scenePos())) {
            if (target->noteItem() != m_activeHandle->noteItem())
                emit connectionRequested(m_activeHandle, target);
        }

        m_activeHandle = nullptr;
        event->accept();
        return;
    }

    QGraphicsScene::mouseReleaseEvent(event);
}
