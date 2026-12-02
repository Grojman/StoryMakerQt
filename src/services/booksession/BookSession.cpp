#include "BookSession.h"

#include "../../models/TextStats.h"
#include "../../models/items/Chapter.h"
#include "../../models/items/Character.h"
#include "../../models/items/ChronologyEvent.h"
#include "../../models/items/Interstitial.h"
#include "../../models/items/Location.h"
#include "../../models/items/Note.h"
#include "../../models/items/FieldTemplate.h"
#include "../../models/items/Subplot.h"
#include "../../models/items/WordCountGoal.h"
#include "../../models/items/WordCountSample.h"

#include <QDate>
#include <QJsonArray>
#include <QSet>

#include <algorithm>

BookSession::BookSession(BookFileService &fileService, BookFileService::Session fileSession, Book book)
    : m_fileService(fileService)
    , m_fileSession(std::move(fileSession))
    , m_settings(m_fileSession.contentDir)
    , m_book(std::move(book))
{
}

std::unique_ptr<BookSession> BookSession::load(BookFileService &fileService,
                                                const BookFileService::Session &fileSession)
{
    const auto bookJson = fileService.readBookJson(fileSession.contentDir);
    if (!bookJson)
        return nullptr;

    Book book = Book::fromJson(*bookJson);

    for (const Book::ItemRef &ref : book.loadedItemOrder()) {
        const auto itemJson = fileService.readManuscriptItem(fileSession.contentDir, ref.id);
        if (!itemJson)
            continue;

        const QString filePath = QStringLiteral("%1/%2.json")
            .arg(QLatin1String(BookFileService::kManuscriptDirName))
            .arg(ref.id);

        if (ref.type == QStringLiteral("chapter"))
            book.items().push_back(std::make_unique<Chapter>(Chapter::fromJson(*itemJson, filePath)));
        else if (ref.type == QStringLiteral("interstitial"))
            book.items().push_back(std::make_unique<Interstitial>(Interstitial::fromJson(*itemJson, filePath)));
    }

    if (const auto charactersJson = fileService.readCollection(fileSession.contentDir, BookFileService::kCharactersFileName)) {
        QVector<Character> characters;
        characters.reserve(charactersJson->size());
        for (const QJsonValue &value : *charactersJson)
            characters.append(Character::fromJson(value.toObject()));
        book.characters() = std::move(characters);
    }

    if (const auto locationsJson = fileService.readCollection(fileSession.contentDir, BookFileService::kLocationsFileName)) {
        QVector<Location> locations;
        locations.reserve(locationsJson->size());
        for (const QJsonValue &value : *locationsJson)
            locations.append(Location::fromJson(value.toObject()));
        book.locations() = std::move(locations);
    }

    if (const auto notesJson = fileService.readCollection(fileSession.contentDir, BookFileService::kNotesFileName)) {
        QVector<Note> notes;
        notes.reserve(notesJson->size());
        for (const QJsonValue &value : *notesJson)
            notes.append(Note::fromJson(value.toObject()));
        book.notes() = std::move(notes);
    }

    if (const auto chronologyJson = fileService.readCollection(fileSession.contentDir, BookFileService::kChronologyFileName)) {
        QVector<ChronologyEvent> chronology;
        chronology.reserve(chronologyJson->size());
        for (const QJsonValue &value : *chronologyJson)
            chronology.append(ChronologyEvent::fromJson(value.toObject()));
        book.chronology() = std::move(chronology);
    }

    if (const auto subplotsJson = fileService.readCollection(fileSession.contentDir, BookFileService::kSubplotsFileName)) {
        QVector<Subplot> subplots;
        subplots.reserve(subplotsJson->size());
        for (const QJsonValue &value : *subplotsJson)
            subplots.append(Subplot::fromJson(value.toObject()));
        book.subplots() = std::move(subplots);
    }

    if (const auto goalsJson = fileService.readCollection(fileSession.contentDir, BookFileService::kWordCountGoalsFileName)) {
        QVector<WordCountGoal> goals;
        goals.reserve(goalsJson->size());
        for (const QJsonValue &value : *goalsJson)
            goals.append(WordCountGoal::fromJson(value.toObject()));
        book.wordCountGoals() = std::move(goals);
    }

    if (const auto historyJson = fileService.readCollection(fileSession.contentDir, BookFileService::kWordCountHistoryFileName)) {
        QVector<WordCountSample> history;
        history.reserve(historyJson->size());
        for (const QJsonValue &value : *historyJson)
            history.append(WordCountSample::fromJson(value.toObject()));
        book.wordCountHistory() = std::move(history);
    }

    if (const auto characterTemplatesJson = fileService.readCollection(fileSession.contentDir, BookFileService::kCharacterTemplatesFileName)) {
        QVector<FieldTemplate> templates;
        templates.reserve(characterTemplatesJson->size());
        for (const QJsonValue &value : *characterTemplatesJson)
            templates.append(FieldTemplate::fromJson(value.toObject()));
        book.characterTemplates() = std::move(templates);
    }

    if (const auto locationTemplatesJson = fileService.readCollection(fileSession.contentDir, BookFileService::kLocationTemplatesFileName)) {
        QVector<FieldTemplate> templates;
        templates.reserve(locationTemplatesJson->size());
        for (const QJsonValue &value : *locationTemplatesJson)
            templates.append(FieldTemplate::fromJson(value.toObject()));
        book.locationTemplates() = std::move(templates);
    }

    auto session = std::unique_ptr<BookSession>(new BookSession(fileService, fileSession, std::move(book)));
    session->recordWordCountSample();
    return session;
}

void BookSession::markDirty()
{
    if (!m_dirty) {
        m_dirty = true;
        emit dirtyChanged(true);
    }
    emit changed();
}

bool BookSession::save()
{
    const QString &contentDir = m_fileSession.contentDir;

    if (!m_fileService.writeBookJson(contentDir, m_book.toJson()))
        return false;

    QSet<int> currentIds;
    for (const auto &item : m_book.items()) {
        currentIds.insert(item->id());
        if (!m_fileService.writeManuscriptItem(contentDir, item->id(), item->toJson()))
            return false;
    }

    for (int id : m_fileService.manuscriptItemIdsOnDisk(contentDir)) {
        if (!currentIds.contains(id))
            m_fileService.deleteManuscriptItem(contentDir, id);
    }

    QJsonArray charactersJson;
    for (const Character &character : m_book.characters())
        charactersJson.append(character.toJson());
    if (!m_fileService.writeCollection(contentDir, BookFileService::kCharactersFileName, charactersJson))
        return false;

    QJsonArray locationsJson;
    for (const Location &location : m_book.locations())
        locationsJson.append(location.toJson());
    if (!m_fileService.writeCollection(contentDir, BookFileService::kLocationsFileName, locationsJson))
        return false;

    QJsonArray notesJson;
    for (const Note &note : m_book.notes())
        notesJson.append(note.toJson());
    if (!m_fileService.writeCollection(contentDir, BookFileService::kNotesFileName, notesJson))
        return false;

    QJsonArray chronologyJson;
    for (const ChronologyEvent &event : m_book.chronology())
        chronologyJson.append(event.toJson());
    if (!m_fileService.writeCollection(contentDir, BookFileService::kChronologyFileName, chronologyJson))
        return false;

    QJsonArray subplotsJson;
    for (const Subplot &subplot : m_book.subplots())
        subplotsJson.append(subplot.toJson());
    if (!m_fileService.writeCollection(contentDir, BookFileService::kSubplotsFileName, subplotsJson))
        return false;

    QJsonArray wordCountGoalsJson;
    for (const WordCountGoal &goal : m_book.wordCountGoals())
        wordCountGoalsJson.append(goal.toJson());
    if (!m_fileService.writeCollection(contentDir, BookFileService::kWordCountGoalsFileName, wordCountGoalsJson))
        return false;

    QJsonArray wordCountHistoryJson;
    for (const WordCountSample &sample : m_book.wordCountHistory())
        wordCountHistoryJson.append(sample.toJson());
    if (!m_fileService.writeCollection(contentDir, BookFileService::kWordCountHistoryFileName, wordCountHistoryJson))
        return false;

    QJsonArray characterTemplatesJson;
    for (const FieldTemplate &tmpl : m_book.characterTemplates())
        characterTemplatesJson.append(tmpl.toJson());
    if (!m_fileService.writeCollection(contentDir, BookFileService::kCharacterTemplatesFileName, characterTemplatesJson))
        return false;

    QJsonArray locationTemplatesJson;
    for (const FieldTemplate &tmpl : m_book.locationTemplates())
        locationTemplatesJson.append(tmpl.toJson());
    if (!m_fileService.writeCollection(contentDir, BookFileService::kLocationTemplatesFileName, locationTemplatesJson))
        return false;

    if (!m_fileService.saveBook(m_fileSession.sessionId, m_fileSession.sourcePath))
        return false;

    if (m_dirty) {
        m_dirty = false;
        emit dirtyChanged(false);
    }
    return true;
}

int BookSession::allocateItemId() const
{
    int maxId = 0;
    for (const auto &item : m_book.items())
        maxId = std::max(maxId, item->id());
    return maxId + 1;
}

int BookSession::allocateCharacterId() const
{
    int maxId = 0;
    for (const Character &character : m_book.characters())
        maxId = std::max(maxId, character.id());
    return maxId + 1;
}

int BookSession::allocateLocationId() const
{
    int maxId = 0;
    for (const Location &location : m_book.locations())
        maxId = std::max(maxId, location.id());
    return maxId + 1;
}

int BookSession::allocateNoteId() const
{
    int maxId = 0;
    for (const Note &note : m_book.notes())
        maxId = std::max(maxId, note.id());
    return maxId + 1;
}

int BookSession::allocateChronologyId() const
{
    int maxId = 0;
    for (const ChronologyEvent &event : m_book.chronology())
        maxId = std::max(maxId, event.id());
    return maxId + 1;
}

int BookSession::allocateSubplotId() const
{
    int maxId = 0;
    for (const Subplot &subplot : m_book.subplots())
        maxId = std::max(maxId, subplot.id());
    return maxId + 1;
}

int BookSession::allocateWordCountGoalId() const
{
    int maxId = 0;
    for (const WordCountGoal &goal : m_book.wordCountGoals())
        maxId = std::max(maxId, goal.id());
    return maxId + 1;
}

int BookSession::wordCountOf(int itemId)
{
    for (const auto &item : m_book.items()) {
        if (item->id() != itemId)
            continue;

        const QString content = item->reviewContent();
        CachedWordCount &cached = m_wordCountCache[itemId];
        if (cached.content.isNull() || cached.content != content) {
            cached.content = content;
            cached.words = TextStats::countWordsInMarkdown(content);
        }
        return cached.words;
    }

    m_wordCountCache.remove(itemId);
    return 0;
}

int BookSession::totalWordCount()
{
    int total = 0;
    for (const auto &item : m_book.items())
        total += wordCountOf(item->id());
    return total;
}

void BookSession::recordWordCountSample()
{
    int total = 0;
    for (const auto &item : m_book.items())
        total += item->reviewContent().size();
    const int totalWords = totalWordCount();

    const QDate today = QDate::currentDate();
    QVector<WordCountSample> &history = m_book.wordCountHistory();

    for (WordCountSample &sample : history) {
        if (sample.date() == today) {
            sample.setTotalCharacters(total);
            sample.setTotalWords(totalWords);
            return;
        }
    }

    history.append(WordCountSample(today, total, totalWords));
    std::sort(history.begin(), history.end(),
              [](const WordCountSample &a, const WordCountSample &b) { return a.date() < b.date(); });
}

int BookSession::allocateCharacterTemplateId() const
{
    int maxId = 0;
    for (const FieldTemplate &tmpl : m_book.characterTemplates())
        maxId = std::max(maxId, tmpl.id());
    return maxId + 1;
}

int BookSession::allocateLocationTemplateId() const
{
    int maxId = 0;
    for (const FieldTemplate &tmpl : m_book.locationTemplates())
        maxId = std::max(maxId, tmpl.id());
    return maxId + 1;
}

void BookSession::close()
{
    m_fileService.closeBook(m_fileSession.sessionId);
}
