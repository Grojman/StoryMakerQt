#pragma once

#include <QCoreApplication>
#include <QJsonObject>
#include <QString>

enum class TimeUnit
{
    Seconds,
    Minutes,
    Hours,
    Days,
    Weeks,
    Months,
    Years
};

// On-disk JSON key for a TimeUnit -- fixed English tokens, part of the file
// format. Must never change with the active language.
QString timeUnitToString(TimeUnit unit);
TimeUnit timeUnitFromString(const QString &str);

// A duration or a point in the book's chronology, e.g. "3 Days".
class TimeValue
{
    Q_DECLARE_TR_FUNCTIONS(TimeValue)

public:
    TimeValue() = default;
    TimeValue(int value, TimeUnit unit);

    int value() const { return m_value; }
    void setValue(int value) { m_value = value; }

    TimeUnit unit() const { return m_unit; }
    void setUnit(TimeUnit unit) { m_unit = unit; }

    // Common base unit for comparing/laying out TimeValues that may use
    // different units (e.g. one event's "3 Weeks" duration against
    // another's "10 Days" position) -- see ChronologyPage/TimelineWidget,
    // the only current callers. Months/years use a fixed 30/365-day
    // approximation; the book's chronology has no real calendar to anchor
    // to, so this is a deliberate, documented simplification rather than an
    // attempt at real calendar arithmetic.
    double toSeconds() const;

    QJsonObject toJson() const;
    static TimeValue fromJson(const QJsonObject &json);

private:
    int m_value = 0;
    TimeUnit m_unit = TimeUnit::Days;
};

// User-facing label for a TimeUnit -- goes through the language system.
QString timeUnitDisplayName(TimeUnit unit);
