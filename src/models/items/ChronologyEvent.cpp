#include "ChronologyEvent.h"

ChronologyEvent::ChronologyEvent(int id, QString name)
    : BookElement(id, std::move(name))
{
}

QJsonObject ChronologyEvent::toJson() const
{
    QJsonObject json = baseFields();
    json["duration"] = m_duration.toJson();
    json["position"] = m_position.toJson();
    return json;
}

ChronologyEvent ChronologyEvent::fromJson(const QJsonObject &json)
{
    ChronologyEvent event(json["id"].toInt(), json["name"].toString());
    event.setDuration(TimeValue::fromJson(json["duration"].toObject()));
    event.setPosition(TimeValue::fromJson(json["position"].toObject()));
    return event;
}
