#pragma once

#include <QHash>
#include <QString>
#include <QVector>

// Word hyphenation from TeX-style patterns (Frank Liang's algorithm), read
// from the same "hyph_<code>.dic" files LibreOffice and the Hyphen library
// use (e.g. "hyph_es.dic", "hyph_en_US.dic"). Implemented here instead of
// linking libhyphen: the algorithm is small, the file format is plain text,
// and it keeps the Windows/Linux packages free of one more native library.
//
// Only the pattern part of that format is used. Non-standard patterns
// ("a1b/a=b,1,2", which change spelling at the break) are read as their
// standard part. When a file has two levels (NEXTLEVEL), the last level,
// the one for ordinary words, is the one kept.
//
// Dictionaries are looked for where SpellChecker looks for spelling
// dictionaries (a "dictionaries" folder shipped with the app, the per-user
// one), plus the system's /usr/share/hyphen.
class Hyphenator
{
public:
    struct Dictionary
    {
        QString code;        // e.g. "es", "en_US"
        QString displayName; // e.g. "Spanish", "English (United States)"
        QString path;
    };

    // Every hyph_*.dic found on this machine, sorted by display name.
    static QVector<Dictionary> availableDictionaries();

    // Loads the dictionary with this code; false if none was found or it
    // could not be read.
    bool loadLanguage(const QString &code);
    // Loads a dictionary file directly.
    bool loadFile(const QString &path);
    // Loads patterns from the text of a .dic file (minus its first,
    // encoding line). Used by loadFile() and by tests.
    void loadPatterns(const QString &patternText);

    bool isLoaded() const { return !m_patterns.isEmpty(); }

    // Positions inside `word` where a hyphen may go: a value p means
    // "between word[p-1] and word[p]". Respects LEFTHYPHENMIN/
    // RIGHTHYPHENMIN. Words containing anything but letters are returned
    // unbroken.
    QVector<int> hyphenationPoints(const QString &word) const;

    // `word` with a soft hyphen (U+00AD) at every hyphenation point.
    QString hyphenate(const QString &word) const;

    int leftMin() const { return m_leftMin; }
    int rightMin() const { return m_rightMin; }

private:
    QHash<QString, QVector<quint8>> m_patterns;
    int m_maxPatternLength = 0;
    int m_leftMin = 2;
    int m_rightMin = 2;
    mutable QHash<QString, QVector<int>> m_cache;
};
