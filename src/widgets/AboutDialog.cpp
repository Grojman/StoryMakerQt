#include "AboutDialog.h"

#include "../models/AppVersion.h"
#include "../services/apppaths/AppPaths.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QPushButton>
#include <QStandardPaths>
#include <QTextBrowser>
#include <QUrl>
#include <QVBoxLayout>

void AboutDialog::show(QWidget *parent)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(QCoreApplication::translate("AboutDialog", "About StoryMaker"));

    auto *iconLabel = new QLabel;
    iconLabel->setPixmap(QIcon(QStringLiteral(":/icons/app-icon.svg")).pixmap(96, 96));
    iconLabel->setAlignment(Qt::AlignTop);

    auto *titleLabel = new QLabel(QStringLiteral("<h2>StoryMaker</h2>"));
    auto *versionLabel = new QLabel(QCoreApplication::translate("AboutDialog", "Version %1").arg(currentAppVersion()));
    auto *taglineLabel = new QLabel(QCoreApplication::translate("AboutDialog", "A writing studio for novelists: manuscript, characters, locations, "
                                           "timeline, plots and notes in one place."));
    taglineLabel->setWordWrap(true);

    auto *headingLayout = new QVBoxLayout;
    headingLayout->addWidget(titleLabel);
    headingLayout->addWidget(versionLabel);
    headingLayout->addWidget(taglineLabel);
    headingLayout->addStretch();

    auto *headerLayout = new QHBoxLayout;
    headerLayout->addWidget(iconLabel);
    headerLayout->addLayout(headingLayout, 1);

    auto *notices = new QTextBrowser;
    notices->setOpenExternalLinks(true);
    notices->setHtml(QCoreApplication::translate("AboutDialog", 
        "<p><b>Third-party components</b></p>"
        "<p>StoryMaker is built with the following software. Each remains under its own license.</p>"
        "<ul>"
        "<li><b>Qt %1</b> - GNU LGPL version 3. Qt is dynamically linked; you may replace the Qt libraries "
        "shipped with StoryMaker with your own build. Source: <a href=\"https://www.qt.io\">qt.io</a></li>"
        "<li><b>QuaZip</b> - GNU LGPL version 2.1 with a static linking exception. "
        "Source: <a href=\"https://github.com/stachenov/quazip\">github.com/stachenov/quazip</a></li>"
        "<li><b>zlib</b> - zlib license.</li>"
        "<li><b>Hunspell</b> (spell checking, when available) - GNU LGPL / GPL / MPL tri-license. "
        "Spelling dictionaries carry their own licenses.</li>"
        "<li><b>Libre Baskerville</b> and <b>Sono</b> typefaces - SIL Open Font License 1.1.</li>"
        "</ul>").arg(QString::fromLatin1(qVersion())));
    notices->setMinimumHeight(220);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    QPushButton *dataButton = buttons->addButton(QCoreApplication::translate("AboutDialog", "Open Data Folder"), QDialogButtonBox::ActionRole);
    dataButton->setToolTip(QCoreApplication::translate("AboutDialog", "Logs, backups and custom themes are kept here"));
    QObject::connect(dataButton, &QPushButton::clicked, &dialog, [] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(
            QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)));
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    auto *layout = new QVBoxLayout(&dialog);
    layout->addLayout(headerLayout);
    layout->addWidget(notices, 1);
    layout->addWidget(buttons);

    dialog.resize(520, 460);
    dialog.exec();
}
