#pragma once

#include <QDateTime>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QVector>

// Device-local preferences -- things that describe this machine/install,
// not any particular book, so they must NOT travel inside a .bkf: the last
// opened project, the tracked folder (see FileTracker), the active UI
// language catalog (see LanguageManager::AvailableLanguage::catalogName),
// and a recent-files list.
//
// Backed by QSettings::IniFormat rather than QSettings::NativeFormat, so
// the file is a plain, human-readable/-editable .ini in the same format on
// every platform, not the opaque Windows Registry, living under the OS's
// standard per-user config directory.
//
// Every setter calls sync() immediately -- there is deliberately no
// separate "save" step to forget, unlike the C# app's ISettings, where a
// missed Save() call after mutating SettingsInfo silently lost the change
// (see MainWindowVM.cs's GoDirectoryBack(), which mutates settings.FilePath
// but never saves it). A missing/first-run .ini file is not an error
// either: QSettings::value() just returns the supplied default, so there is
// nothing to crash on startup the way the C# Settings.Get() did when
// settings.json was absent.
class AppSettings
{
public:
    AppSettings();

    QString lastOpenedFile() const;
    void setLastOpenedFile(const QString &path);

    QString trackedFolderPath() const;
    void setTrackedFolderPath(const QString &path);

    // Empty means "English / source language, no catalog installed" --
    // matches LanguageManager::AvailableLanguage::catalogName's own
    // convention for that same case.
    QString languageCatalog() const;
    void setLanguageCatalog(const QString &catalogName);

    // Spelling dictionary code for SpellChecker ("en_US", ...). Empty means
    // the writer has never chosen: use the system language's dictionary if
    // there is one. kSpellCheckOff means they turned checking off.
    static constexpr const char *kSpellCheckOff = "off";
    QString spellCheckLanguage() const;
    void setSpellCheckLanguage(const QString &code);

    // Theme::name of the active theme (see ThemeManager); empty if never set.
    QString themeName() const;
    void setThemeName(const QString &themeName);

    // Point sizes SettingsPage's Fonts category controls, applied via
    // qApp->setFont() at startup and live on change -- see
    // MainWindow's/main.cpp's applyFontSettings(). 0 means "never set,
    // leave the system default alone" for either field.
    struct FontSizes
    {
        int uiPointSize = 0;
        int editorPointSize = 0;
    };
    FontSizes fontSizes() const;
    void setFontSizes(const FontSizes &sizes);

    // Applies `sizes` to the running QApplication: uiPointSize (if set) as
    // the app-wide default font, picked up by every widget that doesn't
    // set its own font -- which, deliberately, is everything except the
    // rich-text editors; editorPointSize (if set) is applied only to
    // QTextEdit specifically (Qt's per-widget-class font override, see
    // QApplication::setFont(font, className)), which is every chapter/
    // character/subplot/etc. prose editor in the app, without this class
    // needing to know about any of those pages individually. Called once
    // at startup (see main.cpp) and again live whenever SettingsPage's
    // Fonts category changes either value -- no restart required.
    static void applyFontSizes(const FontSizes &sizes);

    // Whether BookWorkspace's autosave timer (see its own doc comment)
    // should actually save on timeout, and how many seconds of inactivity
    // it waits for after the last edit before doing so.
    bool autosaveEnabled() const;
    void setAutosaveEnabled(bool enabled);

    int autosaveDelaySeconds() const;
    void setAutosaveDelaySeconds(int seconds);

    // One entry in recentFiles(): a book path plus when THIS APP last opened
    // it -- not the file's on-disk modified time (FileTracker::TrackedFileData
    // already covers that; it's a different thing). Display name is
    // deliberately not stored here -- derive it from path (QFileInfo::fileName())
    // at display time, so a renamed file never shows a stale cached name.
    struct RecentFile
    {
        QString path;
        QDateTime openedAt;
    };

    // Most-recently-opened first, capped at `max` entries. Re-adding a path
    // already in the list moves it back to the front (with a fresh
    // openedAt) instead of duplicating it.
    QVector<RecentFile> recentFiles(int max = 10) const;
    void addRecentFile(const QString &path, int max = 10);

    // Where the .ini lives -- exposed for diagnostics/tests, not meant to
    // be opened directly by callers (go through the methods above instead).
    static QString filePath();

private:
    // sync() itself returns void -- QSettings::status() afterward is how
    // you find out a write silently failed (disk full, permission denied).
    // The C# app's Settings.Save() had no equivalent check at all.
    void syncAndCheckStatus();

    mutable QSettings m_settings;
};
