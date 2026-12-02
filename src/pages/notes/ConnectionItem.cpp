#include "ConnectionItem.h"

#include "NoteItem.h"

#include <QGraphicsSceneContextMenuEvent>
#include <QGraphicsSceneHoverEvent>
#include <QMenu>
#include <QPen>

ConnectionItem::ConnectionItem(ConnectorHandle *from, ConnectorHandle *to)
    : m_from(from)
    , m_to(to)
{
    setAcceptHoverEvents(true);
    setZValue(-1); // stay behind every note

    QPen pen(QColor(200, 200, 200));
    pen.setWidth(3);
    setPen(pen);

    connect(m_from->noteItem(), &NoteItem::geometryChanged, this, &ConnectionItem::updatePosition);
    if (m_to->noteItem() != m_from->noteItem())
        connect(m_to->noteItem(), &NoteItem::geometryChanged, this, &ConnectionItem::updatePosition);

    updatePosition();
}

void ConnectionItem::updatePosition()
{
    const QPointF a = m_from->mapToScene(m_from->rect().center());
    const QPointF b = m_to->mapToScene(m_to->rect().center());
    setLine(QLineF(a, b));
}

void ConnectionItem::hoverEnterEvent(QGraphicsSceneHoverEvent *event)
{
    QPen p = pen();
    p.setWidth(5);
    setPen(p);
    QGraphicsLineItem::hoverEnterEvent(event);
}

void ConnectionItem::hoverLeaveEvent(QGraphicsSceneHoverEvent *event)
{
    QPen p = pen();
    p.setWidth(3);
    setPen(p);
    QGraphicsLineItem::hoverLeaveEvent(event);
}

void ConnectionItem::contextMenuEvent(QGraphicsSceneContextMenuEvent *event)
{
    QMenu menu;
    QAction *deleteAction = menu.addAction(tr("Delete Connection"));
    if (menu.exec(event->screenPos()) == deleteAction)
        emit deleteRequested(this);
}
