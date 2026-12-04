#pragma once

#include <QCoreApplication>
#include <QString>
#include <QStringList>

class QWidget;

// The dialogs that tell the writer a book's file format is changing (see
// BookFormatMigrator): when a book in an older format is opened, before
// the first save that rewrites its file in the current format, and when a
// book is too new for this version of the app.
class BookFormatPrompts
{
    Q_DECLARE_TR_FUNCTIONS(BookFormatPrompts)

public:
    // "the old StoryMaker for Windows format", "book format 2"...
    static QString formatName(int version);

    // Before converting an opened book: what will happen, that the file
    // is untouched until saved, and who will not be able to open it once
    // it is. True to convert and open.
    static bool confirmConversionOnOpen(QWidget *parent, const QString &bookPath, int fromVersion,
                                        const QStringList &steps, const QString &backupDir);

    // After converting, if some data could not be carried over exactly.
    static void showConversionNotes(QWidget *parent, const QString &bookPath, const QStringList &warnings);

    // Before the first save that rewrites a file still in an older format.
    // True to save.
    static bool confirmConversionOnSave(QWidget *parent, const QString &bookPath, int fileVersion,
                                        const QString &backupDir);

    // The book is in a format newer than this build can read. Offers to
    // open the website to get the latest version.
    static void showTooNew(QWidget *parent, const QString &bookPath, int version);

    // The conversion failed; the book stays as it was.
    static void showConversionFailed(QWidget *parent, const QString &bookPath, const QString &reason);

private:
    static QString olderReaders(int version);
};
