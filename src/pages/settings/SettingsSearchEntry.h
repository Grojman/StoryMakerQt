#pragma once

#include <QString>

class QWidget;

// One searchable setting: a label (matched against SettingsPage's search
// box, case-insensitively, substring) and the control it describes --
// found via SettingsPage's search results list, a click focuses this
// widget after switching to its category. Every *Panel class in this
// directory exposes a QVector<SettingsSearchEntry> of these; SettingsPage
// concatenates them all into one flat index at construction time.
struct SettingsSearchEntry
{
    QString label;
    QWidget *widget = nullptr;
};
