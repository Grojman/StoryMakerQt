#pragma once

#include <QColor>
#include <QJsonObject>
#include <QPalette>
#include <QString>

#include <optional>

// A complete, named color scheme: both the QPalette Qt applies to every
// standard widget for free via QApplication::setPalette(), and a handful of
// app-specific colors no QPalette role covers -- semantic accents (for
// things like Chapter::State badges) and the text editor's page canvas (see
// docs/decisions.md's text-editor entry -- the page background/border/
// margin-guide colors used by the "Option 1" pragmatic page-width canvas).
//
// One Theme = one JSON file under assets/themes/; see ThemeManager for how
// they're discovered and applied.
class Theme
{
public:
    struct Accents
    {
        QColor primary;
        QColor success;
        QColor warning;
        QColor danger;
        QColor info;
    };

    struct EditorColors
    {
        QColor pageBackground;
        QColor pageBorder;
        QColor marginGuide;
    };

    QString name;
    bool isDark = false;
    QString titleFontFamily;
    QString bodyFontFamily;
    QPalette palette;
    Accents accents;
    EditorColors editor;

    // nullopt if `json` is missing required fields or has an unparsable color.
    static std::optional<Theme> fromJson(const QJsonObject &json);

    // Inverse of fromJson() -- see ThemeManager::saveTheme(), the only
    // caller (SettingsPage's custom theme editor).
    QJsonObject toJson() const;
};
