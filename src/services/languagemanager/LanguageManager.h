#pragma once

#include <QLocale>
#include <QObject>
#include <QString>
#include <QVector>

class QTranslator;

// Owns which compiled translation catalog (.qm) is currently installed via
// QCoreApplication::installTranslator(). This class does not translate
// anything itself -- every tr()/QCoreApplication::translate() call site in
// the app still does that lookup on its own, exactly as MainWindow's title
// and FileTracker's dialog captions already do. All this answers is "what
// language is active" and "what languages exist", and it switches between
// them at runtime.
//
// Wiring a widget up to react live: once setLanguage() installs a new
// translator, Qt posts QEvent::LanguageChange to every top-level widget (and
// cascades to children) automatically -- override changeEvent() and re-run
// whatever produced your tr()-based text when that event arrives. Qt
// Creator's generated retranslateUi() does exactly this for .ui-based forms;
// hand-written widgets need to do the same by hand. RTL languages also get
// their layout mirrored automatically once setLayoutDirection() below runs;
// no per-widget work is needed for that part.
class LanguageManager : public QObject
{
    Q_OBJECT

public:
    // One entry from availableLanguages(): a locale plus how that language
    // says its own name (for a language picker -- never hardcode language
    // names, QLocale already knows every one of them). catalogName is the
    // exact filename stem the .qm was found under; empty marks the
    // synthetic "no catalog installed, use the English source text" entry.
    struct AvailableLanguage
    {
        QLocale locale;
        QString nativeName;
        QString catalogName;
    };

    explicit LanguageManager(QObject *parent = nullptr);
    ~LanguageManager() override;

    // English (the language every tr() call is written in) is always the
    // first entry. The rest come from scanning translationsDir() for
    // storymaker_<name>.qm files -- add a language by dropping a compiled
    // catalog in there, no code change or rebuild required.
    QVector<AvailableLanguage> availableLanguages() const;

    // Installs `language`'s catalog (plus Qt's own qtbase_<name>.qm, if
    // present, so built-in strings like standard dialog buttons translate
    // too), mirrors the layout direction for RTL locales, and emits
    // languageChanged(). Returns false, changing nothing, if
    // `language.catalogName` is set but no matching .qm exists on disk.
    bool setLanguage(const AvailableLanguage &language);

    // Convenience: finds the availableLanguages() entry matching `locale`'s
    // language and applies it. False if none matches (e.g. restoring a
    // persisted preference for a catalog that is no longer installed).
    bool setLanguage(const QLocale &locale);

    QLocale currentLanguage() const;

    // "translations" folder next to the executable -- deliberately not a Qt
    // resource, so catalogs can be added or edited without recompiling.
    static QString translationsDir();

signals:
    void languageChanged(const QLocale &locale);

private:
    QTranslator *m_appTranslator = nullptr;
    QTranslator *m_qtBaseTranslator = nullptr;
    QLocale m_currentLocale{QLocale::English};
};
