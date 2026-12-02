#pragma once

#include "../../models/WordCountTypes.h"

#include <QDialog>

#include <optional>

class QComboBox;
class QSpinBox;

// Modal add/edit form for one WordCountGoal: "Write <amount> <metric> per
// <period>". Reused for both "new goal" and "edit goal" via getGoal()'s
// `initial` parameter, same idiom as chronology/EventDialog.
class WordCountGoalDialog : public QDialog
{
    Q_OBJECT

public:
    struct Result
    {
        WordCountMetric metric = WordCountMetric::Words;
        int amount = 0;
        WordCountPeriod period = WordCountPeriod::Day;
    };

    // `initial` has no default -- pass Result{} explicitly for the "new
    // goal" case. (A default argument here would need Result's own default
    // member initializers before Result -- a nested class -- is done being
    // defined, which GCC rejects as a circular complete-class-context
    // dependency; simplest to just not rely on it.)
    static std::optional<Result> getGoal(QWidget *parent, const QString &title, const Result &initial);

private:
    explicit WordCountGoalDialog(QWidget *parent = nullptr);

    void setValues(const Result &values);
    Result values() const;

    QSpinBox *m_amountSpin = nullptr;
    QComboBox *m_metricCombo = nullptr;
    QComboBox *m_periodCombo = nullptr;
};
