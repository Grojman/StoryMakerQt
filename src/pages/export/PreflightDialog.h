#pragma once

#include "../../services/pdfexporter/PrintPreflight.h"

#include <QDialog>

// Lists PrintPreflight's findings, warnings first.
class PreflightDialog : public QDialog
{
    Q_OBJECT

public:
    // Shows `issues` (or "no problems found") with a single Close button.
    static void showIssues(QWidget *parent, const QString &title, const QVector<PrintPreflight::Issue> &issues);

    // Before generating: shows `issues` with a "proceed" button and Cancel.
    // Returns true straight away, showing nothing, if there are no warnings.
    static bool confirmIssues(QWidget *parent, const QString &title, const QVector<PrintPreflight::Issue> &issues,
                              const QString &proceedText);

private:
    PreflightDialog(QWidget *parent, const QString &title, const QVector<PrintPreflight::Issue> &issues,
                    const QString &proceedText);
};
