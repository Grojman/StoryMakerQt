#include "WordCountGraph.h"

#include <QLineF>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>

#include <algorithm>

namespace {

constexpr double kLeftPadding = 46.0;
constexpr double kRightPadding = 12.0;
constexpr double kTopPadding = 14.0;
constexpr double kBottomPadding = 30.0;
constexpr int kYSteps = 4;
constexpr double kHoverRadius = 14.0;

}

WordCountGraph::WordCountGraph(QWidget *parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    setMinimumHeight(240);
    setMinimumWidth(360);
}

void WordCountGraph::setData(QVector<WordCountGraphPoint> points, QVector<WordCountGraphLine> goalLines, QString unitLabel)
{
    m_points = std::move(points);
    m_goalLines = std::move(goalLines);
    m_unitLabel = std::move(unitLabel);
    m_hoveredIndex = -1;
    update();
}

QRectF WordCountGraph::plotRect() const
{
    return QRectF(kLeftPadding, kTopPadding,
                   qMax(1.0, width() - kLeftPadding - kRightPadding),
                   qMax(1.0, height() - kTopPadding - kBottomPadding));
}

void WordCountGraph::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const QRectF plot = plotRect();
    m_pointPositions = QVector<QPointF>(m_points.size());

    const bool hasAnyPoint = std::any_of(m_points.cbegin(), m_points.cend(),
                                          [](const WordCountGraphPoint &p) { return p.value.has_value(); });
    if (!hasAnyPoint && m_goalLines.isEmpty()) {
        painter.setPen(palette().color(QPalette::Disabled, QPalette::Text));
        painter.drawText(rect(), Qt::AlignCenter,
                          tr("No data yet -- word counts appear here as you write."));
        return;
    }

    double maxVal = 0.0;
    for (const WordCountGraphPoint &point : m_points) {
        if (point.value)
            maxVal = qMax(maxVal, *point.value);
    }
    for (const WordCountGraphLine &line : m_goalLines)
        maxVal = qMax(maxVal, line.value);
    if (maxVal <= 0.0)
        maxVal = 1.0;
    maxVal *= 1.15; // headroom so the topmost point/line isn't flush against the edge

    QFont axisFont = painter.font();
    axisFont.setPointSize(qMax(7, axisFont.pointSize() - 2));
    painter.setFont(axisFont);

    // Gridlines + y-axis value labels.
    for (int i = 0; i <= kYSteps; ++i) {
        const double value = maxVal * i / kYSteps;
        const double y = plot.bottom() - (value / maxVal) * plot.height();

        painter.setPen(QPen(palette().color(QPalette::Mid), 1, Qt::DotLine));
        painter.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));

        painter.setPen(palette().color(QPalette::Text));
        painter.drawText(QRectF(0, y - 8, plot.left() - 6, 16), Qt::AlignRight | Qt::AlignVCenter,
                          QString::number(qRound(value)));
    }

    // X-axis bucket labels.
    const int n = m_points.size();
    const double stepX = n > 1 ? plot.width() / (n - 1) : 0.0;
    painter.setPen(palette().color(QPalette::Text));
    for (int i = 0; i < n; ++i) {
        const double x = plot.left() + (n > 1 ? stepX * i : plot.width() / 2.0);
        painter.drawText(QRectF(x - 34, plot.bottom() + 4, 68, 20), Qt::AlignHCenter | Qt::AlignTop, m_points[i].label);
    }

    // Goal reference lines -- horizontal, dotted, red, per the design this
    // page is built around.
    for (const WordCountGraphLine &line : m_goalLines) {
        const double y = plot.bottom() - (line.value / maxVal) * plot.height();

        QPen pen(QColor(Qt::red));
        pen.setStyle(Qt::DotLine);
        pen.setWidth(2);
        painter.setPen(pen);
        painter.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));

        painter.setPen(QColor(Qt::red));
        painter.drawText(QRectF(plot.left(), y - 16, plot.width() - 4, 14),
                          Qt::AlignRight | Qt::AlignVCenter, line.label);
    }

    // The data line itself -- broken wherever a point is nullopt (a future
    // bucket that hasn't happened yet), never interpolated across the gap.
    QPainterPath path;
    bool penDown = false;
    for (int i = 0; i < n; ++i) {
        const double x = plot.left() + (n > 1 ? stepX * i : plot.width() / 2.0);
        if (!m_points[i].value) {
            penDown = false;
            continue;
        }

        const double y = plot.bottom() - (*m_points[i].value / maxVal) * plot.height();
        m_pointPositions[i] = QPointF(x, y);

        if (penDown)
            path.lineTo(x, y);
        else
            path.moveTo(x, y);
        penDown = true;
    }

    QPen linePen(palette().color(QPalette::Highlight));
    linePen.setWidth(2);
    painter.setPen(linePen);
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(path);

    painter.setPen(Qt::NoPen);
    painter.setBrush(palette().color(QPalette::Highlight));
    for (int i = 0; i < n; ++i) {
        if (!m_points[i].value)
            continue;
        const double r = (i == m_hoveredIndex) ? 5.0 : 3.5;
        painter.drawEllipse(m_pointPositions[i], r, r);
    }
}

void WordCountGraph::mouseMoveEvent(QMouseEvent *event)
{
    int nearest = -1;
    double bestDist = kHoverRadius;
    for (int i = 0; i < m_pointPositions.size(); ++i) {
        if (!m_points[i].value)
            continue;
        const double dist = QLineF(m_pointPositions[i], event->position()).length();
        if (dist < bestDist) {
            bestDist = dist;
            nearest = i;
        }
    }

    if (nearest != m_hoveredIndex) {
        m_hoveredIndex = nearest;
        update();
    }

    if (nearest >= 0) {
        const QString text = tr("%1: %2 %3").arg(m_points[nearest].label)
            .arg(qRound(*m_points[nearest].value))
            .arg(m_unitLabel);
        QToolTip::showText(event->globalPosition().toPoint(), text, this);
    } else {
        QToolTip::hideText();
    }

    QWidget::mouseMoveEvent(event);
}

void WordCountGraph::leaveEvent(QEvent *event)
{
    if (m_hoveredIndex != -1) {
        m_hoveredIndex = -1;
        update();
    }
    QToolTip::hideText();
    QWidget::leaveEvent(event);
}
