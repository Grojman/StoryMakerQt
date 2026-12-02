#pragma once

#include "../BookItem.h"
#include "../TimeValue.h"
#include "../../services/thememanager/Theme.h"

#include <QCoreApplication>
#include <QColor>

// A chapter of the manuscript. Persisted as its own file (see BookItem);
// Content is the chapter's actual prose text.
class Chapter : public BookItem
{
    Q_DECLARE_TR_FUNCTIONS(Chapter)

public:
    enum class State
    {
        NotStarted,
        Started,
        PendingRevision,
        Finished
    };

    Chapter() = default;
    Chapter(int id, QString name, QString filePath = {});

    State state() const { return m_state; }
    void setState(State state) { m_state = state; }

    const TimeValue &duration() const { return m_duration; }
    void setDuration(TimeValue duration) { m_duration = std::move(duration); }

    const TimeValue &position() const { return m_position; }
    void setPosition(TimeValue position) { m_position = std::move(position); }

    // Whether this chapter has been given a place in the book's chronology
    // (see ChronologyPage). False by default -- a fresh chapter's
    // duration()/position() are meaningless zeros until the author
    // deliberately sets them, so the chronology page must not assume every
    // chapter belongs on its timeline just because it exists; only chapters
    // with this set to true (via the chapter editor) are ever placed there.
    bool includedInChronology() const { return m_includedInChronology; }
    void setIncludedInChronology(bool included) { m_includedInChronology = included; }

    const QString &summary() const { return m_summary; }
    void setSummary(QString summary) { m_summary = std::move(summary); }

    const QString &notes() const { return m_notes; }
    void setNotes(QString notes) { m_notes = std::move(notes); }

    const QString &content() const { return m_content; }
    void setContent(QString content) { m_content = std::move(content); }

    // Path into the book's shared images folder (see
    // BookFileService::kImagesDirName), empty if this chapter has none.
    const QString &imagePath() const { return m_imagePath; }
    void setImagePath(QString imagePath) { m_imagePath = std::move(imagePath); }

    QJsonObject toJson() const override;

    // filePath is not part of the JSON payload written into the chapter's own
    // file (that would be redundant with the path used to reach it), so it is
    // supplied separately by whatever discovered the file.
    static Chapter fromJson(const QJsonObject &json, QString filePath = {});

    QString storageType() const override { return QStringLiteral("chapter"); }

    QString reviewContent() const override { return m_content; }
    void setReviewContent(QString content) override { m_content = std::move(content); }

private:
    State m_state = State::NotStarted;
    TimeValue m_duration;
    TimeValue m_position;
    bool m_includedInChronology = false;
    QString m_summary;
    QString m_notes;
    QString m_content;
    QString m_imagePath;
};

// On-disk JSON key for a Chapter::State -- fixed English tokens, part of the
// file format (see the chunk/JSON storage notes on BookFileService). Must
// never change with the active language.
QString chapterStateToString(Chapter::State state);
Chapter::State chapterStateFromString(const QString &str);

// User-facing label for a chapter state (e.g. a status dropdown) -- goes
// through the language system via Chapter::tr(), unlike the pair above.
QString chapterStateDisplayName(Chapter::State state);

// Color for a chapter state (state badges/icons), from the active theme's
// semantic accents -- Theme::Accents exists specifically for this. Not
// started/started/pending revision/finished map to danger/warning/info/
// success respectively, so every state gets a distinct, theme-consistent
// color instead of relying on its name alone to be legible at a glance.
QColor chapterStateColor(Chapter::State state, const Theme &theme);
