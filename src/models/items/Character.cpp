#include "Character.h"

#include <QJsonArray>

Character::Character(int id, QString name)
    : BookElement(id, std::move(name))
{
}

QJsonObject Character::toJson() const
{
    QJsonObject json = baseFields();

    QJsonArray tags;
    for (const QString &tag : m_tags)
        tags.append(tag);
    json["tags"] = tags;

    json["imagePath"] = m_imagePath;
    json["description"] = m_description;
    json["personality"] = m_personality;
    json["objectives"] = m_objectives;

    QJsonArray data;
    for (const DataEntry &entry : m_data)
        data.append(entry.toJson());
    json["data"] = data;

    return json;
}

Character Character::fromJson(const QJsonObject &json)
{
    Character character(json["id"].toInt(), json["name"].toString());

    QStringList tags;
    for (const QJsonValue &tag : json["tags"].toArray())
        tags.append(tag.toString());
    character.setTags(std::move(tags));

    character.setImagePath(json["imagePath"].toString());
    character.setDescription(json["description"].toString());
    character.setPersonality(json["personality"].toString());
    character.setObjectives(json["objectives"].toString());

    QVector<DataEntry> data;
    for (const QJsonValue &entry : json["data"].toArray())
        data.append(DataEntry::fromJson(entry.toObject()));
    character.setData(std::move(data));

    return character;
}
