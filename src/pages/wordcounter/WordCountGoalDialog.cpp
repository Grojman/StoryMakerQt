#include "WordCountGoalDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {
constexpr int kAmountMax = 999999;
}

WordCountGoalDialog::WordCountGoalDialog(QWidget *parent)
    : QDialog(parent)
{
    m_amountSpin = new QSpinBox;
    m_amountSpin->setRange(1, kAmountMax);

    m_metricCombo = new QComboBox;
    for (auto metric : { WordCountMetric::Characters, WordCountMetric::Words, WordCountMetric::Pages })
        m_metricCombo->addItem(WordCountI18n::metricDisplayName(metric), static_cast<int>(metric));

    m_periodCombo = new QComboBox;
    for (auto period : { WordCountPeriod::Day, WordCountPeriod::Week, WordCountPeriod::Month })
        m_periodCombo->addItem(WordCountI18n::periodDisplayName(period), static_cast<int>(period));

    auto *form = new QFormLayout;
    form->addRow(tr("Write:"), m_amountSpin);
    form->addRow(tr("Measured in:"), m_metricCombo);
    form->addRow(tr("Per:"), m_periodCombo);

    auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addLayout(form);
    mainLayout->addWidget(buttonBox);

    connect(buttonBox, &QDialogButtonBox::accepted, this, &WordCountGoalDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &WordCountGoalDialog::reject);

    setMinimumWidth(320);
}

void WordCountGoalDialog::setValues(const Result &values)
{
    m_amountSpin->setValue(values.amount);
    m_metricCombo->setCurrentIndex(m_metricCombo->findData(static_cast<int>(values.metric)));
    m_periodCombo->setCurrentIndex(m_periodCombo->findData(static_cast<int>(values.period)));
}

WordCountGoalDialog::Result WordCountGoalDialog::values() const
{
    Result result;
    result.amount = m_amountSpin->value();
    result.metric = static_cast<WordCountMetric>(m_metricCombo->currentData().toInt());
    result.period = static_cast<WordCountPeriod>(m_periodCombo->currentData().toInt());
    return result;
}

std::optional<WordCountGoalDialog::Result> WordCountGoalDialog::getGoal(QWidget *parent, const QString &title,
                                                                         const Result &initial)
{
    WordCountGoalDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.setValues(initial);

    if (dialog.exec() != QDialog::Accepted)
        return std::nullopt;

    return dialog.values();
}
