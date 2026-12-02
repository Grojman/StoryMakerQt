#pragma once

#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

#include <memory>

class QTextEdit;
class Hunspell;

// Spell checking for every rich-text editor in the app, on top of Hunspell
// (the engine and dictionary format LibreOffice and Firefox use).
//
// One shared instance (instance()) rather than one per editor: a dictionary
// takes a noticeable moment to load and several megabytes to hold, and the
// writer's chosen language and personal word list are app-wide anyway.
//
// Hunspell is an optional build dependency. Built without it
// (STORYMAKER_HAVE_HUNSPELL undefined) this class still compiles and links,
// isAvailable() is false, every word counts as correct, and the Settings
// page says so instead of offering a language.
//
// Dictionaries are pairs of "<code>.aff" + "<code>.dic" files (e.g.
// "en_US"). They are looked for in a "dictionaries" folder shipped with the
// app, in the per-user data folder, and in the usual system locations on
// Linux (/usr/share/hunspell, /usr/share/myspell) -- so a Linux install uses
// whatever the distribution already provides, and a Windows/macOS package
// just needs the files dropped into its "dictionaries" folder.
class SpellChecker : public QObject
{
    Q_OBJECT

public:
    struct Dictionary
    {
        QString code;        // "en_US"
        QString displayName; // "English (United States)"
        QString affPath;
        QString dicPath;
    };

    static SpellChecker &instance();

    // False if this build has no spell-checking engine at all.
    static bool isAvailable();

    // Every dictionary found on this machine, sorted by display name.
    QVector<Dictionary> availableDictionaries() const;

    // Loads the dictionary with this code; an empty code turns checking
    // off. False (previous state kept) if no such dictionary could be loaded.
    bool setLanguage(const QString &code);
    QString language() const { return m_language; }
    bool isEnabled() const { return m_hunspell != nullptr; }

    // The dictionary code best matching the system locale, or empty if none
    // of the available dictionaries is for that language.
    QString defaultLanguage() const;

    // True if checking is off, or `word` is spelled correctly, in the
    // personal dictionary, or being ignored for this run of the app.
    bool isCorrect(const QString &word);
    QStringList suggestions(const QString &word);

    // Remembered across runs, for every book (see personalDictionaryPath()).
    void addToPersonalDictionary(const QString &word);
    // Until the app closes.
    void ignoreWord(const QString &word);

    static QString personalDictionaryPath();

signals:
    // The language, or the set of accepted words, changed: every open
    // editor needs to re-check its text.
    void changed();

private:
    SpellChecker();
    ~SpellChecker() override;

    void loadPersonalDictionary();
    QByteArray encode(const QString &word) const;
    QString decode(const char *bytes) const;

    std::unique_ptr<Hunspell> m_hunspell;
    QString m_language;
    QByteArray m_encodingName;
    QSet<QString> m_personalWords;
    QSet<QString> m_ignoredWords;
    QHash<QString, bool> m_cache;
};

// Turns spell checking on for `editor`: misspelled words get the platform's
// spelling underline, and the right-click menu offers suggestions, "Add to
// Dictionary" and "Ignore". Does nothing visible while SpellChecker is
// disabled or unavailable, and picks changes up live. Underlines are drawn
// as layout-only formats, so they never end up in toMarkdown()/toHtml().
void installSpellCheck(QTextEdit *editor);
