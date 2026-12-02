#pragma once

#include "../../models/WordCountTypes.h"

#include <QWidget>

class QLabel;
class QListWidget;
class QListWidgetItem;
class QPushButton;

class BookSession;
class WordCountGraph;

// Word Counter tab: a graph of writing progress over time, with author-set
// recurring goals shown as reference lines on it. The C# reference never
// really finished this page -- its data was 90 days of random numbers, its
// "create goal" handler referenced an undefined variable, "edit goal" was
// an empty stub, and there was no persistence at all -- so this is a
// from-scratch design rather than a port, built directly from what was
// asked for:
//
//  - Only characters are ever actually counted (see
//    BookSession::recordWordCountSample(), which sums BookItem::
//    reviewContent() across Book::items() after every chapter/interstitial
//    edit); Words/Pages are always estimated from that character count via
//    the editable ratios in BookSettings::WordCountSettings (see
//    onMeasurementSettingsClicked()) -- this is a statistical read on
//    writing pace, not a precise word count, so there is no separate
//    word-splitting logic to keep in sync with anything.
//  - Two toggles drive the graph: which metric to display (m_metric) and
//    which bucket granularity (m_bucket -- Day/Week/Month, see
//    WordCountPeriod's own doc comment on why bucket granularity and goal
//    period share one enum). Bucket granularity implies the displayed
//    range: Day buckets the current week into 7 points, Week buckets the
//    current month into 4, Month buckets the current year into 12 -- see
//    WordCountStats::buildPoints().
//  - The right-hand sidebar lists every WordCountGoal (add/edit/delete, via
//    WordCountGoalDialog); the graph itself only ever draws the ones whose
//    period() matches m_bucket, converted to whatever metric is currently
//    displayed -- see refreshGraph().
class WordCounterPage : public QWidget
{
    Q_OBJECT

public:
    explicit WordCounterPage(BookSession &session, QWidget *parent = nullptr);

private slots:
    void onAddGoalClicked();
    void onGoalContextMenuRequested(const QPoint &pos);
    void onMeasurementSettingsClicked();

private:
    void setBucket(WordCountPeriod bucket);
    void setMetric(WordCountMetric metric);
    void refreshPeriodButtons();
    void refreshMetricButtons();
    void refreshGraph();
    void refreshGoalsList();
    void refreshTodayStat();

    BookSession &m_session;

    WordCountPeriod m_bucket = WordCountPeriod::Day;
    WordCountMetric m_metric = WordCountMetric::Words;

    QPushButton *m_dayButton = nullptr;
    QPushButton *m_weekButton = nullptr;
    QPushButton *m_monthButton = nullptr;

    QPushButton *m_charactersButton = nullptr;
    QPushButton *m_wordsButton = nullptr;
    QPushButton *m_pagesButton = nullptr;

    QLabel *m_rangeLabel = nullptr;
    WordCountGraph *m_graph = nullptr;

    QLabel *m_todayStatLabel = nullptr;
    QListWidget *m_goalsList = nullptr;
};
