#include "PreflightDialog.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

#include <algorithm>

PreflightDialog::PreflightDialog(QWidget *parent, const QString &title, const QVector<PrintPreflight::Issue> &issues,
                                 const QString &proceedText)
    : QDialog(parent)
{
    setWindowTitle(title);
    resize(620, 360);

    auto *layout = new QVBoxLayout(this);

    if (issues.isEmpty()) {
        layout->addWidget(new QLabel(tr("No problems found.")));
    } else {
        auto *intro = new QLabel(PrintPreflight::hasWarnings(issues)
                                     ? tr("Some things may cause problems when the book is printed:")
                                     : tr("Nothing should stop the book from printing, but note:"));
        intro->setWordWrap(true);
        layout->addWidget(intro);

        QVector<PrintPreflight::Issue> sorted = issues;
        std::stable_sort(sorted.begin(), sorted.end(), [](const auto &a, const auto &b) {
            return a.severity == PrintPreflight::Issue::Severity::Warning
                && b.severity != PrintPreflight::Issue::Severity::Warning;
        });

        auto *list = new QListWidget;
        list->setWordWrap(true);
        list->setSelectionMode(QAbstractItemView::NoSelection);
        list->setFocusPolicy(Qt::NoFocus);
        const QIcon warningIcon = style()->standardIcon(QStyle::SP_MessageBoxWarning);
        const QIcon noteIcon = style()->standardIcon(QStyle::SP_MessageBoxInformation);
        for (const PrintPreflight::Issue &issue : std::as_const(sorted)) {
            const bool isWarning = issue.severity == PrintPreflight::Issue::Severity::Warning;
            auto *item = new QListWidgetItem(isWarning ? warningIcon : noteIcon, issue.message);
            item->setToolTip(isWarning ? tr("Warning") : tr("Note"));
            list->addItem(item);
        }
        layout->addWidget(list, 1);
    }

    auto *buttons = new QDialogButtonBox;
    if (proceedText.isEmpty()) {
        buttons->addButton(QDialogButtonBox::Close);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    } else {
        QPushButton *proceed = buttons->addButton(proceedText, QDialogButtonBox::AcceptRole);
        buttons->addButton(QDialogButtonBox::Cancel);
        proceed->setDefault(false);
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    }
    layout->addWidget(buttons);
}

void PreflightDialog::showIssues(QWidget *parent, const QString &title, const QVector<PrintPreflight::Issue> &issues)
{
    PreflightDialog dialog(parent, title, issues, QString());
    dialog.exec();
}

bool PreflightDialog::confirmIssues(QWidget *parent, const QString &title,
                                    const QVector<PrintPreflight::Issue> &issues, const QString &proceedText)
{
    if (!PrintPreflight::hasWarnings(issues))
        return true;
    PreflightDialog dialog(parent, title, issues, proceedText);
    return dialog.exec() == QDialog::Accepted;
}
