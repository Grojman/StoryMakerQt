#pragma once

#include "../../models/TimeValue.h"

#include <QDialog>
#include <QString>

#include <optional>

class QComboBox;
class QLineEdit;
class QSpinBox;

// Modal add/edit form for one custom ChronologyEvent: a title plus its
// duration and position (see TimeValue) -- see ChronologyPage, the only
// caller. Reused for both "new event" and "edit event" via getEvent()'s
// `initial` parameter; the dialog itself has no notion of which case it is,
// it just hands back whatever the fields hold on accept.
class EventDialog : public QDialog
{
    Q_OBJECT

public:
    struct Result
    {
        QString name;
        TimeValue duration;
        TimeValue position;
    };

    // Shows the dialog modally. `initial`, if given, prefills every field
    // (the edit case); otherwise starts blank/zeroed (the new-event case).
    // Returns nullopt if the user cancelled or never gave the event a name.
    static std::optional<Result> getEvent(QWidget *parent, const QString &title,
                                           const Result &initial = {});

private:
    explicit EventDialog(QWidget *parent = nullptr);

    void setValues(const Result &values);
    Result values() const;

    QLineEdit *m_nameEdit = nullptr;
    QSpinBox *m_durationSpin = nullptr;
    QComboBox *m_durationUnitCombo = nullptr;
    QSpinBox *m_positionSpin = nullptr;
    QComboBox *m_positionUnitCombo = nullptr;
};
