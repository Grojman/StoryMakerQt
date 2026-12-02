#pragma once

#include "../../services/thememanager/Theme.h"

#include <QDialog>
#include <QVector>

#include <optional>

class QCheckBox;
class QFontComboBox;
class QLineEdit;
class QToolButton;

// Modal editor for one Theme's full color set -- every QPalette role Theme
// itself uses (see Theme::fromJson()'s role list), every semantic accent,
// and every editor-page color, exactly the same fields a bundled theme's
// JSON file has (see assets/themes/*.json) -- "the same number of colors"
// a hand-authored theme gets, not a simplified subset. Also exposes name,
// the dark/light flag, and the two font families (Theme::titleFontFamily/
// bodyFontFamily) -- everything AppearancePanel's "New Theme"/"Edit Theme"
// actions need. Reused for both by way of editTheme()'s `initial`
// parameter, same idiom as EventDialog/WordCountGoalDialog elsewhere in
// this app.
//
// QPalette has no addressable QColor& per role (it copies in/out by
// value), so this class keeps its own working QVector<QColor> parallel to
// a fixed role list (m_paletteColors/kPaletteRoles) rather than editing a
// live QPalette directly, and only reassembles a real QPalette from it in
// values(). Theme::Accents/EditorColors are plain structs with named
// QColor fields, so those ARE directly addressable and are edited in place
// on m_theme.
class ThemeEditorDialog : public QDialog
{
    Q_OBJECT

public:
    static std::optional<Theme> editTheme(QWidget *parent, const QString &dialogTitle, const Theme &initial);

private:
    explicit ThemeEditorDialog(QWidget *parent = nullptr);

    void setValues(const Theme &theme);
    Theme values() const;

    // Builds one swatch button bound to *target: click opens a QColorDialog,
    // accepting it updates *target and the swatch's own background.
    QToolButton *makeColorButton(QColor *target);

    Theme m_theme; // isDark/titleFontFamily/bodyFontFamily/accents/editor edited in place here
    QVector<QColor> m_paletteColors; // parallel to the role list in the .cpp -- see class doc comment

    QLineEdit *m_nameEdit = nullptr;
    QCheckBox *m_isDarkCheck = nullptr;
    QFontComboBox *m_titleFontCombo = nullptr;
    QFontComboBox *m_bodyFontCombo = nullptr;
};
