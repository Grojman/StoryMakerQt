#pragma once

#include "../../models/GroupID.h"

#include <QDialog>
#include <QVector>

#include <optional>
#include <utility>

class QLabel;
class QToolButton;

// The "rounded circle" navigation option from the C# app: client/main.js's
// addSearchWheel()/positionOptions() (a hold-Ctrl-tap-Tab popup showing the
// current page's icon in the center and every other page's icon arranged in
// a circle around it, same angle math: 2*pi/n * i). BookWorkspace owns the
// key-hold state machine (mirroring wheelKeyDown/wheelKeyUp) and drives this
// dialog; this class only knows how to lay itself out for a given "current"
// page and report what's picked -- either by a direct click on an option
// (picked() fires immediately), or by the caller asking hoveredPage() at the
// moment the key combo is released (mirrors JS's `.option:hover` query at
// keyup).
class RadialNavDialog : public QDialog
{
    Q_OBJECT

public:
    explicit RadialNavDialog(QWidget *parent = nullptr);

    // Shows the dialog centered on `parent`, with `current`'s icon in the
    // middle and every other NavPages entry arranged around it.
    void openFor(GroupID current);

    // The option button currently under the cursor, if any -- for the
    // release-while-hovering selection path.
    std::optional<GroupID> hoveredPage() const;

signals:
    // Fired when an option is clicked directly (independent of the
    // hover-at-release path above); the dialog closes itself first.
    void picked(GroupID id);

private:
    QLabel *m_centerIcon = nullptr;
    QVector<std::pair<GroupID, QToolButton *>> m_optionButtons;
};
