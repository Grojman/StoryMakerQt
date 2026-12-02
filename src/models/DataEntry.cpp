#include "DataEntry.h"

DataEntry::DataEntry(int id, QString key, QString value)
    : m_id(id)
    , m_key(std::move(key))
    , m_value(std::move(value))
{
}

QJsonObject DataEntry::toJson() const
{
    QJsonObject json;
    json["id"] = m_id;
    json["key"] = m_key;
    json["value"] = m_value;
    return json;
}

DataEntry DataEntry::fromJson(const QJsonObject &json)
{
    return DataEntry(json["id"].toInt(), json["key"].toString(), json["value"].toString());
}
