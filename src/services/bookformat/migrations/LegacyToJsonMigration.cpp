#include "LegacyToJsonMigration.h"

#include "../../../models/AppVersion.h"
#include "../../../pages/workbench/WorkbenchStorage.h"
#include "../../../widgets/RichTextShortcuts.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
#include <QTextDocument>
#include <QVector>

#include <algorithm>

namespace {

// --- Old on-disk format constants (ProyectManager.cs) -----------------

const QString kValuesSeparator = QStringLiteral("⟐");   // between a header's own fields
const QString kElementsSeparator = QStringLiteral("⟑"); // between headers in one group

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
const QString kLegacyImagesDir = QStringLiteral("imgs");

// The old writer never had a fixed canvas size to record note positions
// against (the old app's MainWindow was always WindowState="Maximized"),
// so old Note.Left/Top are raw, unscaled pixels with no frame of
// reference. Format 1 wants x/y as fractions of whatever size the notes
// board happens to be on screen. There is no exact conversion; this is a
// fixed, documented assumption used only to put notes in roughly the right
// relative spot -- they are freely draggable afterward.
constexpr double kLegacyBoardReferenceWidth = 1600.0;
constexpr double kLegacyBoardReferenceHeight = 900.0;

// --- Format 1, as first shipped ----------------------------------------

const QString kImagesDir = QStringLiteral("images");
const QString kManuscriptDir = QStringLiteral("chapters");
const QString kWorkbenchDir = QStringLiteral("workbench");
const QStringList kCollectionFiles = {
    QStringLiteral("characters.json"),      QStringLiteral("locations.json"),
    QStringLiteral("notes.json"),           QStringLiteral("chronology.json"),
    QStringLiteral("subplots.json"),        QStringLiteral("wordcountgoals.json"),
    QStringLiteral("wordcounthistory.json"), QStringLiteral("charactertemplates.json"),
    QStringLiteral("locationtemplates.json"),
};

// TimeUnit names in format 1, in the old app's enum order (Seconds..Years):
// the old ordinal indexes straight into this list.
const QStringList kTimeUnits = {
    QStringLiteral("Seconds"), QStringLiteral("Minutes"), QStringLiteral("Hours"), QStringLiteral("Days"),
    QStringLiteral("Weeks"),   QStringLiteral("Months"),  QStringLiteral("Years"),
};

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
// group/scalar names used here are collected; anything else (FILES,
// SETTINGS, WORDCOUNTER, the LAST_OPENED_* cursor metadata...) is dropped.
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
                bool ok = false;
                const int id = parts.first().toInt(&ok);
                if (!ok)
                    continue;
                headers.append({ id, parts.mid(1) });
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
// empty field instead of throwing: this is best-effort, not a strict
// validator of a file whose origin it does not control.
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
// correct with multi-byte UTF-8 content.
QHash<int, QStringList> readLegacyChunks(const QString &chunkFilePath, const QStringList &headers)
{
    QHash<int, QStringList> result;

    QFile file(chunkFilePath);
    if (!file.open(QIODevice::ReadOnly))
        return result;

    const QByteArray raw = file.readAll();
    const int pipeIndex = raw.lastIndexOf('|');
    if (pipeIndex < 0)
        return result;

    const QByteArray contentBytes = raw.left(pipeIndex);
    const QString pointerString = QString::fromLatin1(raw.mid(pipeIndex + 1));

    struct Pointer
    {
        int id;
        quint32 offset;
    };
    QVector<Pointer> pointers;
    for (const QString &pair : pointerString.split(QLatin1Char('-'), Qt::SkipEmptyParts)) {
        const QStringList kv = pair.split(QLatin1Char(':'));
        if (kv.size() != 2)
            continue;
        bool idOk = false;
        bool offsetOk = false;
        const int id = kv[0].toInt(&idOk);
        const quint32 offset = kv[1].toUInt(&offsetOk);
        if (idOk && offsetOk)
            pointers.append({ id, offset });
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

// --- Field converters: old value -> format-1 JSON ----------------------

// Old contenteditable HTML -> Markdown, via the same QTextDocument
// round-trip the editor itself uses (see docs/decisions.md).
QString htmlToMarkdown(const QString &html)
{
    if (html.trimmed().isEmpty())
        return QString();
    QTextDocument doc;
    doc.setHtml(html);
    return escapeMarkdownAngleBracketHazard(doc.toMarkdown()).trimmed();
}

QString chapterState(const QString &token)
{
    static const QSet<QString> kKnown = {
        QStringLiteral("STARTED"), QStringLiteral("PENDING_REVISION"), QStringLiteral("FINISHED"),
    };
    return kKnown.contains(token) ? token : QStringLiteral("NOT_STARTED");
}

// Old TimeValue serializes (System.Text.Json, default naming) as
// {"Value": <int>, "Unit": <int 0-6>}.
QJsonObject timeValue(const QString &json)
{
    const QJsonObject obj = QJsonDocument::fromJson(json.toUtf8()).object();
    QJsonObject result;
    result["value"] = obj.value(QStringLiteral("Value")).toInt(0);
    result["unit"] = kTimeUnits.at(qBound(0, obj.value(QStringLiteral("Unit")).toInt(3), 6));
    return result;
}

QJsonArray tags(const QString &json)
{
    QJsonArray result;
    for (const QJsonValue &value : QJsonDocument::fromJson(json.toUtf8()).array())
        result.append(value.toString());
    return result;
}

QJsonArray dataEntries(const QString &json)
{
    QJsonArray result;
    for (const QJsonValue &value : QJsonDocument::fromJson(json.toUtf8()).array()) {
        const QJsonObject obj = value.toObject();
        QJsonObject entry;
        entry["id"] = obj.value(QStringLiteral("Id")).toInt();
        entry["key"] = obj.value(QStringLiteral("Key")).toString();
        entry["value"] = obj.value(QStringLiteral("Value")).toString();
        result.append(entry);
    }
    return result;
}

QJsonArray connections(const QString &json)
{
    QJsonArray result;
    for (const QJsonValue &value : QJsonDocument::fromJson(json.toUtf8()).array()) {
        const QJsonObject obj = value.toObject();
        const QJsonObject info = obj.value(QStringLiteral("Value")).toObject();
        QJsonObject target;
        target["connector"] = info.value(QStringLiteral("Connector")).toString();
        target["targetId"] = info.value(QStringLiteral("Id")).toInt(-1);
        QJsonObject connection;
        connection["key"] = obj.value(QStringLiteral("Key")).toString();
        connection["value"] = target;
        result.append(connection);
    }
    return result;
}

QJsonObject element(int id, const QString &name)
{
    QJsonObject json;
    json["id"] = id;
    json["name"] = name;
    return json;
}

bool writeJson(const QString &path, const QJsonDocument &doc)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write(doc.toJson(QJsonDocument::Indented));
    return file.commit();
}

// Everything read out of the old files, kept in memory while the old
// files are cleared away: several old names ("chapters", "workbench") are
// plain files where format 1 needs folders.
struct Converted
{
    QJsonObject book;
    QVector<QJsonObject> chapters;
    QHash<QString, QJsonArray> collections; // by format-1 file name
    struct WorkbenchEntry
    {
        int id = 0;
        int parentId = 0;
        QString name;
        bool isFolder = false;
        QString content;
    };
    QVector<WorkbenchEntry> workbench;
    QString coverSourcePath;
};

Converted readLegacyBook(const QString &root, const LegacyMetadata &metadata, QStringList &warnings)
{
    Converted out;

    // --- Title, author, cover, about: MetadataID.TITLE and the
    // PDF_SETTINGS export-settings blob (written lazily by the old app --
    // may be absent for a book that was never exported). ---
    QString author;
    QString about;
    if (metadata.scalars.contains(QStringLiteral("PDF_SETTINGS"))) {
        const QJsonObject pdfSettings =
            QJsonDocument::fromJson(metadata.scalars.value(QStringLiteral("PDF_SETTINGS")).toUtf8()).object();
        author = pdfSettings.value(QStringLiteral("Author")).toString();
        about = pdfSettings.value(QStringLiteral("About")).toString();
        out.coverSourcePath = pdfSettings.value(QStringLiteral("CoverPath")).toString();
    }

    // --- Chapters ---
    QJsonArray items;
    {
        static const QStringList kHeaders = { QStringLiteral("[S]:"), QStringLiteral("[N]:"), QStringLiteral("[C]:") };
        const QHash<int, QStringList> chunks = readLegacyChunks(root + QLatin1Char('/') + kChaptersChunkFile, kHeaders);
        for (const LegacyHeader &header : metadata.groups.value(QStringLiteral("CHAPTERS"))) {
            const QStringList fields = chunks.value(header.id);
            QJsonObject chapter = element(header.id, header.fields.value(0));
            chapter["state"] = chapterState(header.fields.value(1));
            chapter["duration"] = timeValue(header.fields.value(2));
            chapter["position"] = timeValue(header.fields.value(3));
            // The old app plotted every chapter on the chronology page --
            // there was no per-chapter opt-out.
            chapter["includedInChronology"] = true;
            chapter["summary"] = htmlToMarkdown(fields.value(0));
            chapter["notes"] = htmlToMarkdown(fields.value(1));
            chapter["content"] = htmlToMarkdown(fields.value(2));
            chapter["imagePath"] = QString();
            out.chapters.append(chapter);

            QJsonObject ref;
            ref["type"] = QStringLiteral("chapter");
            ref["id"] = header.id;
            items.append(ref);
        }
    }

    // --- Characters ---
    {
        static const QStringList kHeaders = { QStringLiteral("[I]:"), QStringLiteral("[D]:"), QStringLiteral("[P]:"),
                                              QStringLiteral("[O]:"), QStringLiteral("[T]:") };
        const QHash<int, QStringList> chunks = readLegacyChunks(root + QLatin1Char('/') + kCharactersChunkFile, kHeaders);
        QJsonArray characters;
        for (const LegacyHeader &header : metadata.groups.value(QStringLiteral("CHARACTERS"))) {
            const QStringList fields = chunks.value(header.id);
            QJsonObject character = element(header.id, header.fields.value(0));
            character["tags"] = tags(header.fields.value(1));
            character["imagePath"] = fields.value(0);
            character["description"] = htmlToMarkdown(fields.value(1));
            character["personality"] = htmlToMarkdown(fields.value(2));
            character["objectives"] = htmlToMarkdown(fields.value(3));
            character["data"] = dataEntries(fields.value(4));
            characters.append(character);
        }
        out.collections.insert(QStringLiteral("characters.json"), characters);
    }

    // --- Locations ---
    {
        static const QStringList kHeaders = { QStringLiteral("[I]:"), QStringLiteral("[D]:"), QStringLiteral("[T]:") };
        const QHash<int, QStringList> chunks = readLegacyChunks(root + QLatin1Char('/') + kLocationsChunkFile, kHeaders);
        QJsonArray locations;
        for (const LegacyHeader &header : metadata.groups.value(QStringLiteral("LOCATIONS"))) {
            const QStringList fields = chunks.value(header.id);
            QJsonObject location = element(header.id, header.fields.value(0));
            location["tags"] = tags(header.fields.value(1));
            location["imagePath"] = fields.value(0);
            location["description"] = htmlToMarkdown(fields.value(1));
            location["data"] = dataEntries(fields.value(2));
            locations.append(location);
        }
        out.collections.insert(QStringLiteral("locations.json"), locations);
    }

    // --- Notes ---
    {
        static const QStringList kHeaders = { QStringLiteral("[C]:"), QStringLiteral("[L]:"), QStringLiteral("[T]:"),
                                              QStringLiteral("[U]:") };
        const QHash<int, QStringList> chunks = readLegacyChunks(root + QLatin1Char('/') + kNotesChunkFile, kHeaders);
        QJsonArray notes;
        for (const LegacyHeader &header : metadata.groups.value(QStringLiteral("NOTES"))) {
            const QStringList fields = chunks.value(header.id);
            QJsonObject note = element(header.id, htmlToMarkdown(header.fields.value(0)));
            note["color"] = fields.value(0).isEmpty() ? QStringLiteral("#FFFFFF") : fields.value(0);
            note["x"] = fields.value(1).toDouble() / kLegacyBoardReferenceWidth;
            note["y"] = fields.value(2).toDouble() / kLegacyBoardReferenceHeight;
            note["width"] = -1.0;
            note["height"] = -1.0;
            note["connections"] = connections(fields.value(3));
            notes.append(note);
        }
        if (!notes.isEmpty()) {
            warnings << LegacyToJsonMigration::tr("Note positions are approximate -- the old format stored raw pixel "
                                                  "coordinates with no fixed frame of reference.");
        }
        out.collections.insert(QStringLiteral("notes.json"), notes);
    }

    // --- Chronology events ---
    {
        static const QStringList kHeaders = { QStringLiteral("[D]:"), QStringLiteral("[P]:") };
        const QHash<int, QStringList> chunks = readLegacyChunks(root + QLatin1Char('/') + kChronologyChunkFile, kHeaders);
        QJsonArray events;
        for (const LegacyHeader &header : metadata.groups.value(QStringLiteral("CHRONOLOGY"))) {
            const QStringList fields = chunks.value(header.id);
            QJsonObject event = element(header.id, header.fields.value(0));
            event["duration"] = timeValue(fields.value(0));
            event["position"] = timeValue(fields.value(1));
            events.append(event);
        }
        out.collections.insert(QStringLiteral("chronology.json"), events);
    }

    // --- Plots: the old app stored the manuscript's main plot as
    // subplots[0] with an empty title, told apart only by that position --
    // so the first PLOTS header becomes the main plot and the rest become
    // subplots. ---
    QString mainPlotSummary;
    {
        static const QStringList kHeaders = { QStringLiteral("[S]:") };
        const QHash<int, QStringList> chunks = readLegacyChunks(root + QLatin1Char('/') + kPlotsChunkFile, kHeaders);
        const QVector<LegacyHeader> plotHeaders = metadata.groups.value(QStringLiteral("PLOTS"));
        QJsonArray subplots;
        for (int i = 0; i < plotHeaders.size(); ++i) {
            const LegacyHeader &header = plotHeaders[i];
            const QString summary = htmlToMarkdown(chunks.value(header.id).value(0));
            if (i == 0) {
                mainPlotSummary = summary;
                continue;
            }
            QJsonObject subplot = element(header.id, header.fields.value(0));
            subplot["summary"] = summary;
            subplot["status"] = QStringLiteral("PLANNED");
            subplot["linkedCharacterIds"] = QJsonArray();
            subplots.append(subplot);
        }
        out.collections.insert(QStringLiteral("subplots.json"), subplots);
    }

    // --- Workbench: rebuilt as real folders and .md files after the old
    // files are gone. Ids ascend in creation order (new ids were always 1 +
    // the current max), so a folder always comes before its children. ---
    {
        static const QStringList kHeaders = { QStringLiteral("[S]:") };
        const QHash<int, QStringList> chunks = readLegacyChunks(root + QLatin1Char('/') + kWorkbenchChunkFile, kHeaders);
        for (const LegacyHeader &header : metadata.groups.value(QStringLiteral("WORKBENCH"))) {
            Converted::WorkbenchEntry entry;
            entry.id = header.id;
            entry.parentId = header.fields.value(0).toInt();
            entry.name = header.fields.value(1);
            entry.isFolder = header.fields.value(2) == QStringLiteral("folder");
            if (!entry.isFolder)
                entry.content = htmlToMarkdown(chunks.value(header.id).value(0));
            out.workbench.append(entry);
        }
    }

    QJsonObject cover;
    cover["imagePath"] = QString();
    cover["subtitle"] = QString();

    QJsonObject &book = out.book;
    book["title"] = metadata.scalars.value(QStringLiteral("TITLE"));
    book["author"] = author;
    book["createdAt"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    book["appVersion"] = currentAppVersion();
    book["cover"] = cover;
    book["about"] = htmlToMarkdown(about);
    book["mainPlotSummary"] = mainPlotSummary;
    book["mainPlotStatus"] = QStringLiteral("PLANNED");
    book["items"] = items;
    return out;
}

}

QString LegacyToJsonMigration::description() const
{
    return tr("Converts a book from the old StoryMaker for Windows: chapters, characters, locations, notes, "
              "chronology, plots and workbench files are carried over.");
}

bool LegacyToJsonMigration::migrate(const QString &contentDir, QStringList &warnings, QString &error) const
{
    QFile metadataFile(contentDir + QStringLiteral("/metadata"));
    if (!metadataFile.open(QIODevice::ReadOnly)) {
        error = tr("This does not look like a book from the old StoryMaker (it has no metadata file).");
        return false;
    }
    const LegacyMetadata metadata = parseLegacyMetadata(QString::fromUtf8(metadataFile.readAll()));
    metadataFile.close();

    Converted converted = readLegacyBook(contentDir, metadata, warnings);

    // Clear every old file away, keeping only the image folder, which
    // becomes format 1's shared image pool under its new name. Character and
    // location image paths are relative to that folder in both formats, so
    // they stay valid as they are.
    const QDir root(contentDir);
    for (const QFileInfo &info : root.entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot)) {
        if (info.fileName() == kLegacyImagesDir && info.isDir())
            continue;
        const bool removed = info.isDir() ? QDir(info.filePath()).removeRecursively() : QFile::remove(info.filePath());
        if (!removed) {
            error = tr("The old book files could not be cleared away.");
            return false;
        }
    }
    if (root.exists(kLegacyImagesDir)) {
        if (!QDir(contentDir).rename(kLegacyImagesDir, kImagesDir)) {
            error = tr("The book's images could not be moved.");
            return false;
        }
    }

    for (const QString &dir : { kImagesDir, kManuscriptDir, kWorkbenchDir }) {
        if (!root.mkpath(dir)) {
            error = tr("The converted book could not be written. Check that the disk is not full.");
            return false;
        }
    }

    // The old app kept the cover as an absolute path outside the book.
    if (!converted.coverSourcePath.isEmpty()) {
        if (QFile::exists(converted.coverSourcePath)) {
            const QString name = QStringLiteral("cover.") + QFileInfo(converted.coverSourcePath).suffix();
            const QString target = root.filePath(kImagesDir + QLatin1Char('/') + name);
            QFile::remove(target);
            if (QFile::copy(converted.coverSourcePath, target)) {
                QJsonObject cover = converted.book["cover"].toObject();
                cover["imagePath"] = name;
                converted.book["cover"] = cover;
            } else {
                warnings << tr("The cover image could not be copied and was skipped.");
            }
        } else {
            warnings << tr("The cover image could not be found at its original location "
                           "(\"%1\") and was skipped.")
                            .arg(converted.coverSourcePath);
        }
    }

    bool ok = writeJson(root.filePath(QStringLiteral("book.json")), QJsonDocument(converted.book));
    for (const QJsonObject &chapter : std::as_const(converted.chapters)) {
        ok = ok && writeJson(root.filePath(QStringLiteral("%1/%2.json").arg(kManuscriptDir).arg(chapter["id"].toInt())),
                             QJsonDocument(chapter));
    }
    for (const QString &name : kCollectionFiles)
        ok = ok && writeJson(root.filePath(name), QJsonDocument(converted.collections.value(name)));

    WorkbenchStorage storage(root.filePath(kWorkbenchDir));
    storage.ensureRootExists();
    QHash<int, QString> pathById;
    for (const Converted::WorkbenchEntry &entry : std::as_const(converted.workbench)) {
        const QString parentDir = pathById.value(entry.parentId, storage.rootDir());
        if (entry.isFolder) {
            if (const auto created = storage.createFolder(parentDir, entry.name))
                pathById.insert(entry.id, created->path);
            else
                ok = false;
        } else if (const auto created = storage.createFile(parentDir, entry.name)) {
            pathById.insert(entry.id, created->path);
            ok = ok && storage.writeContent(created->path, entry.content);
        } else {
            ok = false;
        }
    }

    if (!ok) {
        error = tr("The converted book could not be written. Check that the disk is not full.");
        return false;
    }
    return true;
}
