#include "BookFormatPrompts.h"

#include "../models/AppVersion.h"
#include "../models/BookFormatVersion.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>
#include <QUrl>

namespace {

const char *const kWebsiteUrl = "https://grojman.github.io/StoryMakerQt/";

QString bulleted(const QStringList &lines)
{
    QString text;
    for (const QString &line : lines)
        text += QStringLiteral("• ") + line + QLatin1Char('\n');
    return text.trimmed();
}

}

QString BookFormatPrompts::formatName(int version)
{
    if (version == BookFormatVersion::kLegacy)
        return tr("the old StoryMaker for Windows format");
    return tr("book format %1").arg(version);
}

QString BookFormatPrompts::olderReaders(int version)
{
    if (version == BookFormatVersion::kLegacy)
        return tr("the old StoryMaker for Windows");
    return tr("versions of StoryMaker that only know %1").arg(formatName(version));
}

bool BookFormatPrompts::confirmConversionOnOpen(QWidget *parent, const QString &bookPath, int fromVersion,
                                                const QStringList &steps, const QString &backupDir)
{
    QMessageBox box(parent);
    box.setIcon(QMessageBox::Information);
    box.setWindowTitle(tr("Convert Book"));
    box.setText(tr("\"%1\" is stored in %2. To open it, StoryMaker will convert it to the current %3.")
                    .arg(QFileInfo(bookPath).fileName(), formatName(fromVersion),
                         formatName(BookFormatVersion::kCurrent)));
    box.setInformativeText(
        tr("The file itself is not changed until you save. Saving writes it in the new format, and after that "
           "it can no longer be opened by %1. Autosave stays paused for this book until you save it yourself.\n\n"
           "A copy of the file as it is now has been kept in its backups folder:\n%2")
            .arg(olderReaders(fromVersion), QDir::toNativeSeparators(backupDir)));
    if (!steps.isEmpty())
        box.setDetailedText(bulleted(steps));
    QPushButton *convertButton = box.addButton(tr("Convert and Open"), QMessageBox::AcceptRole);
    box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(convertButton);
    box.exec();
    return box.clickedButton() == convertButton;
}

void BookFormatPrompts::showConversionNotes(QWidget *parent, const QString &bookPath, const QStringList &warnings)
{
    if (warnings.isEmpty())
        return;
    QMessageBox box(parent);
    box.setIcon(QMessageBox::Information);
    box.setWindowTitle(tr("Convert Book"));
    box.setText(tr("\"%1\" was converted. Some things could not be carried over exactly:")
                    .arg(QFileInfo(bookPath).fileName()));
    box.setInformativeText(bulleted(warnings));
    box.exec();
}

bool BookFormatPrompts::confirmConversionOnSave(QWidget *parent, const QString &bookPath, int fileVersion,
                                                const QString &backupDir)
{
    QMessageBox box(parent);
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle(tr("Save in New Format"));
    box.setText(tr("Saving will rewrite \"%1\", currently in %2, in the current %3.")
                    .arg(QFileInfo(bookPath).fileName(), formatName(fileVersion),
                         formatName(BookFormatVersion::kCurrent)));
    box.setInformativeText(
        tr("After this, it can no longer be opened by %1. The file as it was before is kept in its backups "
           "folder:\n%2")
            .arg(olderReaders(fileVersion), QDir::toNativeSeparators(backupDir)));
    QPushButton *saveButton = box.addButton(tr("Save in New Format"), QMessageBox::AcceptRole);
    box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(saveButton);
    box.exec();
    return box.clickedButton() == saveButton;
}

void BookFormatPrompts::showTooNew(QWidget *parent, const QString &bookPath, int version)
{
    QMessageBox box(parent);
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle(tr("Book Made With a Newer StoryMaker"));
    box.setText(tr("\"%1\" was saved by a newer version of StoryMaker, in %2.")
                    .arg(QFileInfo(bookPath).fileName(), formatName(version)));
    box.setInformativeText(tr("This version (%1) can only open books up to %2, so the book was not opened and "
                              "has not been changed. Install the latest StoryMaker to open it.")
                               .arg(currentAppVersion(), formatName(BookFormatVersion::kCurrent)));
    QPushButton *websiteButton = box.addButton(tr("Get the Latest Version"), QMessageBox::AcceptRole);
    box.addButton(QMessageBox::Close);
    box.exec();
    if (box.clickedButton() == websiteButton)
        QDesktopServices::openUrl(QUrl(QString::fromLatin1(kWebsiteUrl)));
}

void BookFormatPrompts::showConversionFailed(QWidget *parent, const QString &bookPath, const QString &reason)
{
    QMessageBox::warning(parent, tr("Cannot Convert Book"),
                         tr("\"%1\" could not be converted, so it was not opened. The file has not been changed.\n\n%2")
                             .arg(QFileInfo(bookPath).fileName(), reason));
}
