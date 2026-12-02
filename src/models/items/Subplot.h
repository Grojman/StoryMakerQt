#pragma once

#include "../BookElement.h"
#include "../../services/thememanager/Theme.h"

#include <QCoreApplication>
#include <QColor>
#include <QVector>

// All subplots are stored together in a single "subplots.json" collection.
//
// Beyond a title/summary, a subplot tracks two things a novelist actually
// needs while juggling several threads across a manuscript: status() (so an
// "Idea" that never became "Resolved" is easy to spot instead of silently
// forgotten -- see PlotsPage's status filter/badge) and linkedCharacterIds()
// (which characters this thread belongs to, resolved against
// Book::characters() by id rather than free text, so renaming a character
// never desyncs it from the subplots that reference them -- see PlotsPage's
// "Characters involved" chip list, the same UI idiom as Character::tags()
// but backed by real ids instead of free-form strings).
class Subplot : public BookElement
{
    Q_DECLARE_TR_FUNCTIONS(Subplot)

public:
    enum class Status
    {
        Planned,
        InProgress,
        Resolved,
        Abandoned
    };

    Subplot() = default;
    Subplot(int id, QString name);

    const QString &summary() const { return m_summary; }
    void setSummary(QString summary) { m_summary = std::move(summary); }

    Status status() const { return m_status; }
    void setStatus(Status status) { m_status = status; }

    // Ids into Book::characters() -- see the class doc comment above.
    // Deliberately not validated against the live character list here (this
    // class knows nothing about Book); PlotsPage is responsible for
    // dropping any id that no longer resolves to a character (e.g. after a
    // deletion) before displaying or re-saving this list.
    const QVector<int> &linkedCharacterIds() const { return m_linkedCharacterIds; }
    void setLinkedCharacterIds(QVector<int> ids) { m_linkedCharacterIds = std::move(ids); }

    QJsonObject toJson() const override;
    static Subplot fromJson(const QJsonObject &json);

private:
    QString m_summary;
    Status m_status = Status::Planned;
    QVector<int> m_linkedCharacterIds;
};

// On-disk JSON key for a Subplot::Status -- fixed English tokens, part of
// the file format, same reasoning as chapterStateToString() (Chapter.h).
QString subplotStatusToString(Subplot::Status status);
Subplot::Status subplotStatusFromString(const QString &str);

// User-facing label for a subplot status, through the language system.
QString subplotStatusDisplayName(Subplot::Status status);

// Color for a subplot status (list icon/badge), from the active theme's
// semantic accents -- same idiom as chapterStateColor() (Chapter.h).
QColor subplotStatusColor(Subplot::Status status, const Theme &theme);
