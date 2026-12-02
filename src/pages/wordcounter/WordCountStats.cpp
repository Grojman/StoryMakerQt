#include "WordCountStats.h"

#include "../../models/items/WordCountSample.h"

#include <QLocale>

namespace {

// Latest sample's totalCharacters with date() <= asOf, 0 if none (before
// the book's first ever recorded sample).
int totalAsOf(const QVector<WordCountSample> &samples, const QDate &asOf)
{
    int total = 0;
    QDate bestDate;
    for (const WordCountSample &sample : samples) {
        if (sample.date() <= asOf && (!bestDate.isValid() || sample.date() > bestDate)) {
            bestDate = sample.date();
            total = sample.totalCharacters();
        }
    }
    return total;
}

int deltaBetween(const QVector<WordCountSample> &samples, const QDate &exclusiveStart, const QDate &inclusiveEnd)
{
    return totalAsOf(samples, inclusiveEnd) - totalAsOf(samples, exclusiveStart);
}

// Same as totalAsOf(), for the real word total. 0 before the book's first
// sample; nullopt if the sample that applies has no recorded word count.
std::optional<int> wordsAsOf(const QVector<WordCountSample> &samples, const QDate &asOf)
{
    const WordCountSample *best = nullptr;
    for (const WordCountSample &sample : samples) {
        if (sample.date() <= asOf && (!best || sample.date() > best->date()))
            best = &sample;
    }
    if (!best)
        return 0;
    if (!best->hasWords())
        return std::nullopt;
    return best->totalWords();
}

std::optional<int> wordsDeltaBetween(const QVector<WordCountSample> &samples, const QDate &exclusiveStart,
                                      const QDate &inclusiveEnd)
{
    const auto end = wordsAsOf(samples, inclusiveEnd);
    const auto start = wordsAsOf(samples, exclusiveStart);
    if (!end || !start)
        return std::nullopt;
    return *end - *start;
}

struct Bucket
{
    QString label;
    QDate start;
    QDate end; // inclusive
};

QVector<Bucket> dayBuckets(const QDate &today)
{
    // dayOfWeek(): 1=Monday..7=Sunday -- so this always lands on the
    // Monday of today's week, whatever day today is.
    const QDate monday = today.addDays(-(today.dayOfWeek() - 1));

    QVector<Bucket> buckets;
    buckets.reserve(7);
    for (int i = 0; i < 7; ++i) {
        const QDate date = monday.addDays(i);
        buckets.append({ date.toString(QStringLiteral("ddd d")), date, date });
    }
    return buckets;
}

QVector<Bucket> weekBuckets(const QDate &today)
{
    const int daysInMonth = QDate(today.year(), today.month(), 1).daysInMonth();
    static constexpr int kStarts[4] = { 1, 8, 15, 22 };

    QVector<Bucket> buckets;
    buckets.reserve(4);
    for (int i = 0; i < 4; ++i) {
        const int startDay = kStarts[i];
        const int endDay = (i == 3) ? daysInMonth : kStarts[i + 1] - 1;
        buckets.append({ QStringLiteral("%1-%2").arg(startDay).arg(endDay),
                          QDate(today.year(), today.month(), startDay),
                          QDate(today.year(), today.month(), qMin(endDay, daysInMonth)) });
    }
    return buckets;
}

QVector<Bucket> monthBuckets(const QDate &today)
{
    QVector<Bucket> buckets;
    buckets.reserve(12);
    for (int month = 1; month <= 12; ++month) {
        const QDate start(today.year(), month, 1);
        buckets.append({ start.toString(QStringLiteral("MMM")), start, start.addMonths(1).addDays(-1) });
    }
    return buckets;
}

QVector<Bucket> bucketsFor(WordCountPeriod bucket, const QDate &today)
{
    switch (bucket) {
    case WordCountPeriod::Day:   return dayBuckets(today);
    case WordCountPeriod::Week:  return weekBuckets(today);
    case WordCountPeriod::Month: return monthBuckets(today);
    }
    return {};
}

}

QVector<WordCountStatsPoint> WordCountStats::buildPoints(const QVector<WordCountSample> &samples, WordCountPeriod bucket)
{
    const QDate today = QDate::currentDate();

    QVector<WordCountStatsPoint> points;
    for (const Bucket &b : bucketsFor(bucket, today)) {
        WordCountStatsPoint point;
        point.label = b.label;
        if (b.start <= today) {
            const QDate effectiveEnd = qMin(b.end, today);
            point.characters = deltaBetween(samples, b.start.addDays(-1), effectiveEnd);
            point.words = wordsDeltaBetween(samples, b.start.addDays(-1), effectiveEnd);
        }
        points.append(point);
    }
    return points;
}

QString WordCountStats::rangeLabel(WordCountPeriod bucket)
{
    const QDate today = QDate::currentDate();

    switch (bucket) {
    case WordCountPeriod::Day: {
        const QDate monday = today.addDays(-(today.dayOfWeek() - 1));
        const QDate sunday = monday.addDays(6);
        return tr("This Week (%1 - %2)").arg(monday.toString(QStringLiteral("MMM d")),
                                              sunday.toString(QStringLiteral("MMM d")));
    }
    case WordCountPeriod::Week:
        return QLocale::system().toString(today, QStringLiteral("MMMM yyyy"));
    case WordCountPeriod::Month:
        return QString::number(today.year());
    }
    return QString();
}

int WordCountStats::charactersOn(const QVector<WordCountSample> &samples, QDate date)
{
    return deltaBetween(samples, date.addDays(-1), date);
}

std::optional<int> WordCountStats::wordsOn(const QVector<WordCountSample> &samples, QDate date)
{
    return wordsDeltaBetween(samples, date.addDays(-1), date);
}

double WordCountStats::convert(double amount, WordCountMetric from, WordCountMetric to,
                                double charsPerWord, double charsPerPage)
{
    auto toChars = [&](double value, WordCountMetric metric) -> double {
        switch (metric) {
        case WordCountMetric::Characters: return value;
        case WordCountMetric::Words:      return value * charsPerWord;
        case WordCountMetric::Pages:      return value * charsPerPage;
        }
        return value;
    };
    auto fromChars = [&](double chars, WordCountMetric metric) -> double {
        switch (metric) {
        case WordCountMetric::Characters: return chars;
        case WordCountMetric::Words:      return charsPerWord > 0.0 ? chars / charsPerWord : chars;
        case WordCountMetric::Pages:      return charsPerPage > 0.0 ? chars / charsPerPage : chars;
        }
        return chars;
    };
    return fromChars(toChars(amount, from), to);
}
