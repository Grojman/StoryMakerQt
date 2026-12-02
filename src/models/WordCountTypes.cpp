#include "WordCountTypes.h"

QString wordCountMetricToString(WordCountMetric metric)
{
    switch (metric) {
    case WordCountMetric::Characters: return QStringLiteral("CHARACTERS");
    case WordCountMetric::Words:      return QStringLiteral("WORDS");
    case WordCountMetric::Pages:      return QStringLiteral("PAGES");
    }
    return QStringLiteral("WORDS");
}

WordCountMetric wordCountMetricFromString(const QString &str)
{
    if (str == QStringLiteral("CHARACTERS")) return WordCountMetric::Characters;
    if (str == QStringLiteral("PAGES"))      return WordCountMetric::Pages;
    return WordCountMetric::Words;
}

QString wordCountPeriodToString(WordCountPeriod period)
{
    switch (period) {
    case WordCountPeriod::Day:   return QStringLiteral("DAY");
    case WordCountPeriod::Week:  return QStringLiteral("WEEK");
    case WordCountPeriod::Month: return QStringLiteral("MONTH");
    }
    return QStringLiteral("DAY");
}

WordCountPeriod wordCountPeriodFromString(const QString &str)
{
    if (str == QStringLiteral("WEEK"))  return WordCountPeriod::Week;
    if (str == QStringLiteral("MONTH")) return WordCountPeriod::Month;
    return WordCountPeriod::Day;
}

QString WordCountI18n::metricDisplayName(WordCountMetric metric)
{
    switch (metric) {
    case WordCountMetric::Characters: return tr("Characters");
    case WordCountMetric::Words:      return tr("Words");
    case WordCountMetric::Pages:      return tr("Pages");
    }
    return tr("Words");
}

QString WordCountI18n::metricUnitLabel(WordCountMetric metric)
{
    switch (metric) {
    case WordCountMetric::Characters: return tr("characters");
    case WordCountMetric::Words:      return tr("words");
    case WordCountMetric::Pages:      return tr("pages");
    }
    return tr("words");
}

QString WordCountI18n::periodDisplayName(WordCountPeriod period)
{
    switch (period) {
    case WordCountPeriod::Day:   return tr("Day");
    case WordCountPeriod::Week:  return tr("Week");
    case WordCountPeriod::Month: return tr("Month");
    }
    return tr("Day");
}
