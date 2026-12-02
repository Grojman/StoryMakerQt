#pragma once

#include "../../models/GroupID.h"

#include <QWidget>
#include <QHash>

class QButtonGroup;
class QHBoxLayout;
class QToolButton;

// The "classical" navigation option: one checkable icon button per
// NavPages entry, always visible along the top of BookWorkspace, plus a
// Save button at the end that's only enabled while the active BookSession
// is dirty. The other navigation option, for parity with the C# app, is
// RadialNavDialog's hold-Ctrl-tap-Tab wheel -- both are built from the same
// NavPages table so they can never list different tabs.
class TopNavBar : public QWidget
{
    Q_OBJECT

public:
    explicit TopNavBar(QWidget *parent = nullptr);

    // Keeps the checked button in sync when navigation happened elsewhere
    // (the radial wheel). Does not itself emit pageSelected.
    void setCurrentPage(GroupID id);

    // Reflects BookSession::isDirty()/dirtyChanged into the Save button's
    // enabled state.
    void setDirty(bool dirty);

signals:
    void pageSelected(GroupID id);
    void saveRequested();
    void searchRequested();
    void closeBookRequested();

private:
    QButtonGroup *m_group = nullptr;
    QHash<GroupID, QToolButton *> m_buttons;
    QToolButton *m_saveButton = nullptr;
};
