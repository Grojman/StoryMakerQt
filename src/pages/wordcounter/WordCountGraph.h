#pragma once

#include <QPointF>
#include <QString>
#include <QVector>
#include <QWidget>

#include <optional>

// One point along the bottom axis, already converted to whatever metric
// the page is currently displaying -- see WordCountStats::convert(). value
// is nullopt for a bucket that hasn't happened yet (see
// WordCountStatsPoint, which this is built from); WordCountGraph draws
// neither a point nor a line segment for those, and simply skips ahead to
// the next present point when resuming the connecting line (a gap, not an
// interpolated jump).
struct WordCountGraphPoint
{
    QString label;
    std::optional<double> value;
};

// A horizontal reference line for one WordCountGoal whose period() matches
// the graph's current bucket granularity, already converted to the
// currently displayed metric -- see WordCountStats::convert() and
// WordCounterPage, the only place these get built.
struct WordCountGraphLine
{
    QString label;
    double value;
};

// Hand-painted line-and-points graph: no charting library dependency, same
// "paint it yourself with QPainter" approach as NoteItem/TimelineWidget
// elsewhere in this app. Deliberately simple -- a handful of gridlines, one
// connected line with circular markers (broken wherever a point is
// nullopt), and any goal reference lines -- since the whole point of this
// widget is a quick visual read of writing progress, not a general-purpose
// charting surface.
class WordCountGraph : public QWidget
{
    Q_OBJECT

public:
    explicit WordCountGraph(QWidget *parent = nullptr);

    // unitLabel is shown in the hover tooltip, e.g. "words" -- see
    // WordCountI18n::metricUnitLabel().
    void setData(QVector<WordCountGraphPoint> points, QVector<WordCountGraphLine> goalLines, QString unitLabel);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    QRectF plotRect() const;

    QVector<WordCountGraphPoint> m_points;
    QVector<WordCountGraphLine> m_goalLines;
    QString m_unitLabel;

    // Screen position of each m_points entry from the most recent
    // paintEvent() (invalid/unused where the point has no value) -- reused
    // by mouseMoveEvent() for hover hit-testing rather than recomputing the
    // same layout math twice.
    QVector<QPointF> m_pointPositions;
    int m_hoveredIndex = -1;
};
