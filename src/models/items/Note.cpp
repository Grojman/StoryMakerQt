#include "Note.h"

#include <QJsonArray>

ConnectionInfo::ConnectionInfo(QString connector, int targetId)
    : m_connector(std::move(connector))
    , m_targetId(targetId)
{
}

QJsonObject ConnectionInfo::toJson() const
{
    QJsonObject json;
    json["connector"] = m_connector;
    json["targetId"] = m_targetId;
    return json;
}

ConnectionInfo ConnectionInfo::fromJson(const QJsonObject &json)
{
    return ConnectionInfo(json["connector"].toString(), json["targetId"].toInt(-1));
}

Connection::Connection(QString key, ConnectionInfo value)
    : m_key(std::move(key))
    , m_value(std::move(value))
{
}

QJsonObject Connection::toJson() const
{
    QJsonObject json;
    json["key"] = m_key;
    json["value"] = m_value.toJson();
    return json;
}

Connection Connection::fromJson(const QJsonObject &json)
{
    return Connection(json["key"].toString(), ConnectionInfo::fromJson(json["value"].toObject()));
}

Note::Note(int id, QString name)
    : BookElement(id, std::move(name))
{
}

QJsonObject Note::toJson() const
{
    QJsonObject json = baseFields();
    json["color"] = m_color;
    json["x"] = m_xFraction;
    json["y"] = m_yFraction;
    json["width"] = m_width;
    json["height"] = m_height;

    QJsonArray connections;
    for (const Connection &connection : m_connections)
        connections.append(connection.toJson());
    json["connections"] = connections;

    return json;
}

Note Note::fromJson(const QJsonObject &json)
{
    Note note(json["id"].toInt(), json["name"].toString());
    note.setColor(json["color"].toString(QStringLiteral("#FFFFFF")));
    note.setXFraction(json["x"].toDouble());
    note.setYFraction(json["y"].toDouble());
    note.setWidth(json["width"].toDouble(-1.0));
    note.setHeight(json["height"].toDouble(-1.0));

    QVector<Connection> connections;
    for (const QJsonValue &connection : json["connections"].toArray())
        connections.append(Connection::fromJson(connection.toObject()));
    note.setConnections(std::move(connections));

    return note;
}
