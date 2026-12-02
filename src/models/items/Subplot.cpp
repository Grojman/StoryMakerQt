#include "Subplot.h"

#include <QJsonArray>

QString subplotStatusToString(Subplot::Status status)
{
    switch (status) {
    case Subplot::Status::Planned:    return QStringLiteral("PLANNED");
    case Subplot::Status::InProgress: return QStringLiteral("IN_PROGRESS");
    case Subplot::Status::Resolved:   return QStringLiteral("RESOLVED");
    case Subplot::Status::Abandoned:  return QStringLiteral("ABANDONED");
    }
    return QStringLiteral("PLANNED");
}

Subplot::Status subplotStatusFromString(const QString &str)
{
    if (str == QStringLiteral("IN_PROGRESS")) return Subplot::Status::InProgress;
    if (str == QStringLiteral("RESOLVED"))    return Subplot::Status::Resolved;
    if (str == QStringLiteral("ABANDONED"))   return Subplot::Status::Abandoned;
    return Subplot::Status::Planned;
}

QString subplotStatusDisplayName(Subplot::Status status)
{
    switch (status) {
    case Subplot::Status::Planned:    return Subplot::tr("Planned");
    case Subplot::Status::InProgress: return Subplot::tr("In Progress");
    case Subplot::Status::Resolved:   return Subplot::tr("Resolved");
    case Subplot::Status::Abandoned:  return Subplot::tr("Abandoned");
    }
    return Subplot::tr("Planned");
}

QColor subplotStatusColor(Subplot::Status status, const Theme &theme)
{
    switch (status) {
    case Subplot::Status::Planned:    return theme.accents.danger;
    case Subplot::Status::InProgress: return theme.accents.warning;
    case Subplot::Status::Resolved:   return theme.accents.success;
    case Subplot::Status::Abandoned:  return theme.accents.info;
    }
    return theme.accents.danger;
}

Subplot::Subplot(int id, QString name)
    : BookElement(id, std::move(name))
{
}

QJsonObject Subplot::toJson() const
{
    QJsonObject json = baseFields();
    json["summary"] = m_summary;
    json["status"] = subplotStatusToString(m_status);

    QJsonArray linkedCharacters;
    for (int characterId : m_linkedCharacterIds)
        linkedCharacters.append(characterId);
    json["linkedCharacterIds"] = linkedCharacters;

    return json;
}

Subplot Subplot::fromJson(const QJsonObject &json)
{
    Subplot subplot(json["id"].toInt(), json["name"].toString());
    subplot.setSummary(json["summary"].toString());
    subplot.setStatus(subplotStatusFromString(json["status"].toString()));

    QVector<int> linkedCharacters;
    for (const QJsonValue &value : json["linkedCharacterIds"].toArray())
        linkedCharacters.append(value.toInt());
    subplot.setLinkedCharacterIds(std::move(linkedCharacters));

    return subplot;
}
