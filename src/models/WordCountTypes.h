#pragma once

#include <QCoreApplication>
#include <QString>

// What a WordCountGoal (or the WordCounterPage's metric toggle) is counted
// in. Characters are the only thing ever actually measured (see
// BookSession::recordWordCountSample()) -- Words/Pages are always derived
// from a character count via BookSettings::WordCountSettings' editable
// ratios, never counted independently. See wordCountMetricToString() for
// the on-disk tokens.
enum class WordCountMetric
{
    Characters,
    Words,
    Pages
};

// Doubles as both a WordCountGoal's target period ("2000 words per Day")
// and a WordCounterPage graph's bucket granularity ("bucket by Day" implies
// "show the current week, one point per day") -- see WordCounterPage's own
// doc comment on why sharing one enum is exactly what makes "a Day goal
// only appears on the day-bucketed graph" fall out for free as a simple
// equality check instead of a separate mapping table.
enum class WordCountPeriod
{
    Day,
    Week,
    Month
};

// On-disk JSON keys -- fixed English tokens, part of the file format. Must
// never change with the active language.
QString wordCountMetricToString(WordCountMetric metric);
WordCountMetric wordCountMetricFromString(const QString &str);
QString wordCountPeriodToString(WordCountPeriod period);
WordCountPeriod wordCountPeriodFromString(const QString &str);

// User-facing labels, through the language system.
class WordCountI18n
{
    Q_DECLARE_TR_FUNCTIONS(WordCountI18n)

public:
    static QString metricDisplayName(WordCountMetric metric);
    // Plural-ish label for an axis/tooltip, e.g. "words", "characters".
    static QString metricUnitLabel(WordCountMetric metric);
    static QString periodDisplayName(WordCountPeriod period);
};
