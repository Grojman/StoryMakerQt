#pragma once

#include <QDate>
#include <QJsonObject>

// One recorded data point: the manuscript's total character count (summed
// across every Book::items() entry's BookItem::reviewContent()) as of the
// end of `date`. See BookSession::recordWordCountSample(), the only writer
// of these -- WordCounterPage/WordCountStats only ever read this
// collection, deriving any period's "characters written" as the difference
// between the samples bracketing it (see WordCountStats.h) rather than
// storing a delta directly, so nothing here ever needs recomputing if a
// gap day (book not opened that day) turns up, and nothing depends on the
// chars-per-word/chars-per-page ratio settings, which can change freely
// without invalidating history.
class WordCountSample
{
public:
    WordCountSample() = default;
    WordCountSample(QDate date, int totalCharacters, int totalWords = kWordsNotRecorded);

    const QDate &date() const { return m_date; }

    int totalCharacters() const { return m_totalCharacters; }
    void setTotalCharacters(int totalCharacters) { m_totalCharacters = totalCharacters; }

    // The manuscript's real word count that day (see TextStats), or
    // kWordsNotRecorded for a sample written before words were counted --
    // those can only be estimated from totalCharacters().
    static constexpr int kWordsNotRecorded = -1;
    int totalWords() const { return m_totalWords; }
    void setTotalWords(int totalWords) { m_totalWords = totalWords; }
    bool hasWords() const { return m_totalWords != kWordsNotRecorded; }

    QJsonObject toJson() const;
    static WordCountSample fromJson(const QJsonObject &json);

private:
    QDate m_date;
    int m_totalCharacters = 0;
    int m_totalWords = kWordsNotRecorded;
};
