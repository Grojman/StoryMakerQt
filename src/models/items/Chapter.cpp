#include "Chapter.h"

QString chapterStateToString(Chapter::State state)
{
    switch (state) {
    case Chapter::State::NotStarted:      return QStringLiteral("NOT_STARTED");
    case Chapter::State::Started:         return QStringLiteral("STARTED");
    case Chapter::State::PendingRevision: return QStringLiteral("PENDING_REVISION");
    case Chapter::State::Finished:        return QStringLiteral("FINISHED");
    }
    return QStringLiteral("NOT_STARTED");
}

Chapter::State chapterStateFromString(const QString &str)
{
    if (str == QStringLiteral("STARTED"))          return Chapter::State::Started;
    if (str == QStringLiteral("PENDING_REVISION"))  return Chapter::State::PendingRevision;
    if (str == QStringLiteral("FINISHED"))          return Chapter::State::Finished;
    return Chapter::State::NotStarted;
}

QString chapterStateDisplayName(Chapter::State state)
{
    switch (state) {
    case Chapter::State::NotStarted:      return Chapter::tr("Not Started");
    case Chapter::State::Started:         return Chapter::tr("Started");
    case Chapter::State::PendingRevision: return Chapter::tr("Pending Revision");
    case Chapter::State::Finished:        return Chapter::tr("Finished");
    }
    return Chapter::tr("Not Started");
}

QColor chapterStateColor(Chapter::State state, const Theme &theme)
{
    switch (state) {
    case Chapter::State::NotStarted:      return theme.accents.danger;
    case Chapter::State::Started:         return theme.accents.warning;
    case Chapter::State::PendingRevision: return theme.accents.info;
    case Chapter::State::Finished:        return theme.accents.success;
    }
    return theme.accents.danger;
}

Chapter::Chapter(int id, QString name, QString filePath)
    : BookItem(id, std::move(name), std::move(filePath))
{
}

QJsonObject Chapter::toJson() const
{
    QJsonObject json = baseFields();
    json["state"] = chapterStateToString(m_state);
    json["duration"] = m_duration.toJson();
    json["position"] = m_position.toJson();
    json["includedInChronology"] = m_includedInChronology;
    json["summary"] = m_summary;
    json["notes"] = m_notes;
    json["content"] = m_content;
    json["imagePath"] = m_imagePath;
    return json;
}

Chapter Chapter::fromJson(const QJsonObject &json, QString filePath)
{
    Chapter chapter(json["id"].toInt(), json["name"].toString(), std::move(filePath));
    chapter.setState(chapterStateFromString(json["state"].toString()));
    chapter.setDuration(TimeValue::fromJson(json["duration"].toObject()));
    chapter.setPosition(TimeValue::fromJson(json["position"].toObject()));
    chapter.setIncludedInChronology(json["includedInChronology"].toBool());
    chapter.setSummary(json["summary"].toString());
    chapter.setNotes(json["notes"].toString());
    chapter.setContent(json["content"].toString());
    chapter.setImagePath(json["imagePath"].toString());
    return chapter;
}
