#pragma once

#include "../../models/TimeValue.h"

#include <QColor>
#include <QString>
#include <QVector>
#include <QWidget>

class QLabel;

// One bar's worth of data to lay out on a TimelineWidget -- either a
// Chapter (id = chapter id) or a ChronologyEvent (id = event id). See
// ChronologyPage, the only place these get built.
struct TimelineEntry
{
    int id = 0;
    QString title;
    TimeValue duration;
    TimeValue position;
};

// A single horizontal timeline: entries laid out left-to-right by
// position()/duration() (compared via TimeValue::toSeconds(), so entries
// using different units still line up correctly), stacked into extra rows
// ("lanes") whenever two entries would otherwise overlap in time so nothing
// ever visually overlaps -- see relayout()'s greedy interval-scheduling
// pass. Purely a layout+paint widget: it holds no model of its own beyond
// the QVector<TimelineEntry> passed to setEntries(); ChronologyPage owns the
// actual Chapter/ChronologyEvent data and re-derives entries from it after
// every change.
//
// Recomputes lane assignment and every bar's geometry only in setEntries()
// and resizeEvent() -- never on a timer -- matching this feature's design:
// the timeline is a snapshot recalculated when shown or when its data
// changes, not a continuously-simulated view.
class TimelineWidget : public QWidget
{
    Q_OBJECT

public:
    // editable: whether right-clicking a bar offers Edit/Delete, and
    // whether editRequested()/deleteRequested() ever fire -- true for the
    // custom-events timeline, false for the read-only chapter one.
    explicit TimelineWidget(bool editable, QWidget *parent = nullptr);

    // Replaces every bar. Safe to call with the same logical data after an
    // unrelated change elsewhere -- this always fully re-lays-out rather
    // than diffing, which is cheap at the scale one book's worth of
    // chapters/events reaches.
    void setEntries(QVector<TimelineEntry> entries);

    // Fill color for every bar this widget draws. Set once by ChronologyPage
    // (chapters vs. custom events get different theme accents) and again on
    // ThemeManager::themeChanged.
    void setBarColor(const QColor &color);

    // Shown centered, in place of any bars, whenever setEntries() was given
    // an empty list -- e.g. "No chapters have been placed in the chronology
    // yet." Distinct per timeline, hence a setter rather than a fixed string.
    void setEmptyText(const QString &text);

signals:
    // Only ever emitted for editable timelines.
    void editRequested(int id);
    void deleteRequested(int id);

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    void relayout();
    void showBarMenu(int entryId, const QPoint &globalPos);

    bool m_editable;
    QColor m_barColor;
    QVector<TimelineEntry> m_entries;
    QVector<QWidget *> m_barWidgets;
    QLabel *m_emptyLabel = nullptr;
};
