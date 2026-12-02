#include "LegacyProjectImporter.h"

#include "../../models/Book.h"
#include "../../models/CoverPage.h"
#include "../../models/DataEntry.h"
#include "../../models/TimeValue.h"
#include "../../models/items/Chapter.h"
#include "../../models/items/Character.h"
#include "../../models/items/ChronologyEvent.h"
#include "../../models/items/Location.h"
#include "../../models/items/Note.h"
#include "../../models/items/Subplot.h"
#include "../../pages/workbench/WorkbenchStorage.h"
#include "../booksession/BookSession.h"
#include "../bookfileservice/BookFileService.h"
#include "../../widgets/RichTextShortcuts.h"

#include <quazip/JlCompress.h>

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QSet>
#include <QTemporaryDir>
#include <QTextDocument>
#include <QVector>

#include <algorithm>

namespace {

// --- Old on-disk format constants (ProyectManager.cs) -----------------

const QString kValuesSeparator = QStringLiteral("⟐");   // '⟐', between a header's own fields
const QString kElementsSeparator = QStringLiteral("⟑"); // '⟑', between headers in one group

// Old chunk filenames (MainWindowVM.cs's ChunkProcessor registrations) --
// deliberately not all the same as the GroupID name (NOTES -> "notesboard",
// PLOTS -> "plotboard").
const QString kChaptersChunkFile = QStringLiteral("chapters");
const QString kCharactersChunkFile = QStringLiteral("characters");
const QString kLocationsChunkFile = QStringLiteral("locations");
const QString kNotesChunkFile = QStringLiteral("notesboard");
const QString kChronologyChunkFile = QStringLiteral("chronology");
const QString kPlotsChunkFile = QStringLiteral("plotboard");
const QString kWorkbenchChunkFile = QStringLiteral("workbench");

// One writer never had a fixed canvas size to record note positions
// against (the old app's MainWindow was always WindowState="Maximized"),
// so old Note.Left/Top are raw, unscaled pixels with no frame of
// reference. The new format wants xFraction/yFraction relative to
// whatever size the notes board happens to be on screen. There is no
// exact conversion; this is a fixed, documented assumption used only to
// put imported notes in roughly the right relative spot -- they are
// freely draggable afterward.
constexpr double kLegacyBoardReferenceWidth = 1600.0;
constexpr double kLegacyBoardReferenceHeight = 900.0;

// --- Legacy metadata file parsing --------------------------------------

struct LegacyHeader
{
    int id = 0;
    QStringList fields;
};

struct LegacyMetadata
{
    QHash<QString, QVector<LegacyHeader>> groups; // key: GroupID name, e.g. "CHAPTERS"
    QHash<QString, QString> scalars;               // key: MetadataID name, e.g. "TITLE"
};

// Mirrors ProyectManager.ReadMetadataFile(): one line per GroupID (a list of
// headers) or per scalar MetadataID, "//"-separated key/value. Only the
// group/scalar names this importer actually uses are collected; anything
// else (FILES, SETTINGS, WORDCOUNTER, the LAST_OPENED_* cursor metadata...)
// is silently ignored, same as it would be if this app just never read it.
LegacyMetadata parseLegacyMetadata(const QString &text)
{
    static const QSet<QString> kGroupNames = {
        QStringLiteral("CHAPTERS"), QStringLiteral("CHARACTERS"), QStringLiteral("LOCATIONS"),
        QStringLiteral("NOTES"), QStringLiteral("CHRONOLOGY"), QStringLiteral("PLOTS"),
        QStringLiteral("WORKBENCH"),
    };
    static const QSet<QString> kScalarNames = {
        QStringLiteral("TITLE"), QStringLiteral("PDF_SETTINGS"),
    };

    LegacyMetadata result;

    const QStringList lines = text.split(QLatin1Char('\n'));
    for (QString line : lines) {
        if (line.endsWith(QLatin1Char('\r')))
            line.chop(1);
        if (line.isEmpty())
            continue;

        const int sep = line.indexOf(QStringLiteral("//"));
        if (sep < 0)
            continue;
        const QString key = line.left(sep);
        const QString value = line.mid(sep + 2);

        if (kGroupNames.contains(key)) {
            QVector<LegacyHeader> headers;
            const QStringList entries = value.split(kElementsSeparator);
            for (const QString &entry : entries) {
                if (entry.isEmpty())
                    continue;
                const QStringList parts = entry.split(kValuesSeparator);
                if (parts.isEmpty())
                    continue;
                bool ok = false;
                const int id = parts.first().toInt(&ok);
                if (!ok)
                    continue;
                LegacyHeader header;
                header.id = id;
                header.fields = parts.mid(1);
                headers.append(header);
            }
            std::sort(headers.begin(), headers.end(),
                      [](const LegacyHeader &a, const LegacyHeader &b) { return a.id < b.id; });
            result.groups.insert(key, headers);
        } else if (kScalarNames.contains(key)) {
            result.scalars.insert(key, value);
        }
    }

    return result;
}

// --- Legacy chunk file parsing -----------------------------------------

// Splits one chunk's raw text into the field values its GroupID's fixed
// header tokens (e.g. "[S]:", "[N]:", "[C]:" for chapters) delimit --
// mirrors DataParser.SplitChunk(), except a missing header degrades to an
// empty field instead of throwing: this importer is best-effort, not a
// strict validator of a file it doesn't control the origin of.
QStringList splitLegacyChunk(QString text, const QStringList &headers)
{
    text.replace(QStringLiteral("\r\n"), QStringLiteral(" "));
    text.replace(QLatin1Char('\n'), QLatin1Char(' '));
    text.replace(QLatin1Char('\r'), QLatin1Char(' '));

    QStringList values;
    values.reserve(headers.size());
    for (int i = 0; i < headers.size(); ++i) {
        const int start = text.indexOf(headers[i]);
        if (start < 0) {
            values.append(QString());
            continue;
        }
        const int valueStart = start + headers[i].size();
        int valueEnd = (i + 1 < headers.size()) ? text.indexOf(headers[i + 1], valueStart) : -1;
        if (valueEnd < 0)
            valueEnd = text.size();
        values.append(text.mid(valueStart, valueEnd - valueStart));
    }
    return values;
}

// Reads one legacy chunk file (raw UTF-8 content back-to-back, followed by
// a trailing "|id:offset-id:offset-..." pointer table -- see
// ChunkProcessor.cs) and returns each entry's fields, split per `headers`,
// keyed by id. '|' and the pointer table itself are pure ASCII, so slicing
// on raw bytes (rather than decoded QString indices) is what keeps this
// correct in the presence of multi-byte UTF-8 chunk content.
QHash<int, QStringList> readLegacyChunks(const QString &chunkFilePath, const QStringList &headers)
{
    QHash<int, QStringList> result;

    QFile file(chunkFilePath);
    if (!file.open(QIODevice::ReadOnly))
        return result;

    const QByteArray raw = file.readAll();
    if (raw.isEmpty())
        return result;

    const int pipeIndex = raw.lastIndexOf('|');
    if (pipeIndex < 0)
        return result;

    const QByteArray contentBytes = raw.left(pipeIndex);
    const QString pointerString = QString::fromLatin1(raw.mid(pipeIndex + 1));
    if (pointerString.isEmpty())
        return result;

    struct Pointer
    {
        int id;
        quint32 offset;
    };
    QVector<Pointer> pointers;
    const QStringList pairs = pointerString.split(QLatin1Char('-'));
    for (const QString &pair : pairs) {
        const QStringList kv = pair.split(QLatin1Char(':'));
        if (kv.size() != 2)
            continue;
        bool idOk = false;
        bool offsetOk = false;
        const int id = kv[0].toInt(&idOk);
        const quint32 offset = kv[1].toUInt(&offsetOk);
        if (idOk && offsetOk)
            pointers.append({id, offset});
    }

    for (int i = 0; i < pointers.size(); ++i) {
        const quint32 start = pointers[i].offset;
        const quint32 end = (i + 1 < pointers.size()) ? pointers[i + 1].offset
                                                        : static_cast<quint32>(contentBytes.size());
        if (start > static_cast<quint32>(contentBytes.size()) || end < start)
            continue;
        const QByteArray chunkBytes = contentBytes.mid(static_cast<int>(start), static_cast<int>(end - start));
        result.insert(pointers[i].id, splitLegacyChunk(QString::fromUtf8(chunkBytes), headers));
    }

    return result;
}

// --- Small field-level converters ---------------------------------------

// Old contenteditable HTML -> this app's Markdown storage, via the same
// QTextDocument round-trip already chosen for the editor itself (see
// docs/decisions.md) -- reused here rather than a second HTML->Markdown
// path just for import.
QString htmlToMarkdownForImport(const QString &html)
{
    if (html.trimmed().isEmpty())
        return QString();
    QTextDocument doc;
    doc.setHtml(html);
    return escapeMarkdownAngleBracketHazard(doc.toMarkdown()).trimmed();
}

Chapter::State legacyChapterState(const QString &token)
{
    if (token == QStringLiteral("STARTED"))
        return Chapter::State::Started;
    if (token == QStringLiteral("PENDING_REVISION"))
        return Chapter::State::PendingRevision;
    if (token == QStringLiteral("FINISHED"))
        return Chapter::State::Finished;
    return Chapter::State::NotStarted;
}

// Old TimeValue serializes (System.Text.Json, no custom naming policy or
// enum converter registered anywhere in the old app) as
// {"Value": <int>, "Unit": <int 0-6>}, and TimeUnit's old and new C++ enum
// declare their members in the exact same order (Seconds..Years), so the
// raw ordinal maps directly with no lookup table.
TimeValue parseLegacyTimeValue(const QString &json)
{
    const QJsonObject obj = QJsonDocument::fromJson(json.toUtf8()).object();
    const int value = obj.value(QStringLiteral("Value")).toInt(0);
    const int unit = qBound(0, obj.value(QStringLiteral("Unit")).toInt(3), 6);
    return TimeValue(value, static_cast<TimeUnit>(unit));
}

QStringList parseLegacyTags(const QString &json)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    if (!doc.isArray())
        return {};
    QStringList tags;
    for (const QJsonValue &value : doc.array())
        tags.append(value.toString());
    return tags;
}

QVector<DataEntry> parseLegacyDataEntries(const QString &json)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    if (!doc.isArray())
        return {};
    QVector<DataEntry> entries;
    for (const QJsonValue &value : doc.array()) {
        const QJsonObject obj = value.toObject();
        entries.append(DataEntry(obj.value(QStringLiteral("Id")).toInt(),
                                  obj.value(QStringLiteral("Key")).toString(),
                                  obj.value(QStringLiteral("Value")).toString()));
    }
    return entries;
}

QVector<Connection> parseLegacyConnections(const QString &json)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    if (!doc.isArray())
        return {};
    QVector<Connection> connections;
    for (const QJsonValue &value : doc.array()) {
        const QJsonObject obj = value.toObject();
        const QJsonObject infoObj = obj.value(QStringLiteral("Value")).toObject();
        connections.append(Connection(obj.value(QStringLiteral("Key")).toString(),
                                       ConnectionInfo(infoObj.value(QStringLiteral("Connector")).toString(),
                                                       infoObj.value(QStringLiteral("Id")).toInt(-1))));
    }
    return connections;
}

void copyDirectoryRecursively(const QString &sourceDir, const QString &destDir)
{
    QDir().mkpath(destDir);
    const QDir srcRoot(sourceDir);
    QDirIterator it(sourceDir, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString srcFile = it.next();
        const QString relativePath = srcRoot.relativeFilePath(srcFile);
        const QString destFile = destDir + QLatin1Char('/') + relativePath;
        QDir().mkpath(QFileInfo(destFile).absolutePath());
        QFile::copy(srcFile, destFile);
    }
}

} // namespace

LegacyProjectImporter::Result LegacyProjectImporter::import(const QString &legacyBkfPath,
                                                              const QString &destinationBkfPath,
                                                              BookFileService &bookFileService) const
{
    Result result;

    if (!QFile::exists(legacyBkfPath)) {
        result.errorMessage = tr("The selected file does not exist.");
        return result;
    }

    QTemporaryDir extractDir;
    if (!extractDir.isValid() || JlCompress::extractDir(legacyBkfPath, extractDir.path()).isEmpty()) {
        result.errorMessage = tr("\"%1\" could not be opened -- it may not be a valid StoryMaker book.")
            .arg(QFileInfo(legacyBkfPath).fileName());
        return result;
    }
    const QString root = extractDir.path();

    const QString metadataPath = root + QStringLiteral("/metadata");
    QFile metadataFile(metadataPath);
    if (!metadataFile.open(QIODevice::ReadOnly)) {
        result.errorMessage = tr("\"%1\" does not look like an old-format StoryMaker book (no metadata file).")
            .arg(QFileInfo(legacyBkfPath).fileName());
        return result;
    }
    const LegacyMetadata metadata = parseLegacyMetadata(QString::fromUtf8(metadataFile.readAll()));
    metadataFile.close();

    // --- Title / author / cover / about, from MetadataID.TITLE and the
    // PDF_SETTINGS export-settings blob (populated lazily by the old app --
    // may simply be absent for a book that was never exported). ---
    QString title = metadata.scalars.value(QStringLiteral("TITLE"));
    if (title.isEmpty())
        title = QFileInfo(legacyBkfPath).completeBaseName();

    QString author;
    QString about;
    QString coverSourcePath;
    if (metadata.scalars.contains(QStringLiteral("PDF_SETTINGS"))) {
        const QJsonObject pdfSettings =
            QJsonDocument::fromJson(metadata.scalars.value(QStringLiteral("PDF_SETTINGS")).toUtf8()).object();
        author = pdfSettings.value(QStringLiteral("Author")).toString();
        about = pdfSettings.value(QStringLiteral("About")).toString();
        coverSourcePath = pdfSettings.value(QStringLiteral("CoverPath")).toString();
    }

    if (!bookFileService.createBook(destinationBkfPath, title, author)) {
        result.errorMessage = tr("Could not create \"%1\" -- a file may already exist there.")
            .arg(QFileInfo(destinationBkfPath).fileName());
        return result;
    }

    const auto session = bookFileService.openBook(destinationBkfPath);
    if (!session) {
        result.errorMessage = tr("The new book could not be opened after creating it.");
        return result;
    }

    auto bookSession = BookSession::load(bookFileService, *session);
    if (!bookSession) {
        result.errorMessage = tr("The new book's contents could not be loaded after creating it.");
        bookFileService.closeBook(session->sessionId);
        return result;
    }

    Book &book = bookSession->book();
    if (!about.isEmpty())
        book.setAbout(htmlToMarkdownForImport(about));

    // --- Images: old app kept a free-form folder tree under imgs/ inside
    // the zip (created lazily -- may not exist at all). Character/Location
    // ImagePath values are paths relative to that root; the new format's
    // shared "images" pool works the same way, so copying 1:1 preserving
    // relative paths keeps every existing ImagePath string valid unchanged. ---
    const QString legacyImagesRoot = root + QStringLiteral("/imgs");
    const QString newImagesRoot = session->contentDir + QLatin1Char('/') + BookFileService::kImagesDirName;
    if (QDir(legacyImagesRoot).exists())
        copyDirectoryRecursively(legacyImagesRoot, newImagesRoot);

    if (!coverSourcePath.isEmpty()) {
        if (QFile::exists(coverSourcePath)) {
            const QString destName = QStringLiteral("cover.") + QFileInfo(coverSourcePath).suffix();
            const QString destPath = newImagesRoot + QLatin1Char('/') + destName;
            QDir().mkpath(newImagesRoot);
            QFile::remove(destPath);
            if (QFile::copy(coverSourcePath, destPath)) {
                CoverPage cover;
                cover.setImagePath(destName);
                book.setCover(std::move(cover));
            } else {
                result.warnings << tr("The cover image could not be copied and was skipped.");
            }
        } else {
            result.warnings << tr("The cover image could not be found at its original location "
                                   "(\"%1\") and was skipped.").arg(coverSourcePath);
        }
    }

    // --- Chapters ---
    {
        static const QStringList kHeaders = {QStringLiteral("[S]:"), QStringLiteral("[N]:"), QStringLiteral("[C]:")};
        const QHash<int, QStringList> chunks = readLegacyChunks(root + QLatin1Char('/') + kChaptersChunkFile, kHeaders);
        for (const LegacyHeader &header : metadata.groups.value(QStringLiteral("CHAPTERS"))) {
            Chapter chapter(header.id, header.fields.value(0));
            chapter.setState(legacyChapterState(header.fields.value(1)));
            chapter.setDuration(parseLegacyTimeValue(header.fields.value(2)));
            chapter.setPosition(parseLegacyTimeValue(header.fields.value(3)));
            // The old app always plotted every chapter on the chronology
            // page -- there was no per-chapter opt-out -- so this preserves
            // that behavior under the new explicit flag.
            chapter.setIncludedInChronology(true);

            const QStringList fields = chunks.value(header.id);
            chapter.setSummary(htmlToMarkdownForImport(fields.value(0)));
            chapter.setNotes(htmlToMarkdownForImport(fields.value(1)));
            chapter.setContent(htmlToMarkdownForImport(fields.value(2)));

            book.items().push_back(std::make_unique<Chapter>(std::move(chapter)));
        }
    }

    // --- Characters ---
    {
        static const QStringList kHeaders = {QStringLiteral("[I]:"), QStringLiteral("[D]:"), QStringLiteral("[P]:"),
                                              QStringLiteral("[O]:"), QStringLiteral("[T]:")};
        const QHash<int, QStringList> chunks = readLegacyChunks(root + QLatin1Char('/') + kCharactersChunkFile, kHeaders);
        for (const LegacyHeader &header : metadata.groups.value(QStringLiteral("CHARACTERS"))) {
            Character character(header.id, header.fields.value(0));
            character.setTags(parseLegacyTags(header.fields.value(1)));

            const QStringList fields = chunks.value(header.id);
            character.setImagePath(fields.value(0));
            character.setDescription(htmlToMarkdownForImport(fields.value(1)));
            character.setPersonality(htmlToMarkdownForImport(fields.value(2)));
            character.setObjectives(htmlToMarkdownForImport(fields.value(3)));
            character.setData(parseLegacyDataEntries(fields.value(4)));

            book.characters().append(std::move(character));
        }
    }

    // --- Locations ---
    {
        static const QStringList kHeaders = {QStringLiteral("[I]:"), QStringLiteral("[D]:"), QStringLiteral("[T]:")};
        const QHash<int, QStringList> chunks = readLegacyChunks(root + QLatin1Char('/') + kLocationsChunkFile, kHeaders);
        for (const LegacyHeader &header : metadata.groups.value(QStringLiteral("LOCATIONS"))) {
            Location location(header.id, header.fields.value(0));
            location.setTags(parseLegacyTags(header.fields.value(1)));

            const QStringList fields = chunks.value(header.id);
            location.setImagePath(fields.value(0));
            location.setDescription(htmlToMarkdownForImport(fields.value(1)));
            location.setData(parseLegacyDataEntries(fields.value(2)));

            book.locations().append(std::move(location));
        }
    }

    // --- Notes ---
    {
        static const QStringList kHeaders = {QStringLiteral("[C]:"), QStringLiteral("[L]:"), QStringLiteral("[T]:"),
                                              QStringLiteral("[U]:")};
        const QHash<int, QStringList> chunks = readLegacyChunks(root + QLatin1Char('/') + kNotesChunkFile, kHeaders);
        bool anyNotes = false;
        for (const LegacyHeader &header : metadata.groups.value(QStringLiteral("NOTES"))) {
            anyNotes = true;
            // The old board had no fixed reference size to record positions
            // against -- see kLegacyBoardReferenceWidth/Height above.
            Note note(header.id, htmlToMarkdownForImport(header.fields.value(0)));

            const QStringList fields = chunks.value(header.id);
            if (!fields.value(0).isEmpty())
                note.setColor(fields.value(0));
            note.setXFraction(fields.value(1).toDouble() / kLegacyBoardReferenceWidth);
            note.setYFraction(fields.value(2).toDouble() / kLegacyBoardReferenceHeight);
            note.setConnections(parseLegacyConnections(fields.value(3)));

            book.notes().append(std::move(note));
        }
        if (anyNotes) {
            result.warnings << tr("Note positions are approximate -- the old format stored raw pixel "
                                   "coordinates with no fixed frame of reference.");
        }
    }

    // --- Chronology events ---
    {
        static const QStringList kHeaders = {QStringLiteral("[D]:"), QStringLiteral("[P]:")};
        const QHash<int, QStringList> chunks = readLegacyChunks(root + QLatin1Char('/') + kChronologyChunkFile, kHeaders);
        for (const LegacyHeader &header : metadata.groups.value(QStringLiteral("CHRONOLOGY"))) {
            ChronologyEvent event(header.id, header.fields.value(0));

            const QStringList fields = chunks.value(header.id);
            event.setDuration(parseLegacyTimeValue(fields.value(0)));
            event.setPosition(parseLegacyTimeValue(fields.value(1)));

            book.chronology().append(std::move(event));
        }
    }

    // --- Plots: old app always stored the manuscript's main plot as
    // subplots[0] with a hardcoded empty title, distinguished only by that
    // position (see Book::mainPlotSummary()'s own doc comment on why the
    // new model gives it a real field instead) -- so the first PLOTS header,
    // if any, becomes the main plot and the rest become real subplots. ---
    {
        static const QStringList kHeaders = {QStringLiteral("[S]:")};
        const QHash<int, QStringList> chunks = readLegacyChunks(root + QLatin1Char('/') + kPlotsChunkFile, kHeaders);
        const QVector<LegacyHeader> plotHeaders = metadata.groups.value(QStringLiteral("PLOTS"));
        for (int i = 0; i < plotHeaders.size(); ++i) {
            const LegacyHeader &header = plotHeaders[i];
            const QString summary = htmlToMarkdownForImport(chunks.value(header.id).value(0));
            if (i == 0) {
                book.setMainPlotSummary(summary);
            } else {
                Subplot subplot(header.id, header.fields.value(0));
                subplot.setSummary(summary);
                book.subplots().append(std::move(subplot));
            }
        }
    }

    // --- Workbench: real files/folders, not a JSON collection -- rebuild
    // the tree directly under the new session's workbench directory via
    // WorkbenchStorage instead of touching Book at all. Ids are processed
    // in ascending order, which is also creation order in the old app (new
    // ids were always 1 + the current max across the whole group), so a
    // folder's WorkbenchStorage path is always known by the time any of its
    // children are processed. ---
    {
        static const QStringList kHeaders = {QStringLiteral("[S]:")};
        const QHash<int, QStringList> chunks = readLegacyChunks(root + QLatin1Char('/') + kWorkbenchChunkFile, kHeaders);

        WorkbenchStorage storage(session->contentDir + QLatin1Char('/') + BookFileService::kWorkbenchDirName);
        storage.ensureRootExists();

        QHash<int, QString> newPathById;
        for (const LegacyHeader &header : metadata.groups.value(QStringLiteral("WORKBENCH"))) {
            const int parentId = header.fields.value(0).toInt();
            const QString filename = header.fields.value(1);
            const bool isFolder = header.fields.value(2) == QStringLiteral("folder");
            const QString parentDir = newPathById.value(parentId, storage.rootDir());

            if (isFolder) {
                if (const auto entry = storage.createFolder(parentDir, filename))
                    newPathById.insert(header.id, entry->path);
            } else {
                if (const auto entry = storage.createFile(parentDir, filename)) {
                    newPathById.insert(header.id, entry->path);
                    storage.writeContent(entry->path, htmlToMarkdownForImport(chunks.value(header.id).value(0)));
                }
            }
        }
    }

    bookSession->markDirty();
    if (!bookSession->save()) {
        result.errorMessage = tr("The imported book could not be saved.");
        bookSession->close();
        return result;
    }
    bookSession->close();

    result.success = true;
    return result;
}
