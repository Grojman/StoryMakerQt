#include "Hyphenator.h"

#include "../apppaths/AppPaths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QStringDecoder>

#include <algorithm>

namespace {

QStringList hyphenationSearchDirs()
{
    QStringList dirs = AppPaths::bundledDataDirs(QStringLiteral("dictionaries"));
    dirs.append(AppPaths::userDataDir(QStringLiteral("dictionaries")));
#ifdef Q_OS_LINUX
    dirs << QStringLiteral("/usr/share/hyphen") << QStringLiteral("/usr/local/share/hyphen");
#endif
    return dirs;
}

}

QVector<Hyphenator::Dictionary> Hyphenator::availableDictionaries()
{
    QVector<Dictionary> result;
    QStringList seenCodes;

    for (const QString &dirPath : hyphenationSearchDirs()) {
        const QFileInfoList files = QDir(dirPath).entryInfoList({ QStringLiteral("hyph_*.dic") }, QDir::Files);
        for (const QFileInfo &file : files) {
            const QString code = file.completeBaseName().mid(5); // after "hyph_"
            if (code.isEmpty() || seenCodes.contains(code))
                continue;
            seenCodes.append(code);

            const QLocale locale(code);
            Dictionary dictionary;
            dictionary.code = code;
            dictionary.displayName = locale.language() == QLocale::C
                ? code
                : (code.contains(QLatin1Char('_'))
                       ? QStringLiteral("%1 (%2)").arg(QLocale::languageToString(locale.language()),
                                                      QLocale::territoryToString(locale.territory()))
                       : QLocale::languageToString(locale.language()));
            dictionary.path = file.absoluteFilePath();
            result.append(dictionary);
        }
    }

    std::sort(result.begin(), result.end(), [](const Dictionary &a, const Dictionary &b) {
        return a.displayName.localeAwareCompare(b.displayName) < 0;
    });
    return result;
}

bool Hyphenator::loadLanguage(const QString &code)
{
    for (const Dictionary &dictionary : availableDictionaries()) {
        if (dictionary.code == code)
            return loadFile(dictionary.path);
    }
    return false;
}

bool Hyphenator::loadFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;

    const QByteArray data = file.readAll();
    const qsizetype firstNewline = data.indexOf('\n');
    const QByteArray encodingLine = data.left(firstNewline < 0 ? data.size() : firstNewline).trimmed();
    const QByteArray body = firstNewline < 0 ? QByteArray() : data.mid(firstNewline + 1);

    // The first line names the encoding: UTF-8 for every current
    // LibreOffice dictionary, ISO8859-x for some older ones.
    QString text;
    if (encodingLine.toUpper() == "UTF-8") {
        text = QString::fromUtf8(body);
    } else {
        QStringDecoder decoder(encodingLine.constData());
        text = decoder.isValid() ? decoder.decode(body) : QString::fromLatin1(body);
    }

    loadPatterns(text);
    return isLoaded();
}

void Hyphenator::loadPatterns(const QString &patternText)
{
    m_patterns.clear();
    m_cache.clear();
    m_maxPatternLength = 0;
    m_leftMin = 2;
    m_rightMin = 2;

    const QStringList lines = patternText.split(QLatin1Char('\n'));
    for (QString line : lines) {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('%')) || line.startsWith(QLatin1Char('#')))
            continue;

        if (line.startsWith(QLatin1String("LEFTHYPHENMIN"))) {
            m_leftMin = qMax(1, line.section(QLatin1Char(' '), 1, 1).toInt());
            continue;
        }
        if (line.startsWith(QLatin1String("RIGHTHYPHENMIN"))) {
            m_rightMin = qMax(1, line.section(QLatin1Char(' '), 1, 1).toInt());
            continue;
        }
        if (line == QLatin1String("NEXTLEVEL")) {
            // Keep only the last level: the one for ordinary words.
            m_patterns.clear();
            m_maxPatternLength = 0;
            continue;
        }
        // Patterns never contain spaces; any other "KEYWORD value" line
        // (COMPOUNDLEFTHYPHENMIN, NOHYPHEN, ...) is a directive not used here.
        if (line.contains(QLatin1Char(' ')))
            continue;

        // Non-standard pattern: keep the standard part.
        const qsizetype slash = line.indexOf(QLatin1Char('/'));
        if (slash >= 0)
            line.truncate(slash);

        QString letters;
        QVector<quint8> values(1, 0);
        for (const QChar ch : std::as_const(line)) {
            if (ch.isDigit()) {
                values.last() = static_cast<quint8>(ch.digitValue());
            } else {
                letters.append(ch.toLower());
                values.append(0);
            }
        }
        if (letters.isEmpty())
            continue;

        m_patterns.insert(letters, values);
        m_maxPatternLength = qMax(m_maxPatternLength, static_cast<int>(letters.size()));
    }
}

QVector<int> Hyphenator::hyphenationPoints(const QString &word) const
{
    const int length = static_cast<int>(word.size());
    if (m_patterns.isEmpty() || length < m_leftMin + m_rightMin)
        return {};
    for (const QChar ch : word) {
        if (!ch.isLetter())
            return {};
    }

    const auto cached = m_cache.constFind(word);
    if (cached != m_cache.constEnd())
        return cached.value();

    const QString padded = QLatin1Char('.') + word.toLower() + QLatin1Char('.');
    const int paddedLength = static_cast<int>(padded.size());
    QVector<quint8> points(paddedLength + 1, 0);

    for (int start = 0; start < paddedLength; ++start) {
        const int maxEnd = qMin(paddedLength, start + m_maxPatternLength);
        for (int end = start + 1; end <= maxEnd; ++end) {
            const auto it = m_patterns.constFind(padded.mid(start, end - start));
            if (it == m_patterns.constEnd())
                continue;
            const QVector<quint8> &values = it.value();
            for (int k = 0; k < values.size(); ++k)
                points[start + k] = qMax(points[start + k], values[k]);
        }
    }

    // points[i] is the value between padded[i-1] and padded[i]; a break
    // before word[p] sits between padded[p] and padded[p + 1].
    QVector<int> result;
    for (int p = m_leftMin; p <= length - m_rightMin; ++p) {
        if (points[p + 1] % 2 == 1)
            result.append(p);
    }

    m_cache.insert(word, result);
    return result;
}

QString Hyphenator::hyphenate(const QString &word) const
{
    const QVector<int> points = hyphenationPoints(word);
    if (points.isEmpty())
        return word;

    QString result;
    result.reserve(word.size() + points.size());
    int previous = 0;
    for (int point : points) {
        result.append(QStringView(word).mid(previous, point - previous));
        result.append(QChar(0x00AD));
        previous = point;
    }
    result.append(QStringView(word).mid(previous));
    return result;
}
