#include "PdfPageBoxes.h"

#include <QCoreApplication>
#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QVector>

#include <algorithm>

namespace {

struct XrefEntry
{
    qint64 offset = 0;
    QByteArray generation;
    char type = 'f';
};

struct Edit
{
    qint64 position = 0;
    qint64 removed = 0;
    QByteArray inserted;
};

QByteArray number(double value)
{
    return QByteArray::number(value, 'f', 4);
}

bool fail(QString *errorMessage)
{
    if (errorMessage)
        *errorMessage = QCoreApplication::translate("PdfExporter", "Could not mark the trim and bleed areas in the PDF.");
    return false;
}

}

QByteArray PdfPageBoxes::withTrimAndBleed(const QByteArray &pdf, double bleedPoints, QString *errorMessage)
{
    auto failed = [errorMessage] {
        fail(errorMessage);
        return QByteArray();
    };

    // --- startxref and the cross-reference table it points at ---
    const qsizetype startxrefAt = pdf.lastIndexOf("startxref");
    if (startxrefAt < 0)
        return failed();
    const QList<QByteArray> tail = pdf.mid(startxrefAt + 9).trimmed().split('\n');
    bool ok = false;
    const qint64 xrefAt = tail.value(0).trimmed().toLongLong(&ok);
    if (!ok || xrefAt <= 0 || xrefAt >= startxrefAt || !pdf.mid(xrefAt).startsWith("xref"))
        return failed();

    const qsizetype trailerAt = pdf.indexOf("trailer", xrefAt);
    if (trailerAt < 0)
        return failed();
    const QList<QByteArray> xrefLines = pdf.mid(xrefAt, trailerAt - xrefAt).split('\n');
    // "xref", then one subsection "0 N", then N entries.
    const QList<QByteArray> header = xrefLines.value(1).trimmed().split(' ');
    const int firstObject = header.value(0).toInt(&ok);
    if (!ok || header.size() != 2)
        return failed();
    const int objectCount = header.value(1).toInt(&ok);
    if (!ok || objectCount <= 0 || xrefLines.size() < objectCount + 2)
        return failed();

    QVector<XrefEntry> entries;
    entries.reserve(objectCount);
    for (int i = 0; i < objectCount; ++i) {
        const QList<QByteArray> fields = xrefLines.at(i + 2).simplified().split(' ');
        if (fields.size() != 3 || fields[2].size() != 1)
            return failed();
        XrefEntry entry;
        entry.offset = fields[0].toLongLong(&ok);
        if (!ok)
            return failed();
        entry.generation = fields[1];
        entry.type = fields[2].at(0);
        entries.append(entry);
    }

    // --- Page dictionaries ---
    static const QRegularExpression pageType(QStringLiteral("/Type\\s*/Page(?![A-Za-z])"));
    static const QRegularExpression mediaBox(
        QStringLiteral("/MediaBox\\s*\\[\\s*([-0-9.]+)\\s+([-0-9.]+)\\s+([-0-9.]+)\\s+([-0-9.]+)\\s*\\]"));
    static const QRegularExpression otherBoxes(QStringLiteral("/(TrimBox|BleedBox)\\s*\\[[^\\]]*\\]\\s*"));

    QVector<Edit> edits;
    int pagesFound = 0;
    for (const XrefEntry &entry : std::as_const(entries)) {
        if (entry.type != 'n' || entry.offset <= 0 || entry.offset >= pdf.size())
            continue;
        qsizetype end = pdf.indexOf("endobj", entry.offset);
        const qsizetype stream = pdf.indexOf("stream", entry.offset);
        if (stream >= 0 && (end < 0 || stream < end))
            end = stream;
        if (end < 0)
            continue;

        const QString dictionary = QString::fromLatin1(pdf.mid(entry.offset, end - entry.offset));
        if (!pageType.match(dictionary).hasMatch())
            continue;
        const QRegularExpressionMatch media = mediaBox.match(dictionary);
        if (!media.hasMatch())
            return failed();
        ++pagesFound;

        const double x0 = media.captured(1).toDouble();
        const double y0 = media.captured(2).toDouble();
        const double x1 = media.captured(3).toDouble();
        const double y1 = media.captured(4).toDouble();
        const QByteArray boxes = "\n/TrimBox [" + number(x0 + bleedPoints) + ' ' + number(y0 + bleedPoints) + ' '
            + number(x1 - bleedPoints) + ' ' + number(y1 - bleedPoints) + "]\n/BleedBox [" + number(x0) + ' '
            + number(y0) + ' ' + number(x1) + ' ' + number(y1) + "]\n";

        // Remove whatever boxes Qt wrote, then add ours after the MediaBox.
        auto it = otherBoxes.globalMatch(dictionary);
        while (it.hasNext()) {
            const QRegularExpressionMatch match = it.next();
            edits.append({ entry.offset + match.capturedStart(), match.capturedLength(), QByteArray() });
        }
        edits.append({ entry.offset + media.capturedEnd(), 0, boxes });
    }
    if (pagesFound == 0)
        return failed();

    std::sort(edits.begin(), edits.end(), [](const Edit &a, const Edit &b) { return a.position < b.position; });

    // --- Apply, tracking how far every original offset moves ---
    QByteArray result;
    result.reserve(pdf.size() + edits.size() * 80);
    qint64 copied = 0;
    for (const Edit &edit : std::as_const(edits)) {
        if (edit.position < copied)
            return failed();
        result.append(pdf.mid(copied, edit.position - copied));
        result.append(edit.inserted);
        copied = edit.position + edit.removed;
    }
    const qint64 bodyEnd = xrefAt;
    if (copied > bodyEnd)
        return failed();
    result.append(pdf.mid(copied, bodyEnd - copied));

    auto moved = [&edits](qint64 offset) {
        qint64 shift = 0;
        for (const Edit &edit : edits) {
            if (edit.position < offset)
                shift += edit.inserted.size() - edit.removed;
        }
        return offset + shift;
    };

    const qint64 newXrefAt = result.size();
    result.append("xref\n");
    result.append(QByteArray::number(firstObject) + ' ' + QByteArray::number(objectCount) + '\n');
    for (const XrefEntry &entry : std::as_const(entries)) {
        const qint64 offset = entry.type == 'n' ? moved(entry.offset) : entry.offset;
        result.append(QByteArray::number(offset).rightJustified(10, '0') + ' '
                      + entry.generation.rightJustified(5, '0') + ' ' + entry.type + " \n");
    }
    result.append(pdf.mid(trailerAt, startxrefAt - trailerAt));
    result.append("startxref\n" + QByteArray::number(newXrefAt) + "\n%%EOF\n");
    return result;
}

bool PdfPageBoxes::applyToFile(const QString &path, double bleedPoints, QString *errorMessage)
{
    QFile in(path);
    if (!in.open(QIODevice::ReadOnly))
        return fail(errorMessage);
    const QByteArray rewritten = withTrimAndBleed(in.readAll(), bleedPoints, errorMessage);
    in.close();
    if (rewritten.isEmpty())
        return false;

    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly) || out.write(rewritten) != rewritten.size() || !out.commit())
        return fail(errorMessage);
    return true;
}
