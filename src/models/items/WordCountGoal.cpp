#include "WordCountGoal.h"

WordCountGoal::WordCountGoal(int id, WordCountMetric metric, int amount, WordCountPeriod period)
    : m_id(id)
    , m_metric(metric)
    , m_amount(amount)
    , m_period(period)
{
}

QJsonObject WordCountGoal::toJson() const
{
    QJsonObject json;
    json["id"] = m_id;
    json["metric"] = wordCountMetricToString(m_metric);
    json["amount"] = m_amount;
    json["period"] = wordCountPeriodToString(m_period);
    return json;
}

WordCountGoal WordCountGoal::fromJson(const QJsonObject &json)
{
    return WordCountGoal(json["id"].toInt(),
                          wordCountMetricFromString(json["metric"].toString()),
                          json["amount"].toInt(),
                          wordCountPeriodFromString(json["period"].toString()));
}
