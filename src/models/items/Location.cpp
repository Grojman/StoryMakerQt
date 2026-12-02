#include "Location.h"

#include <QJsonArray>

Location::Location(int id, QString name)
    : BookElement(id, std::move(name))
{
}

QJsonObject Location::toJson() const
{
    QJsonObject json = baseFields();

    QJsonArray tags;
    for (const QString &tag : m_tags)
        tags.append(tag);
    json["tags"] = tags;

    json["imagePath"] = m_imagePath;
    json["description"] = m_description;

    QJsonArray data;
    for (const DataEntry &entry : m_data)
        data.append(entry.toJson());
    json["data"] = data;

    return json;
}

Location Location::fromJson(const QJsonObject &json)
{
    Location location(json["id"].toInt(), json["name"].toString());

    QStringList tags;
    for (const QJsonValue &tag : json["tags"].toArray())
        tags.append(tag.toString());
    location.setTags(std::move(tags));

    location.setImagePath(json["imagePath"].toString());
    location.setDescription(json["description"].toString());

    QVector<DataEntry> data;
    for (const QJsonValue &entry : json["data"].toArray())
        data.append(DataEntry::fromJson(entry.toObject()));
    location.setData(std::move(data));

    return location;
}
