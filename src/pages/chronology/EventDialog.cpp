#include "EventDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {

constexpr int kDurationMax = 999999;
constexpr int kPositionRange = 999999;

// Fixed display order for the unit combos -- shortest to longest, same
// list as TimeUnit itself.
constexpr TimeUnit kUnitOrder[] = {
    TimeUnit::Seconds, TimeUnit::Minutes, TimeUnit::Hours, TimeUnit::Days,
    TimeUnit::Weeks, TimeUnit::Months, TimeUnit::Years,
};

void fillUnitCombo(QComboBox *combo)
{
    for (TimeUnit unit : kUnitOrder)
        combo->addItem(timeUnitDisplayName(unit), static_cast<int>(unit));
}

}

EventDialog::EventDialog(QWidget *parent)
    : QDialog(parent)
{
    m_nameEdit = new QLineEdit;
    m_nameEdit->setPlaceholderText(tr("Event title"));

    m_durationSpin = new QSpinBox;
    m_durationSpin->setRange(0, kDurationMax);
    m_durationUnitCombo = new QComboBox;
    fillUnitCombo(m_durationUnitCombo);

    auto *durationLayout = new QHBoxLayout;
    durationLayout->addWidget(m_durationSpin, 1);
    durationLayout->addWidget(m_durationUnitCombo);

    // Position may be negative -- "time 0" is just an arbitrary reference
    // point the author picked, not necessarily the story's actual start, so
    // an event can legitimately happen before it.
    m_positionSpin = new QSpinBox;
    m_positionSpin->setRange(-kPositionRange, kPositionRange);
    m_positionUnitCombo = new QComboBox;
    fillUnitCombo(m_positionUnitCombo);

    auto *positionLayout = new QHBoxLayout;
    positionLayout->addWidget(m_positionSpin, 1);
    positionLayout->addWidget(m_positionUnitCombo);

    auto *form = new QFormLayout;
    form->addRow(tr("Title:"), m_nameEdit);
    form->addRow(tr("Duration:"), durationLayout);
    form->addRow(tr("Position (from time 0):"), positionLayout);

    auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addLayout(form);
    mainLayout->addWidget(buttonBox);

    connect(buttonBox, &QDialogButtonBox::accepted, this, &EventDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &EventDialog::reject);

    setMinimumWidth(360);
}

void EventDialog::setValues(const Result &values)
{
    m_nameEdit->setText(values.name);
    m_durationSpin->setValue(values.duration.value());
    m_durationUnitCombo->setCurrentIndex(m_durationUnitCombo->findData(static_cast<int>(values.duration.unit())));
    m_positionSpin->setValue(values.position.value());
    m_positionUnitCombo->setCurrentIndex(m_positionUnitCombo->findData(static_cast<int>(values.position.unit())));
}

EventDialog::Result EventDialog::values() const
{
    Result result;
    result.name = m_nameEdit->text().trimmed();
    result.duration = TimeValue(m_durationSpin->value(),
                                 static_cast<TimeUnit>(m_durationUnitCombo->currentData().toInt()));
    result.position = TimeValue(m_positionSpin->value(),
                                 static_cast<TimeUnit>(m_positionUnitCombo->currentData().toInt()));
    return result;
}

std::optional<EventDialog::Result> EventDialog::getEvent(QWidget *parent, const QString &title, const Result &initial)
{
    EventDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.setValues(initial);

    while (true) {
        if (dialog.exec() != QDialog::Accepted)
            return std::nullopt;

        Result result = dialog.values();
        if (result.name.isEmpty()) {
            QMessageBox::warning(&dialog, title, tr("Give the event a title before saving it."));
            continue;
        }
        return result;
    }
}
