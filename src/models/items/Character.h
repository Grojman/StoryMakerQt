#pragma once

#include "../BookElement.h"
#include "../DataEntry.h"

#include <QStringList>
#include <QVector>

// All characters are stored together in a single "characters.json" collection.
class Character : public BookElement
{
public:
    Character() = default;
    Character(int id, QString name);

    const QStringList &tags() const { return m_tags; }
    void setTags(QStringList tags) { m_tags = std::move(tags); }

    const QString &imagePath() const { return m_imagePath; }
    void setImagePath(QString imagePath) { m_imagePath = std::move(imagePath); }

    const QString &description() const { return m_description; }
    void setDescription(QString description) { m_description = std::move(description); }

    const QString &personality() const { return m_personality; }
    void setPersonality(QString personality) { m_personality = std::move(personality); }

    const QString &objectives() const { return m_objectives; }
    void setObjectives(QString objectives) { m_objectives = std::move(objectives); }

    const QVector<DataEntry> &data() const { return m_data; }
    void setData(QVector<DataEntry> data) { m_data = std::move(data); }

    QJsonObject toJson() const override;
    static Character fromJson(const QJsonObject &json);

private:
    QStringList m_tags;
    QString m_imagePath;
    QString m_description;
    QString m_personality;
    QString m_objectives;
    QVector<DataEntry> m_data;
};
