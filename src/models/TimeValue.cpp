#include "TimeValue.h"

QString timeUnitToString(TimeUnit unit)
{
    switch (unit) {
    case TimeUnit::Seconds: return QStringLiteral("Seconds");
    case TimeUnit::Minutes: return QStringLiteral("Minutes");
    case TimeUnit::Hours:   return QStringLiteral("Hours");
    case TimeUnit::Days:    return QStringLiteral("Days");
    case TimeUnit::Weeks:   return QStringLiteral("Weeks");
    case TimeUnit::Months:  return QStringLiteral("Months");
    case TimeUnit::Years:   return QStringLiteral("Years");
    }
    return QStringLiteral("Days");
}

TimeUnit timeUnitFromString(const QString &str)
{
    if (str == QStringLiteral("Seconds")) return TimeUnit::Seconds;
    if (str == QStringLiteral("Minutes")) return TimeUnit::Minutes;
    if (str == QStringLiteral("Hours"))   return TimeUnit::Hours;
    if (str == QStringLiteral("Weeks"))   return TimeUnit::Weeks;
    if (str == QStringLiteral("Months"))  return TimeUnit::Months;
    if (str == QStringLiteral("Years"))   return TimeUnit::Years;
    return TimeUnit::Days;
}

QString timeUnitDisplayName(TimeUnit unit)
{
    switch (unit) {
    case TimeUnit::Seconds: return TimeValue::tr("Seconds");
    case TimeUnit::Minutes: return TimeValue::tr("Minutes");
    case TimeUnit::Hours:   return TimeValue::tr("Hours");
    case TimeUnit::Days:    return TimeValue::tr("Days");
    case TimeUnit::Weeks:   return TimeValue::tr("Weeks");
    case TimeUnit::Months:  return TimeValue::tr("Months");
    case TimeUnit::Years:   return TimeValue::tr("Years");
    }
    return TimeValue::tr("Days");
}

TimeValue::TimeValue(int value, TimeUnit unit)
    : m_value(value)
    , m_unit(unit)
{
}

double TimeValue::toSeconds() const
{
    constexpr double kMinute = 60.0;
    constexpr double kHour = 60.0 * kMinute;
    constexpr double kDay = 24.0 * kHour;
    constexpr double kWeek = 7.0 * kDay;
    constexpr double kMonth = 30.0 * kDay;
    constexpr double kYear = 365.0 * kDay;

    switch (m_unit) {
    case TimeUnit::Seconds: return m_value;
    case TimeUnit::Minutes: return m_value * kMinute;
    case TimeUnit::Hours:   return m_value * kHour;
    case TimeUnit::Days:    return m_value * kDay;
    case TimeUnit::Weeks:   return m_value * kWeek;
    case TimeUnit::Months:  return m_value * kMonth;
    case TimeUnit::Years:   return m_value * kYear;
    }
    return m_value * kDay;
}

QJsonObject TimeValue::toJson() const
{
    QJsonObject json;
    json["value"] = m_value;
    json["unit"] = timeUnitToString(m_unit);
    return json;
}

TimeValue TimeValue::fromJson(const QJsonObject &json)
{
    return TimeValue(json["value"].toInt(), timeUnitFromString(json["unit"].toString()));
}
