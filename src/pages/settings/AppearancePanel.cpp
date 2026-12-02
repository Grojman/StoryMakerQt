#include "AppearancePanel.h"

#include "ThemeEditorDialog.h"
#include "../../services/appsettings/AppSettings.h"
#include "../../services/thememanager/ThemeManager.h"

#include <QHBoxLayout>
#include <QIcon>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <algorithm>

namespace {

QIcon themeSwatchIcon(const Theme &theme)
{
    QPixmap pixmap(20, 20);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(theme.palette.color(QPalette::WindowText), 1));
    painter.setBrush(theme.palette.color(QPalette::Window));
    painter.drawEllipse(0, 0, 19, 19);
    painter.setPen(Qt::NoPen);
    painter.setBrush(theme.accents.primary);
    painter.drawEllipse(5, 5, 9, 9);

    return QIcon(pixmap);
}

}

AppearancePanel::AppearancePanel(ThemeManager &themeManager, AppSettings &appSettings, QWidget *parent)
    : QWidget(parent)
    , m_themeManager(themeManager)
    , m_appSettings(appSettings)
{
    m_themeList = new QListWidget;

    auto *newButton = new QPushButton(tr("New Theme..."));
    m_editButton = new QPushButton(tr("Edit..."));
    m_deleteButton = new QPushButton(tr("Delete"));

    auto *buttonsRow = new QHBoxLayout;
    buttonsRow->addWidget(newButton);
    buttonsRow->addWidget(m_editButton);
    buttonsRow->addWidget(m_deleteButton);
    buttonsRow->addStretch();

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(m_themeList, 1);
    mainLayout->addLayout(buttonsRow);

    connect(m_themeList, &QListWidget::currentItemChanged, this, &AppearancePanel::onCurrentThemeChanged);
    connect(newButton, &QPushButton::clicked, this, &AppearancePanel::onNewThemeClicked);
    connect(m_editButton, &QPushButton::clicked, this, &AppearancePanel::onEditThemeClicked);
    connect(m_deleteButton, &QPushButton::clicked, this, &AppearancePanel::onDeleteThemeClicked);

    refreshThemeList();
}

void AppearancePanel::refreshThemeList()
{
    const QSignalBlocker blocker(m_themeList);

    m_themeList->clear();
    QListWidgetItem *currentItem = nullptr;
    for (const Theme &theme : m_themeManager.availableThemes()) {
        auto *item = new QListWidgetItem(themeSwatchIcon(theme), theme.name);
        m_themeList->addItem(item);
        if (theme.name.compare(m_themeManager.current().name, Qt::CaseInsensitive) == 0)
            currentItem = item;
    }

    if (currentItem)
        m_themeList->setCurrentItem(currentItem);

    const bool hasSelection = m_themeList->currentItem() != nullptr;
    m_editButton->setEnabled(hasSelection);
    m_deleteButton->setEnabled(hasSelection);
}

void AppearancePanel::onCurrentThemeChanged(QListWidgetItem *current, QListWidgetItem *previous)
{
    Q_UNUSED(previous)

    m_editButton->setEnabled(current != nullptr);
    m_deleteButton->setEnabled(current != nullptr);
    if (!current)
        return;

    m_themeManager.setTheme(current->text());
    m_appSettings.setThemeName(current->text());
}

void AppearancePanel::onNewThemeClicked()
{
    Theme starting = m_themeManager.current();
    starting.name = tr("Custom Theme");

    const auto result = ThemeEditorDialog::editTheme(this, tr("New Theme"), starting);
    if (!result)
        return;

    const auto existing = m_themeManager.availableThemes();
    const bool collides = std::any_of(existing.begin(), existing.end(), [&result](const Theme &t) {
        return t.name.compare(result->name, Qt::CaseInsensitive) == 0;
    });
    if (collides) {
        if (QMessageBox::question(this, tr("Theme Exists"),
                tr("A theme named \"%1\" already exists. Overwrite it?").arg(result->name)) != QMessageBox::Yes) {
            return;
        }
    }

    m_themeManager.saveTheme(*result);
    m_appSettings.setThemeName(result->name);
    refreshThemeList();
}

void AppearancePanel::onEditThemeClicked()
{
    QListWidgetItem *current = m_themeList->currentItem();
    if (!current)
        return;

    const auto existing = m_themeManager.availableThemes();
    const auto it = std::find_if(existing.begin(), existing.end(), [current](const Theme &t) {
        return t.name.compare(current->text(), Qt::CaseInsensitive) == 0;
    });
    if (it == existing.end())
        return;

    const QString originalName = it->name;
    const auto result = ThemeEditorDialog::editTheme(this, tr("Edit Theme"), *it);
    if (!result)
        return;

    if (result->name.compare(originalName, Qt::CaseInsensitive) != 0)
        m_themeManager.deleteTheme(originalName); // renamed -- don't leave the old file behind

    m_themeManager.saveTheme(*result);
    m_appSettings.setThemeName(result->name);
    refreshThemeList();
}

void AppearancePanel::onDeleteThemeClicked()
{
    QListWidgetItem *current = m_themeList->currentItem();
    if (!current)
        return;

    if (QMessageBox::question(this, tr("Delete Theme"),
            tr("Delete \"%1\"? This cannot be undone.").arg(current->text())) != QMessageBox::Yes) {
        return;
    }

    const QString deletedName = current->text();
    if (!m_themeManager.deleteTheme(deletedName)) {
        QMessageBox::information(this, tr("Delete Theme"),
            tr("\"%1\" is a built-in theme and cannot be deleted.").arg(deletedName));
        return;
    }

    if (deletedName.compare(m_themeManager.current().name, Qt::CaseInsensitive) == 0) {
        const auto remaining = m_themeManager.availableThemes();
        if (!remaining.isEmpty()) {
            m_themeManager.setTheme(remaining.first().name);
            m_appSettings.setThemeName(remaining.first().name);
        }
    }

    refreshThemeList();
}

QVector<SettingsSearchEntry> AppearancePanel::searchEntries() const
{
    return {
        { tr("Theme"), m_themeList },
        { tr("Custom theme colors"), m_themeList },
        { tr("New theme"), m_themeList },
    };
}
