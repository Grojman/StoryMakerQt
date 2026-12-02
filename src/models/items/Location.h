#pragma once

#include "../BookElement.h"
#include "../DataEntry.h"

#include <QStringList>
#include <QVector>

// All locations are stored together in a single "locations.json" collection.
class Location : public BookElement
{
public:
    Location() = default;
    Location(int id, QString name);

    const QStringList &tags() const { return m_tags; }
    void setTags(QStringList tags) { m_tags = std::move(tags); }

    const QString &imagePath() const { return m_imagePath; }
    void setImagePath(QString imagePath) { m_imagePath = std::move(imagePath); }

    const QString &description() const { return m_description; }
    void setDescription(QString description) { m_description = std::move(description); }

    const QVector<DataEntry> &data() const { return m_data; }
    void setData(QVector<DataEntry> data) { m_data = std::move(data); }

    QJsonObject toJson() const override;
    static Location fromJson(const QJsonObject &json);

private:
    QStringList m_tags;
    QString m_imagePath;
    QString m_description;
    QVector<DataEntry> m_data;
};
