#include "NoteItem.h"

#include <QGraphicsScene>
#include <QGraphicsSceneContextMenuEvent>
#include <QGraphicsSceneHoverEvent>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsTextItem>
#include <QMenu>
#include <QPainter>
#include <QTextCursor>
#include <QTextDocument>

namespace {

constexpr qreal kPadding = 10.0;
constexpr qreal kMinWidth = 70.0;
constexpr qreal kMinHeight = 40.0;
// Past this, text wraps instead of the note growing wider forever --
// "min size to content" still applies (short notes stay small), this just
// keeps one long line from becoming an unreadable horizontal strip.
constexpr qreal kMaxContentWidth = 220.0;
constexpr qreal kHandleSize = 10.0;
constexpr qreal kCornerRadius = 8.0;

}

ConnectorHandle::ConnectorHandle(NoteItem *owner, QString side, QGraphicsItem *parent)
    : QGraphicsRectItem(parent)
    , m_owner(owner)
    , m_side(std::move(side))
{
    setRect(0, 0, kHandleSize, kHandleSize);
    setAcceptHoverEvents(true);
    setCursor(Qt::CrossCursor);
    setZValue(1); // above the note's own background/text
}

void ConnectorHandle::paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *)
{
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(Qt::NoPen);
    painter->setBrush(m_hovered ? QColor(Qt::white) : QColor(90, 90, 90));
    painter->drawRoundedRect(rect(), 2, 2);
}

void ConnectorHandle::hoverEnterEvent(QGraphicsSceneHoverEvent *event)
{
    m_hovered = true;
    update();
    QGraphicsRectItem::hoverEnterEvent(event);
}

void ConnectorHandle::hoverLeaveEvent(QGraphicsSceneHoverEvent *event)
{
    m_hovered = false;
    update();
    QGraphicsRectItem::hoverLeaveEvent(event);
}

ResizeHandle::ResizeHandle(NoteItem *owner, Qt::Corner corner, QGraphicsItem *parent)
    : QGraphicsRectItem(parent)
    , m_owner(owner)
    , m_corner(corner)
{
    setRect(0, 0, kHandleSize, kHandleSize);
    setAcceptHoverEvents(true);
    setCursor(corner == Qt::TopLeftCorner || corner == Qt::BottomRightCorner ? Qt::SizeFDiagCursor
                                                                              : Qt::SizeBDiagCursor);
    setZValue(1); // above the note's own background/text
}

void ResizeHandle::paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *)
{
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(Qt::NoPen);
    painter->setBrush(m_hovered ? QColor(Qt::white) : QColor(90, 90, 90));
    painter->drawRoundedRect(rect(), 2, 2);
}

void ResizeHandle::hoverEnterEvent(QGraphicsSceneHoverEvent *event)
{
    m_hovered = true;
    update();
    QGraphicsRectItem::hoverEnterEvent(event);
}

void ResizeHandle::hoverLeaveEvent(QGraphicsSceneHoverEvent *event)
{
    m_hovered = false;
    update();
    QGraphicsRectItem::hoverLeaveEvent(event);
}

void ResizeHandle::mousePressEvent(QGraphicsSceneMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        event->ignore();
        return;
    }
    m_pressScenePos = event->scenePos();
    m_owner->beginResize();
    event->accept();
}

void ResizeHandle::mouseMoveEvent(QGraphicsSceneMouseEvent *event)
{
    m_owner->updateResize(m_corner, event->scenePos() - m_pressScenePos);
    event->accept();
}

void ResizeHandle::mouseReleaseEvent(QGraphicsSceneMouseEvent *event)
{
    m_owner->endResize();
    event->accept();
}

NoteTextItem::NoteTextItem(QGraphicsItem *parent)
    : QGraphicsTextItem(parent)
{
    setTextInteractionFlags(Qt::NoTextInteraction);
}

void NoteTextItem::focusOutEvent(QFocusEvent *event)
{
    QTextCursor cursor = textCursor();
    cursor.clearSelection();
    setTextCursor(cursor);
    setTextInteractionFlags(Qt::NoTextInteraction);
    QGraphicsTextItem::focusOutEvent(event);
}

NoteItem::NoteItem(int noteId, QGraphicsItem *parent)
    : QGraphicsItem(parent)
    , m_noteId(noteId)
    , m_color(Qt::yellow)
{
    setFlag(ItemIsMovable);
    setFlag(ItemIsSelectable);
    setFlag(ItemSendsGeometryChanges);
    setCursor(Qt::OpenHandCursor);

    m_textItem = new NoteTextItem(this);
    m_textItem->setPos(kPadding, kPadding);
    connect(m_textItem->document(), &QTextDocument::contentsChanged, this, &NoteItem::onDocumentContentsChanged);

    m_topHandle = new ConnectorHandle(this, QStringLiteral("top"), this);
    m_rightHandle = new ConnectorHandle(this, QStringLiteral("right"), this);
    m_bottomHandle = new ConnectorHandle(this, QStringLiteral("bottom"), this);
    m_leftHandle = new ConnectorHandle(this, QStringLiteral("left"), this);

    m_topLeftResizeHandle = new ResizeHandle(this, Qt::TopLeftCorner, this);
    m_topRightResizeHandle = new ResizeHandle(this, Qt::TopRightCorner, this);
    m_bottomLeftResizeHandle = new ResizeHandle(this, Qt::BottomLeftCorner, this);
    m_bottomRightResizeHandle = new ResizeHandle(this, Qt::BottomRightCorner, this);

    layoutText();
    repositionHandles();
}

QString NoteItem::text() const
{
    return m_textItem->toPlainText();
}

void NoteItem::setText(const QString &text)
{
    m_textItem->setPlainText(text);
}

void NoteItem::setColor(const QString &hex)
{
    QColor color(hex);
    m_color = color.isValid() ? color : QColor(Qt::yellow);

    // Pick readable text color against whatever background the writer chose
    // -- a light background gets dark text and vice versa.
    const qreal luminance = 0.299 * m_color.redF() + 0.587 * m_color.greenF() + 0.114 * m_color.blueF();
    m_textItem->setDefaultTextColor(luminance > 0.6 ? Qt::black : Qt::white);

    update();
}

ConnectorHandle *NoteItem::handleForSide(const QString &side) const
{
    if (side == QStringLiteral("top"))
        return m_topHandle;
    if (side == QStringLiteral("right"))
        return m_rightHandle;
    if (side == QStringLiteral("bottom"))
        return m_bottomHandle;
    if (side == QStringLiteral("left"))
        return m_leftHandle;
    return nullptr;
}

void NoteItem::layoutText()
{
    if (m_userWidth > 0) {
        // Manually resized: always wrap to the chosen width (even if the
        // text would naturally be narrower) so the box and the wrap match.
        m_textItem->setTextWidth(qMax(20.0, m_userWidth - 2 * kPadding));
        return;
    }

    m_textItem->setTextWidth(-1); // measure the natural, unwrapped width first
    if (m_textItem->boundingRect().width() > kMaxContentWidth)
        m_textItem->setTextWidth(kMaxContentWidth);
}

QRectF NoteItem::boundingRect() const
{
    const QRectF textRect = m_textItem->boundingRect();
    // The text's own footprint is always the floor -- a manual resize
    // (m_userWidth/m_userHeight) can only make the note bigger than this,
    // never smaller, which is what gives "min size to content" even after
    // dragging a corner.
    qreal w = qMax(kMinWidth, textRect.width() + 2 * kPadding);
    qreal h = qMax(kMinHeight, textRect.height() + 2 * kPadding);
    if (m_userWidth > 0)
        w = qMax(w, m_userWidth);
    if (m_userHeight > 0)
        h = qMax(h, m_userHeight);
    return QRectF(0, 0, w, h);
}

void NoteItem::repositionHandles()
{
    const QRectF r = boundingRect();
    m_topHandle->setPos(r.center().x() - kHandleSize / 2, r.top() - kHandleSize / 2);
    m_rightHandle->setPos(r.right() - kHandleSize / 2, r.center().y() - kHandleSize / 2);
    m_bottomHandle->setPos(r.center().x() - kHandleSize / 2, r.bottom() - kHandleSize / 2);
    m_leftHandle->setPos(r.left() - kHandleSize / 2, r.center().y() - kHandleSize / 2);

    m_topLeftResizeHandle->setPos(r.left() - kHandleSize / 2, r.top() - kHandleSize / 2);
    m_topRightResizeHandle->setPos(r.right() - kHandleSize / 2, r.top() - kHandleSize / 2);
    m_bottomLeftResizeHandle->setPos(r.left() - kHandleSize / 2, r.bottom() - kHandleSize / 2);
    m_bottomRightResizeHandle->setPos(r.right() - kHandleSize / 2, r.bottom() - kHandleSize / 2);
}

void NoteItem::setManualSize(qreal width, qreal height)
{
    if (width <= 0 || height <= 0)
        return;

    prepareGeometryChange();
    m_userWidth = width;
    m_userHeight = height;
    layoutText();
    repositionHandles();
    update();
}

void NoteItem::beginResize()
{
    const QRectF r = boundingRect();
    m_resizePressWidth = r.width();
    m_resizePressHeight = r.height();
    m_resizePressItemPos = pos();
}

void NoteItem::updateResize(Qt::Corner corner, const QPointF &totalSceneDelta)
{
    prepareGeometryChange();

    qreal newWidth = m_resizePressWidth;
    qreal newHeight = m_resizePressHeight;
    switch (corner) {
    case Qt::TopLeftCorner:
        newWidth -= totalSceneDelta.x();
        newHeight -= totalSceneDelta.y();
        break;
    case Qt::TopRightCorner:
        newWidth += totalSceneDelta.x();
        newHeight -= totalSceneDelta.y();
        break;
    case Qt::BottomLeftCorner:
        newWidth -= totalSceneDelta.x();
        newHeight += totalSceneDelta.y();
        break;
    case Qt::BottomRightCorner:
    default:
        newWidth += totalSceneDelta.x();
        newHeight += totalSceneDelta.y();
        break;
    }

    m_userWidth = qMax(kMinWidth, newWidth);
    m_userHeight = qMax(kMinHeight, newHeight);
    layoutText();

    // boundingRect() now reflects the *actual* (content-floored) size --
    // use that, not the raw requested delta, to reposition the note. That
    // way, once shrinking hits the content-size floor, the note stops
    // following the cursor on that axis instead of jumping around it.
    const QRectF r = boundingRect();

    QPointF newPos = pos();
    if (corner == Qt::TopLeftCorner || corner == Qt::TopRightCorner)
        newPos.setY(m_resizePressItemPos.y() + (m_resizePressHeight - r.height()));
    if (corner == Qt::TopLeftCorner || corner == Qt::BottomLeftCorner)
        newPos.setX(m_resizePressItemPos.x() + (m_resizePressWidth - r.width()));

    setPos(newPos);
    repositionHandles();
    update();
    emit geometryChanged();
}

void NoteItem::endResize()
{
    emit resized();
    if (pos() != m_resizePressItemPos)
        emit moved();
}

void NoteItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *)
{
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(QPen(m_color.darker(140), 1));
    painter->setBrush(m_color);
    painter->drawRoundedRect(boundingRect(), kCornerRadius, kCornerRadius);
}

void NoteItem::onDocumentContentsChanged()
{
    prepareGeometryChange();
    layoutText();
    repositionHandles();
    update();
    emit geometryChanged();
    emit textChanged();
}

QVariant NoteItem::itemChange(GraphicsItemChange change, const QVariant &value)
{
    if (change == ItemPositionChange && scene() && scene()->sceneRect().width() > 0 && scene()->sceneRect().height() > 0) {
        // Keep at least a corner of the note within the visible board --
        // there is no panning/scrolling in this design (see NotesPage), so
        // a note dragged fully out of view would otherwise be unreachable.
        const QRectF bounds = scene()->sceneRect();
        const QRectF rect = boundingRect();
        const qreal margin = 24.0;
        const qreal minX = qMin(bounds.left() - rect.width() + margin, bounds.right() - margin);
        const qreal maxX = qMax(bounds.left() - rect.width() + margin, bounds.right() - margin);
        const qreal minY = qMin(bounds.top() - rect.height() + margin, bounds.bottom() - margin);
        const qreal maxY = qMax(bounds.top() - rect.height() + margin, bounds.bottom() - margin);

        QPointF newPos = value.toPointF();
        newPos.setX(qBound(minX, newPos.x(), maxX));
        newPos.setY(qBound(minY, newPos.y(), maxY));
        return newPos;
    }

    if (change == ItemPositionHasChanged)
        emit geometryChanged();

    return QGraphicsItem::itemChange(change, value);
}

void NoteItem::mousePressEvent(QGraphicsSceneMouseEvent *event)
{
    m_pressPos = pos();
    QGraphicsItem::mousePressEvent(event);
}

void NoteItem::mouseReleaseEvent(QGraphicsSceneMouseEvent *event)
{
    QGraphicsItem::mouseReleaseEvent(event);
    if (pos() != m_pressPos)
        emit moved();
}

void NoteItem::mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event)
{
    m_textItem->setTextInteractionFlags(Qt::TextEditorInteraction);
    m_textItem->setFocus(Qt::MouseFocusReason);
    QGraphicsItem::mouseDoubleClickEvent(event);
}

void NoteItem::contextMenuEvent(QGraphicsSceneContextMenuEvent *event)
{
    QMenu menu;
    QAction *colorAction = menu.addAction(tr("Change Color"));
    QAction *deleteAction = menu.addAction(tr("Delete"));

    QAction *chosen = menu.exec(event->screenPos());
    if (chosen == colorAction)
        emit colorChangeRequested();
    else if (chosen == deleteAction)
        emit deleteRequested();
}
