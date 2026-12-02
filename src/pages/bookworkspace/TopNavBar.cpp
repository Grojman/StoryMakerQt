#include "TopNavBar.h"

#include "../NavPages.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QIcon>
#include <QToolButton>

namespace {
constexpr int kIconSize = 28;
}

TopNavBar::TopNavBar(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(8, 4, 8, 4);

    m_group = new QButtonGroup(this);
    m_group->setExclusive(true);

    for (const NavPageInfo &page : NavPages::all()) {
        auto *button = new QToolButton(this);
        button->setIcon(QIcon(page.iconPath));
        button->setIconSize(QSize(kIconSize, kIconSize));
        button->setToolTip(page.label);
        button->setCheckable(true);
        button->setAutoRaise(true);

        const GroupID id = page.id;
        connect(button, &QToolButton::clicked, this, [this, id] { emit pageSelected(id); });

        m_group->addButton(button);
        m_buttons.insert(id, button);
        layout->addWidget(button);
    }

    layout->addStretch();

    auto *searchButton = new QToolButton(this);
    searchButton->setText(tr("Search"));
    searchButton->setToolTip(tr("Search the whole book (Ctrl+Shift+F)"));
    connect(searchButton, &QToolButton::clicked, this, &TopNavBar::searchRequested);
    layout->addWidget(searchButton);

    // No dedicated save icon ships in assets/icons -- a plain text button
    // says what it does without borrowing an unrelated icon.
    m_saveButton = new QToolButton(this);
    m_saveButton->setText(tr("Save"));
    m_saveButton->setToolTip(tr("Save changes (Ctrl+S)"));
    m_saveButton->setEnabled(false);
    connect(m_saveButton, &QToolButton::clicked, this, &TopNavBar::saveRequested);
    layout->addWidget(m_saveButton);

    auto *closeButton = new QToolButton(this);
    closeButton->setText(tr("Close Book"));
    closeButton->setToolTip(tr("Close this book and go back to the welcome page"));
    connect(closeButton, &QToolButton::clicked, this, &TopNavBar::closeBookRequested);
    layout->addWidget(closeButton);

    if (QToolButton *first = m_buttons.value(GroupID::Chapters))
        first->setChecked(true);
}

void TopNavBar::setCurrentPage(GroupID id)
{
    if (QToolButton *button = m_buttons.value(id))
        button->setChecked(true);
}

void TopNavBar::setDirty(bool dirty)
{
    m_saveButton->setEnabled(dirty);
}
