#pragma once

#include "../BookElement.h"

#include <QVector>

// Which pin on another note this note is connected to.
class ConnectionInfo
{
public:
    ConnectionInfo() = default;
    ConnectionInfo(QString connector, int targetId);

    const QString &connector() const { return m_connector; }
    void setConnector(QString connector) { m_connector = std::move(connector); }

    int targetId() const { return m_targetId; }
    void setTargetId(int targetId) { m_targetId = targetId; }

    QJsonObject toJson() const;
    static ConnectionInfo fromJson(const QJsonObject &json);

private:
    QString m_connector;
    int m_targetId = -1;
};

class Connection
{
public:
    Connection() = default;
    Connection(QString key, ConnectionInfo value);

    const QString &key() const { return m_key; }
    void setKey(QString key) { m_key = std::move(key); }

    const ConnectionInfo &value() const { return m_value; }
    void setValue(ConnectionInfo value) { m_value = std::move(value); }

    QJsonObject toJson() const;
    static Connection fromJson(const QJsonObject &json);

private:
    QString m_key;
    ConnectionInfo m_value;
};

// All notes are stored together in a single "notes.json" collection.
class Note : public BookElement
{
public:
    Note() = default;
    Note(int id, QString name);

    const QString &color() const { return m_color; }
    void setColor(QString color) { m_color = std::move(color); }

    // Position on the notes board as a fraction of the board's on-screen
    // size at the time it was last placed there (0.0-1.0 typically, but not
    // clamped -- a note dragged to an edge can end up slightly outside that
    // range). Deliberately *not* raw pixels: NotesPage re-derives each
    // note's actual on-screen position as xFraction()/yFraction() times its
    // view's current size, every time that view resizes, so the board's
    // rough layout survives being opened at a different window size instead
    // of every note staying pinned to the same absolute pixel spot (which
    // could push notes placed near an edge off-screen entirely). Only
    // *position* scales this way -- a note's own size/text stays natural
    // pixel size regardless of window size, see NoteItem.
    double xFraction() const { return m_xFraction; }
    void setXFraction(double xFraction) { m_xFraction = xFraction; }

    double yFraction() const { return m_yFraction; }
    void setYFraction(double yFraction) { m_yFraction = yFraction; }

    // Manual override of the note's on-screen size (raw pixels, like
    // NoteItem's natural content-fit size -- see xFraction()'s doc on why
    // size, unlike position, is never fraction-scaled). -1 (the default)
    // means "never manually resized" -- NoteItem keeps auto-fitting to its
    // text. Set only when the user drags a NoteItem corner handle.
    double width() const { return m_width; }
    void setWidth(double width) { m_width = width; }

    double height() const { return m_height; }
    void setHeight(double height) { m_height = height; }

    const QVector<Connection> &connections() const { return m_connections; }
    void setConnections(QVector<Connection> connections) { m_connections = std::move(connections); }

    QJsonObject toJson() const override;
    static Note fromJson(const QJsonObject &json);

private:
    QString m_color = QStringLiteral("#FFFFFF");
    double m_xFraction = 0.0;
    double m_yFraction = 0.0;
    double m_width = -1.0;
    double m_height = -1.0;
    QVector<Connection> m_connections;
};
