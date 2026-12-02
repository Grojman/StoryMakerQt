#pragma once

#include "SettingsSearchEntry.h"

#include <QVector>
#include <QWidget>

class QListWidget;
class QListWidgetItem;
class QPushButton;

class AppSettings;
class ThemeManager;

// Settings > Appearance: browse/apply any theme ThemeManager can see
// (bundled or custom, no distinction -- see ThemeManager.h on why themes
// are just loose JSON files by design), plus New/Edit/Delete for full
// custom themes via ThemeEditorDialog. Selecting a row applies it
// immediately (AppSettings::setThemeName() persists the choice) so
// browsing themes doubles as a live preview -- no separate "Apply" button
// to hunt for.
class AppearancePanel : public QWidget
{
    Q_OBJECT

public:
    explicit AppearancePanel(ThemeManager &themeManager, AppSettings &appSettings, QWidget *parent = nullptr);

    QVector<SettingsSearchEntry> searchEntries() const;

private slots:
    void onCurrentThemeChanged(QListWidgetItem *current, QListWidgetItem *previous);
    void onNewThemeClicked();
    void onEditThemeClicked();
    void onDeleteThemeClicked();

private:
    void refreshThemeList();

    ThemeManager &m_themeManager;
    AppSettings &m_appSettings;

    QListWidget *m_themeList = nullptr;
    QPushButton *m_editButton = nullptr;
    QPushButton *m_deleteButton = nullptr;
};
