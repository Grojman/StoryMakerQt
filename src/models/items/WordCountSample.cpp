#include "WordCountSample.h"

WordCountSample::WordCountSample(QDate date, int totalCharacters, int totalWords)
    : m_date(std::move(date))
    , m_totalCharacters(totalCharacters)
    , m_totalWords(totalWords)
{
}

QJsonObject WordCountSample::toJson() const
{
    QJsonObject json;
    json["date"] = m_date.toString(Qt::ISODate);
    json["totalCharacters"] = m_totalCharacters;
    if (hasWords())
        json["totalWords"] = m_totalWords;
    return json;
}

WordCountSample WordCountSample::fromJson(const QJsonObject &json)
{
    return WordCountSample(QDate::fromString(json["date"].toString(), Qt::ISODate),
                            json["totalCharacters"].toInt(),
                            json["totalWords"].toInt(kWordsNotRecorded));
}
