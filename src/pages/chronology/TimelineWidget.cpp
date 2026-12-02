#include "TimelineWidget.h"

#include <QFontMetrics>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>

#include <algorithm>
#include <numeric>

namespace {

constexpr int kLaneHeight = 44;
constexpr int kLaneSpacing = 8;
constexpr int kBarMargin = 4;
constexpr int kMinBarWidth = 28;

// Readable text color against an arbitrary bar fill -- same luminance-based
// pick NoteItem::setColor() uses for its sticky notes.
QColor readableTextColor(const QColor &background)
{
    const qreal luminance = 0.299 * background.redF() + 0.587 * background.greenF() + 0.114 * background.blueF();
    return luminance > 0.6 ? QColor(Qt::black) : QColor(Qt::white);
}

// One rendered bar: a rounded, colored rect with an elided title and a
// tooltip carrying the full title (so a bar too narrow for its text is
// still fully readable on hover, without the dual-template gymnastics the
// original design used). Right-click is wired up by TimelineWidget itself,
// not here -- this class knows nothing about editing.
class TimelineBar : public QWidget
{
public:
    TimelineBar(QString title, const QColor &color, QWidget *parent)
        : QWidget(parent)
        , m_title(std::move(title))
        , m_color(color)
    {
        setToolTip(m_title);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(m_color.darker(140), 1));
        painter.setBrush(m_color);
        painter.drawRoundedRect(rect().adjusted(0, 0, -1, -1), 6, 6);

        painter.setPen(readableTextColor(m_color));
        const QFontMetrics fm(font());
        const QString elided = fm.elidedText(m_title, Qt::ElideRight, width() - 12);
        painter.drawText(rect().adjusted(6, 0, -6, 0), Qt::AlignVCenter | Qt::AlignLeft, elided);
    }

private:
    QString m_title;
    QColor m_color;
};

}

TimelineWidget::TimelineWidget(bool editable, QWidget *parent)
    : QWidget(parent)
    , m_editable(editable)
    , m_barColor(100, 150, 220)
{
    m_emptyLabel = new QLabel(this);
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setStyleSheet(QStringLiteral("color: palette(mid);"));

    setMinimumHeight(kLaneHeight);
}

void TimelineWidget::setBarColor(const QColor &color)
{
    m_barColor = color;
    relayout();
}

void TimelineWidget::setEmptyText(const QString &text)
{
    m_emptyLabel->setText(text);
}

void TimelineWidget::setEntries(QVector<TimelineEntry> entries)
{
    m_entries = std::move(entries);
    relayout();
}

void TimelineWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    m_emptyLabel->setGeometry(rect());
    relayout();
}

void TimelineWidget::relayout()
{
    qDeleteAll(m_barWidgets);
    m_barWidgets.clear();

    if (m_entries.isEmpty()) {
        setMinimumHeight(kLaneHeight);
        m_emptyLabel->setGeometry(rect());
        m_emptyLabel->show();
        return;
    }
    m_emptyLabel->hide();

    struct Span { double start; double end; };
    QVector<Span> spans;
    spans.reserve(m_entries.size());

    double minStart = 0.0;
    double maxEnd = 0.0;
    for (int i = 0; i < m_entries.size(); ++i) {
        const double start = m_entries[i].position.toSeconds();
        const double end = start + qMax(0.0, m_entries[i].duration.toSeconds());
        spans.append({ start, end });
        if (i == 0 || start < minStart)
            minStart = start;
        if (i == 0 || end > maxEnd)
            maxEnd = end;
    }

    double range = maxEnd - minStart;
    if (range <= 0.0)
        range = 1.0; // every entry sits at the same instant -- avoid a div-by-zero

    const int usableWidth = qMax(1, width());
    const double pxPerSecond = usableWidth / range;

    // Greedy interval scheduling: process entries earliest-start-first, and
    // place each into the first lane whose last-placed entry already ended
    // by the time this one starts; open a new lane if none qualify. This is
    // what guarantees entries overlapping in time never share a lane.
    QVector<int> order(m_entries.size());
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](int a, int b) { return spans[a].start < spans[b].start; });

    QVector<double> laneEnds;
    QVector<int> laneOf(m_entries.size());
    for (int idx : order) {
        int chosenLane = -1;
        for (int lane = 0; lane < laneEnds.size(); ++lane) {
            if (spans[idx].start >= laneEnds[lane]) {
                chosenLane = lane;
                break;
            }
        }
        if (chosenLane == -1) {
            chosenLane = laneEnds.size();
            laneEnds.append(spans[idx].end);
        } else {
            laneEnds[chosenLane] = spans[idx].end;
        }
        laneOf[idx] = chosenLane;
    }

    const int laneCount = laneEnds.size();
    setMinimumHeight(laneCount * kLaneHeight + kLaneSpacing);

    m_barWidgets.resize(m_entries.size());
    for (int i = 0; i < m_entries.size(); ++i) {
        const int x = static_cast<int>((spans[i].start - minStart) * pxPerSecond);
        const int w = qMax(kMinBarWidth, static_cast<int>((spans[i].end - spans[i].start) * pxPerSecond));
        const int y = laneOf[i] * kLaneHeight;

        auto *bar = new TimelineBar(m_entries[i].title, m_barColor, this);
        bar->setGeometry(x, y + kBarMargin / 2, w, kLaneHeight - kLaneSpacing);
        bar->show();

        if (m_editable) {
            bar->setContextMenuPolicy(Qt::CustomContextMenu);
            const int entryId = m_entries[i].id;
            connect(bar, &QWidget::customContextMenuRequested, this, [this, bar, entryId](const QPoint &pos) {
                showBarMenu(entryId, bar->mapToGlobal(pos));
            });
        }

        m_barWidgets[i] = bar;
    }
}

void TimelineWidget::showBarMenu(int entryId, const QPoint &globalPos)
{
    QMenu menu(this);
    QAction *editAction = menu.addAction(tr("Edit"));
    QAction *deleteAction = menu.addAction(tr("Delete"));

    QAction *chosen = menu.exec(globalPos);
    if (chosen == editAction)
        emit editRequested(entryId);
    else if (chosen == deleteAction)
        emit deleteRequested(entryId);
}
