#include "RadialNavDialog.h"

#include "../NavPages.h"

#include <QApplication>
#include <QCursor>
#include <QIcon>
#include <QLabel>
#include <QScreen>
#include <QToolButton>

#include <cmath>

namespace {
constexpr int kWheelSize = 360;
constexpr int kOptionSize = 48;
constexpr int kCenterIconSize = 56;
}

RadialNavDialog::RadialNavDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(kWheelSize, kWheelSize);
    setStyleSheet(QStringLiteral(
        "RadialNavDialog { background: rgba(30, 30, 30, 235); border-radius: %1px; }"
        "QToolButton { border: none; border-radius: %2px; background: rgba(255, 255, 255, 20); }"
        "QToolButton:hover { background: rgba(255, 255, 255, 60); }")
        .arg(kWheelSize / 2).arg(kOptionSize / 2));

    m_centerIcon = new QLabel(this);
    m_centerIcon->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_centerIcon->setGeometry((kWheelSize - kCenterIconSize) / 2, (kWheelSize - kCenterIconSize) / 2,
                               kCenterIconSize, kCenterIconSize);

    for (const NavPageInfo &page : NavPages::all()) {
        auto *button = new QToolButton(this);
        button->setIcon(QIcon(page.iconPath));
        button->setIconSize(QSize(kOptionSize - 12, kOptionSize - 12));
        button->setFixedSize(kOptionSize, kOptionSize);
        button->setToolTip(page.label);
        button->hide();

        const GroupID id = page.id;
        connect(button, &QToolButton::clicked, this, [this, id] {
            hide();
            emit picked(id);
        });

        m_optionButtons.append({ id, button });
    }
}

void RadialNavDialog::openFor(GroupID current)
{
    const QVector<NavPageInfo> pages = NavPages::all();

    for (const NavPageInfo &page : pages) {
        if (page.id == current)
            m_centerIcon->setPixmap(QIcon(page.iconPath).pixmap(kCenterIconSize, kCenterIconSize));
    }

    QVector<GroupID> outer;
    for (const NavPageInfo &page : pages) {
        if (page.id != current)
            outer.append(page.id);
    }

    constexpr double centerX = kWheelSize / 2.0;
    constexpr double centerY = kWheelSize / 2.0;
    constexpr double radius = kWheelSize / 2.0 - kOptionSize * 0.75;

    for (auto &[id, button] : m_optionButtons) {
        if (id == current) {
            button->hide();
            continue;
        }

        const int i = static_cast<int>(outer.indexOf(id));
        const double angle = (2.0 * M_PI / outer.size()) * i;
        const double x = centerX + radius * std::cos(angle) - kOptionSize / 2.0;
        const double y = centerY + radius * std::sin(angle) - kOptionSize / 2.0;
        button->move(static_cast<int>(x), static_cast<int>(y));
        button->show();
    }

    if (parentWidget()) {
        const QPoint center = parentWidget()->mapToGlobal(parentWidget()->rect().center());
        move(center.x() - kWheelSize / 2, center.y() - kWheelSize / 2);
    }

    show();
    raise();
}

std::optional<GroupID> RadialNavDialog::hoveredPage() const
{
    QWidget *under = QApplication::widgetAt(QCursor::pos());
    for (const auto &[id, button] : m_optionButtons) {
        if (button == under)
            return id;
    }
    return std::nullopt;
}
