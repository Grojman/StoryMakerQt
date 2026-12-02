#pragma once

#include "AppVersion.h"
#include "BookItem.h"
#include "CoverPage.h"
#include "items/Character.h"
#include "items/ChronologyEvent.h"
#include "items/FieldTemplate.h"
#include "items/Interstitial.h"
#include "items/Location.h"
#include "items/Note.h"
#include "items/Subplot.h"
#include "items/WordCountGoal.h"
#include "items/WordCountSample.h"

#include <QDateTime>
#include <QJsonObject>
#include <QString>
#include <QVector>

#include <memory>
#include <vector>

// The whole in-memory project: its own metadata plus every element in it.
//
// toJson()/fromJson() only cover this top-level metadata (title, author,
// createdAt, appVersion) -- it is what gets written to "book.json" at the
// root of a saved book. The collections below (chapters, characters, ...)
// are persisted as their own separate files by BookFileService, not folded
// into this object's JSON.
class Book
{
public:
    Book() = default;
    Book(QString title, QString author);

    const QString &title() const { return m_title; }
    void setTitle(QString title) { m_title = std::move(title); }

    const QString &author() const { return m_author; }
    void setAuthor(QString author) { m_author = std::move(author); }

    const QDateTime &createdAt() const { return m_createdAt; }
    void setCreatedAt(QDateTime createdAt) { m_createdAt = std::move(createdAt); }

    // Format/app version the book was last saved with.
    const QString &appVersion() const { return m_appVersion; }
    void setAppVersion(QString appVersion) { m_appVersion = std::move(appVersion); }

    // Exactly one per book, not part of the manuscript sequence -- see CoverPage.
    const CoverPage &cover() const { return m_cover; }
    void setCover(CoverPage cover) { m_cover = std::move(cover); }

    // Book blurb/description -- singleton, like title()/author(), not
    // manuscript content. The C# app only ever had this as an export
    // setting (PdfSettings.About) with no real model behind it; an EPUB
    // "about" page was written to expect it and never implemented
    // (EpubConverter.cs's CreateAboutSection threw NotImplementedException).
    const QString &about() const { return m_about; }
    void setAbout(QString about) { m_about = std::move(about); }

    // The manuscript's central throughline -- singleton, like title()/
    // author(), not one of the subplots() collection. The C# app's
    // reference design instead stored this as subplots[0] with a hardcoded
    // empty title, distinguished only by its position -- a fragile
    // convention (nothing stopped it from being deleted or reordered away).
    // Modeling it as its own field removes that footgun entirely, and lets
    // it carry a Subplot::Status too (see PlotsPage) without needing a
    // fake title or id.
    const QString &mainPlotSummary() const { return m_mainPlotSummary; }
    void setMainPlotSummary(QString summary) { m_mainPlotSummary = std::move(summary); }

    Subplot::Status mainPlotStatus() const { return m_mainPlotStatus; }
    void setMainPlotStatus(Subplot::Status status) { m_mainPlotStatus = status; }

    QJsonObject toJson() const;
    static Book fromJson(const QJsonObject &json);

    // Manuscript content in reading order: Chapter and Interstitial today,
    // but any future BookItem subclass can be mixed into the same sequence.
    std::vector<std::unique_ptr<BookItem>> &items() { return m_items; }
    const std::vector<std::unique_ptr<BookItem>> &items() const { return m_items; }

    // Moves the item at `from` to sit at index `to` (both into items(),
    // both already-valid indices), shifting everything between them --
    // std::vector::insert/erase semantics, not a swap. Used by drag-and-drop
    // reordering. Does not call renumberParts() itself -- see that
    // function's own docs on when callers must.
    void moveItem(int from, int to);

    // One entry in itemOrder()/the "items" array toJson() writes to
    // book.json: enough to know, before any per-item file has been read,
    // which concrete BookItem subclass (via BookItem::storageType()) and
    // which id belongs at this position. Resolving that into a real object
    // is a future loading pipeline's job -- see loadedItemOrder().
    struct ItemRef
    {
        QString type;
        int id = 0;
    };

    // items()'s current reading order, projected into ItemRefs -- always
    // derived fresh from items(), never cached, so it can never drift out
    // of sync with it. This is what toJson() writes as book.json's "items".
    QVector<ItemRef> itemOrder() const;

    // What fromJson() parsed out of book.json's "items" array: the
    // intended reading order, before any per-item file has actually been
    // read. A future loading pipeline resolves each entry (via
    // BookFileService's session content dir and the naming convention for
    // that storageType()) into a real object and appends it to items(), in
    // this order. Empty for a book that was not loaded via fromJson(), and
    // stale (ignore it) once items() has actually been populated --
    // itemOrder() reflects reality from that point on, this does not.
    const QVector<ItemRef> &loadedItemOrder() const { return m_loadedItemOrder; }

    // Recomputes the title of every Kind::Part interstitial in items(), in
    // reading order, as tr("Part %1") -- N is always this item's position
    // among Part-kind items alone, never user-editable (see
    // Interstitial::setKind()). Call this after adding/removing/reordering
    // items, or after changing any Interstitial's kind to or from Part --
    // nothing does this automatically on mutation, items() is a plain
    // mutable vector like every other collection on this class.
    //
    // This is the one place Book is deliberately aware of a concrete
    // BookItem subclass: every generic operation (storage, JSON) stays
    // fully polymorphic through BookItem's own virtuals, but part
    // numbering is inherently an Interstitial-specific rule that only
    // something holding the full ordered sequence can compute.
    void renumberParts();

    QVector<Character> &characters() { return m_characters; }
    const QVector<Character> &characters() const { return m_characters; }

    // Reusable custom-field presets applied from CharactersPage/
    // LocationsPage (see FieldTemplate) -- managed from SettingsPage's
    // Templates category, not from either of those pages directly.
    QVector<FieldTemplate> &characterTemplates() { return m_characterTemplates; }
    const QVector<FieldTemplate> &characterTemplates() const { return m_characterTemplates; }

    QVector<FieldTemplate> &locationTemplates() { return m_locationTemplates; }
    const QVector<FieldTemplate> &locationTemplates() const { return m_locationTemplates; }

    QVector<Location> &locations() { return m_locations; }
    const QVector<Location> &locations() const { return m_locations; }

    QVector<Note> &notes() { return m_notes; }
    const QVector<Note> &notes() const { return m_notes; }

    QVector<ChronologyEvent> &chronology() { return m_chronology; }
    const QVector<ChronologyEvent> &chronology() const { return m_chronology; }

    QVector<Subplot> &subplots() { return m_subplots; }
    const QVector<Subplot> &subplots() const { return m_subplots; }

    // Recurring writing targets set on WordCounterPage -- see WordCountGoal.
    QVector<WordCountGoal> &wordCountGoals() { return m_wordCountGoals; }
    const QVector<WordCountGoal> &wordCountGoals() const { return m_wordCountGoals; }

    // Daily character-count history driving WordCounterPage's graph -- see
    // WordCountSample and BookSession::recordWordCountSample(), the only
    // writer. Always kept sorted by date() ascending.
    QVector<WordCountSample> &wordCountHistory() { return m_wordCountHistory; }
    const QVector<WordCountSample> &wordCountHistory() const { return m_wordCountHistory; }

private:
    QString m_title;
    QString m_author;
    QDateTime m_createdAt;
    QString m_appVersion = currentAppVersion();
    CoverPage m_cover;
    QString m_about;
    QString m_mainPlotSummary;
    Subplot::Status m_mainPlotStatus = Subplot::Status::Planned;

    std::vector<std::unique_ptr<BookItem>> m_items;
    QVector<ItemRef> m_loadedItemOrder;
    QVector<Character> m_characters;
    QVector<FieldTemplate> m_characterTemplates;
    QVector<FieldTemplate> m_locationTemplates;
    QVector<Location> m_locations;
    QVector<Note> m_notes;
    QVector<ChronologyEvent> m_chronology;
    QVector<Subplot> m_subplots;
    QVector<WordCountGoal> m_wordCountGoals;
    QVector<WordCountSample> m_wordCountHistory;
};
