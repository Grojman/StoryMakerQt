#pragma once

#include <QColor>
#include <QGraphicsItem>
#include <QGraphicsRectItem>
#include <QObject>
#include <QString>

class QGraphicsSceneContextMenuEvent;
class QGraphicsSceneMouseEvent;
class QGraphicsTextItem;

// One edge (top/right/bottom/left) of a NoteItem that a connection line can
// be dragged from/to -- see NotesScene, which does the actual drag-to-connect
// interaction by hit-testing these. Purely a small visual target; it holds
// no state of its own beyond which note and side it belongs to.
class ConnectorHandle : public QGraphicsRectItem
{
public:
    // side is one of "top"/"right"/"bottom"/"left" -- the same fixed,
    // English, non-localized tokens Note::Connection's key()/connector()
    // store on disk (see Note.h), so a handle's side() can be written
    // straight into the model with no translation step.
    ConnectorHandle(class NoteItem *owner, QString side, QGraphicsItem *parent);

    class NoteItem *noteItem() const { return m_owner; }
    const QString &side() const { return m_side; }

protected:
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;
    void hoverEnterEvent(QGraphicsSceneHoverEvent *event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent *event) override;

private:
    class NoteItem *m_owner;
    QString m_side;
    bool m_hovered = false;
};

// A single QGraphicsTextItem child, edited in place. Starts non-interactive
// (Qt::NoTextInteraction) so mouse presses fall through to NoteItem for
// dragging -- see NoteItem::mouseDoubleClickEvent(), which is what actually
// switches this into Qt::TextEditorInteraction and gives it focus.
// focusOutEvent() is what switches back, so dragging resumes working the
// moment the user clicks away -- the standard Qt idiom for a movable graphics
// item that is also, sometimes, directly editable.
class NoteTextItem : public QGraphicsTextItem
{
public:
    explicit NoteTextItem(QGraphicsItem *parent = nullptr);

protected:
    void focusOutEvent(QFocusEvent *event) override;
};

// One corner of a NoteItem that can be dragged to resize it -- see
// NoteItem::beginResize()/updateResize()/endResize(), which do the actual
// work; this class just forwards its own mouse events to those (same "dumb
// handle, owner does the logic" split as ConnectorHandle, except this one
// handles its own mouse events directly since resizing isn't a
// cross-note drag-to-connect gesture that NotesScene needs to arbitrate).
class ResizeHandle : public QGraphicsRectItem
{
public:
    ResizeHandle(class NoteItem *owner, Qt::Corner corner, QGraphicsItem *parent);

protected:
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;
    void hoverEnterEvent(QGraphicsSceneHoverEvent *event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent *event) override;
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;

private:
    class NoteItem *m_owner;
    Qt::Corner m_corner;
    QPointF m_pressScenePos;
    bool m_hovered = false;
};

// A single sticky note on the notes board: a colored rounded-rect background,
// draggable via Qt's native ItemIsMovable, carrying four ConnectorHandle
// children (one per edge) that NotesScene uses to draw connections to other
// notes, plus four ResizeHandle children (one per corner) for manual
// resizing. Size defaults to exactly fitting its text (see
// layoutText()/boundingRect()); dragging a corner overrides that with an
// explicit width/height (m_userWidth/m_userHeight), but boundingRect() always
// takes the max of that override and the text's actual footprint, so "min
// size to content" holds even after a manual resize -- the note can be made
// bigger than its text needs, never smaller. Deliberately a QObject as well
// as a QGraphicsItem (the standard Qt pattern for a graphics item that needs
// signals) purely so NotesPage can react to edits without polling.
class NoteItem : public QObject, public QGraphicsItem
{
    Q_OBJECT

public:
    explicit NoteItem(int noteId, QGraphicsItem *parent = nullptr);

    int noteId() const { return m_noteId; }

    QString text() const;
    void setText(const QString &text);

    QColor color() const { return m_color; }
    // Accepts anything QColor can parse (Note::color()'s stored hex string);
    // falls back to a default if unparsable.
    void setColor(const QString &hex);

    // side is "top"/"right"/"bottom"/"left" -- see ConnectorHandle::side().
    // nullptr for any other string.
    ConnectorHandle *handleForSide(const QString &side) const;

    // Applies a size persisted on the model (Note::width()/height()) at
    // load time -- unlike a drag, this never touches pos(). No-op unless
    // both dimensions are positive (the model's -1 sentinel means "never
    // manually resized, keep auto-fitting to content").
    void setManualSize(qreal width, qreal height);
    // -1 until the first corner drag; see setManualSize()'s sentinel note.
    qreal manualWidth() const { return m_userWidth; }
    qreal manualHeight() const { return m_userHeight; }

    QRectF boundingRect() const override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

signals:
    // Bounding rect or scene position changed, for any reason (drag, resize
    // from a text edit, or a caller's own setPos()) -- ConnectionItem redraws
    // itself from this. Safe to fire liberally; it never touches the model.
    void geometryChanged();
    // Emitted only at the end of an actual user mouse-drag whose position
    // changed -- never for a programmatic setPos() (NotesPage's resize-driven
    // repositioning uses that) -- so NotesPage can persist xFraction/
    // yFraction and mark the session dirty only for real user moves. Also
    // emitted at the end of a corner-drag that shifted pos() (dragging the
    // top or left edge outward moves the note's origin to keep the opposite
    // corner anchored).
    void moved();
    // Emitted at the end of an actual user corner-drag; see moved()'s note
    // on why this is separate from the live updates during the drag.
    void resized();
    void textChanged();
    void colorChangeRequested();
    void deleteRequested();

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant &value) override;
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event) override;
    void contextMenuEvent(QGraphicsSceneContextMenuEvent *event) override;

private slots:
    void onDocumentContentsChanged();

private:
    friend class ResizeHandle;

    void layoutText();
    void repositionHandles();

    // Drag lifecycle for ResizeHandle -- beginResize() snapshots the
    // pre-drag size/position, updateResize() is called on every mouse move
    // with the cumulative scene-space delta since the press, endResize()
    // emits resized()/moved() as appropriate. See updateResize()'s body for
    // why position is re-derived from the *clamped* size rather than the
    // raw delta.
    void beginResize();
    void updateResize(Qt::Corner corner, const QPointF &totalSceneDelta);
    void endResize();

    int m_noteId;
    QColor m_color;
    NoteTextItem *m_textItem;
    ConnectorHandle *m_topHandle;
    ConnectorHandle *m_rightHandle;
    ConnectorHandle *m_bottomHandle;
    ConnectorHandle *m_leftHandle;
    ResizeHandle *m_topLeftResizeHandle;
    ResizeHandle *m_topRightResizeHandle;
    ResizeHandle *m_bottomLeftResizeHandle;
    ResizeHandle *m_bottomRightResizeHandle;
    QPointF m_pressPos;

    // -1 means "never manually resized" -- boundingRect() falls back to
    // exactly fitting the text, as before. Once set (via a corner drag or
    // setManualSize()), boundingRect() uses max(this, content footprint).
    qreal m_userWidth = -1.0;
    qreal m_userHeight = -1.0;
    // Snapshot taken by beginResize(), read by updateResize()/endResize().
    qreal m_resizePressWidth = 0.0;
    qreal m_resizePressHeight = 0.0;
    QPointF m_resizePressItemPos;
};
