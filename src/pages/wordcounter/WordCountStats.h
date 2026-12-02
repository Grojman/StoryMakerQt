#pragma once

#include "../../models/WordCountTypes.h"

#include <QCoreApplication>
#include <QDate>
#include <QString>
#include <QVector>

#include <optional>

class WordCountSample;

// One bucket's worth of graph data -- see WordCountStats::buildPoints().
struct WordCountStatsPoint
{
    QString label;
    // Characters written during this bucket, derived from the
    // WordCountSample history bracketing it. nullopt if the bucket hasn't
    // happened yet (its start is still in the future) -- WordCountGraph
    // draws neither a point nor a line segment into one of these, per the
    // "the parts that didn't happen yet just won't get any value or line"
    // requirement this whole page is built around.
    std::optional<int> characters;
    // Words actually written during this bucket, counted rather than
    // estimated. nullopt when `characters` is, and also when a sample on
    // either side of the bucket predates real word counting (see
    // WordCountSample::hasWords()) -- the caller then estimates from
    // `characters` instead.
    std::optional<int> words;
};

// Pure date-bucketing/unit-conversion logic behind WordCounterPage --
// no widgets, no I/O, so it is easy to reason about (and doesn't need a
// running app to unit-test, if this project ever grows a test target).
//
// buildPoints()'s WordCountPeriod argument is the graph's bucket
// granularity -- see WordCountPeriod's own doc comment on why bucket
// granularity and WordCountGoal::period() deliberately share that one enum
// -- and it implies the displayed range: Day buckets the current
// Monday-Sunday week into 7 points; Week buckets the current calendar month
// into exactly 4 points (days 1-7, 8-14, 15-21, 22-end, not calendar ISO
// weeks -- simpler and always exactly 4, matching "4 of the weeks of the
// month" literally instead of however many ISO weeks a given month happens
// to overlap); Month buckets the current calendar year into 12 points.
class WordCountStats
{
    Q_DECLARE_TR_FUNCTIONS(WordCountStats)

public:
    static QVector<WordCountStatsPoint> buildPoints(const QVector<WordCountSample> &samples, WordCountPeriod bucket);

    // Human label for the whole range buildPoints() just covered, e.g.
    // "This Week (Mar 9 - Mar 15)", "March 2026", "2026" -- shown above the
    // graph.
    static QString rangeLabel(WordCountPeriod bucket);

    // Characters written on `date` alone -- same bracketing-sample logic as
    // buildPoints(), for the sidebar's "written today" stat.
    static int charactersOn(const QVector<WordCountSample> &samples, QDate date);

    // Real words written on `date`, or nullopt if that can only be
    // estimated (see WordCountStatsPoint::words).
    static std::optional<int> wordsOn(const QVector<WordCountSample> &samples, QDate date);

    // Converts `amount` from `from` units to `to` units using the book's
    // chars-per-word/chars-per-page ratios (see
    // BookSettings::WordCountSettings) -- e.g. a WordCountGoal's own metric
    // into whatever metric the graph is currently displaying, so a goal
    // stays visible as a reference line no matter which metric toggle is
    // active.
    static double convert(double amount, WordCountMetric from, WordCountMetric to,
                           double charsPerWord, double charsPerPage);
};
