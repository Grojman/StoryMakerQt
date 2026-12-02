#pragma once

#include "Theme.h"

#include <QObject>
#include <QString>
#include <QVector>

// Discovers themes by scanning assets/themes/*.json next to the executable
// -- loose files, not a Qt resource, same reasoning as
// LanguageManager::translationsDir(): add a theme (or edit one) by dropping
// a JSON file in, no rebuild needed. Ships with four to start (Light, Dark,
// Sepia, High Contrast) -- see assets/themes/ -- covering genuinely
// different palette shapes (a hue-inverted pair, a warm low-contrast one,
// and a maximum-contrast accessibility one), not just light/dark reskins.
//
// Applies the chosen theme app-wide via QApplication::setPalette() -- every
// standard widget restyles for free -- and exposes the colors QPalette has
// no role for (accents, editor page colors) via current().
class ThemeManager : public QObject
{
    Q_OBJECT

public:
    explicit ThemeManager(QObject *parent = nullptr);

    QVector<Theme> availableThemes() const;

    // Matches by Theme::name, case-insensitively. False (no state change)
    // if no theme with that name is found among availableThemes().
    bool setTheme(const QString &name);

    const Theme &current() const { return m_current; }

    // Writes/overwrites `theme` as "<sanitized name>.json" under
    // themesDir() -- how SettingsPage's custom theme editor persists a
    // new or edited theme. If `theme.name` matches the currently active
    // theme, re-applies it afterward (setTheme()) so an in-place edit is
    // reflected immediately rather than needing a separate re-selection.
    bool saveTheme(const Theme &theme);

    // Deletes the user's theme file named `name`, if any. Returns false for
    // a built-in theme, which ships with the app and cannot be deleted
    // (deleting an edited built-in removes the edit and restores the
    // original). If it was the active
    // theme, the caller is responsible for switching to a different one
    // (this class has no opinion on which) -- current() is left pointing
    // at the now-deleted theme's last-loaded data until then.
    bool deleteTheme(const QString &name) const;

    // Filesystem-safe file name (no extension) saveTheme()/deleteTheme()
    // use for a given theme name -- exposed so a "New Theme" dialog can
    // warn about a name collision before the user finishes typing it.
    static QString themeFileNameFor(const QString &themeName);

    // Per-user, writable "themes" folder: where saveTheme() writes. The
    // themes that ship with the app are read from AppPaths::bundledDataDirs()
    // instead and are never modified.
    static QString themesDir();

    // Registers every bundled font (assets/assets.qrc's /fonts prefix) with
    // QFontDatabase so Theme::titleFontFamily/bodyFontFamily can actually
    // be used afterward. Idempotent; call once at startup before applying
    // any theme.
    static void installBundledFonts();

signals:
    void themeChanged(const Theme &theme);

private:
    Theme m_current;
};
