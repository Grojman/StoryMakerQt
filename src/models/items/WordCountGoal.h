#pragma once

#include "../WordCountTypes.h"

#include <QJsonObject>

// A recurring writing target the author sets for themselves, e.g. "2000
// words per Day" or "3 Pages per Week" -- see WordCounterPage, which shows
// each one as a horizontal dotted reference line on the graph whenever the
// graph's current bucket granularity equals period() (a Day goal only makes
// sense next to the day-bucketed "this week" view, and so on -- see
// WordCountPeriod's own doc comment on why bucket granularity and goal
// period deliberately share one enum). Not a BookElement -- unlike every
// other collection in this app, a goal has no name/title of its own to
// justify that base class, just an id for edit/delete.
class WordCountGoal
{
public:
    WordCountGoal() = default;
    WordCountGoal(int id, WordCountMetric metric, int amount, WordCountPeriod period);

    int id() const { return m_id; }

    WordCountMetric metric() const { return m_metric; }
    void setMetric(WordCountMetric metric) { m_metric = metric; }

    int amount() const { return m_amount; }
    void setAmount(int amount) { m_amount = amount; }

    WordCountPeriod period() const { return m_period; }
    void setPeriod(WordCountPeriod period) { m_period = period; }

    QJsonObject toJson() const;
    static WordCountGoal fromJson(const QJsonObject &json);

private:
    int m_id = 0;
    WordCountMetric m_metric = WordCountMetric::Words;
    int m_amount = 0;
    WordCountPeriod m_period = WordCountPeriod::Day;
};
