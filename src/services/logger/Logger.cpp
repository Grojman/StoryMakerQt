#include "Logger.h"

#include "../apppaths/AppPaths.h"

#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QIODevice>
#include <QMutex>
#include <QMutexLocker>
#include <QTextStream>

#include <cstdio>

Q_LOGGING_CATEGORY(lcApp, "storymaker.app")
Q_LOGGING_CATEGORY(lcFileService, "storymaker.fileservice")
Q_LOGGING_CATEGORY(lcBookFileService, "storymaker.bookfileservice")
Q_LOGGING_CATEGORY(lcFileTracker, "storymaker.filetracker")
Q_LOGGING_CATEGORY(lcLanguageManager, "storymaker.languagemanager")
Q_LOGGING_CATEGORY(lcAppSettings, "storymaker.appsettings")
Q_LOGGING_CATEGORY(lcBookSettings, "storymaker.booksettings")
Q_LOGGING_CATEGORY(lcThemeManager, "storymaker.thememanager")

namespace {

QMutex g_logMutex;

const char *levelName(QtMsgType type)
{
    switch (type) {
    case QtDebugMsg:
        return "DEBUG";
    case QtInfoMsg:
        return "INFO";
    case QtWarningMsg:
        return "WARN";
    case QtCriticalMsg:
        return "ERROR";
    case QtFatalMsg:
        return "FATAL";
    }
    return "UNKNOWN";
}

}

QString Logger::logFilePath()
{
    // Per-user and writable -- the executable's own directory is read-only
    // once the app is installed (see AppPaths).
    static const QString dir = AppPaths::userDataDir(QStringLiteral("Logs"));
    return dir + "/log_" + QDate::currentDate().toString("yyyyMMdd") + ".txt";
}

void Logger::writeLine(const QString &line)
{
    // Resolved before taking the lock: the first call creates the directory,
    // and anything that logged from inside that would re-enter this function.
    const QString path = logFilePath();

    QMutexLocker locker(&g_logMutex);

    QFile file(path);
    if (file.open(QIODevice::Append | QIODevice::Text)) {
        QTextStream stream(&file);
        stream << line << Qt::endl;
    }

#ifdef QT_DEBUG
    fprintf(stderr, "%s\n", qPrintable(line));
#endif
}

void Logger::messageHandler(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    const QString timestamp = QDateTime::currentDateTime().toString(Qt::ISODate);
    const QString category = context.category ? QString::fromUtf8(context.category) : QStringLiteral("default");

    QString line = QStringLiteral("[%1] %2 [%3] %4")
                       .arg(timestamp, QString::fromLatin1(levelName(type)), category, message);

    if (context.file)
        line += QStringLiteral(" (%1:%2)").arg(QString::fromUtf8(context.file)).arg(context.line);

    writeLine(line);

    // qFatal() is documented to abort the application after the handler
    // returns; matching that here keeps behavior identical to Qt's default
    // handler for callers that rely on it.
    if (type == QtFatalMsg)
        abort();
}

void Logger::install()
{
    qInstallMessageHandler(&Logger::messageHandler);
}

void Logger::logFatal(const QString &message)
{
    const QString timestamp = QDateTime::currentDateTime().toString(Qt::ISODate);
    writeLine(QStringLiteral("[%1] FATAL [unhandled] %2").arg(timestamp, message));
}
