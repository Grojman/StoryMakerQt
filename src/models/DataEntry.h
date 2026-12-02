#pragma once

#include <QJsonObject>
#include <QString>

// A single custom key/value field a writer attaches to a Character or
// Location (e.g. "Eye color" -> "Green").
class DataEntry
{
public:
    DataEntry() = default;
    DataEntry(int id, QString key, QString value);

    int id() const { return m_id; }

    const QString &key() const { return m_key; }
    void setKey(QString key) { m_key = std::move(key); }

    const QString &value() const { return m_value; }
    void setValue(QString value) { m_value = std::move(value); }

    QJsonObject toJson() const;
    static DataEntry fromJson(const QJsonObject &json);

private:
    int m_id = 0;
    QString m_key;
    QString m_value;
};
