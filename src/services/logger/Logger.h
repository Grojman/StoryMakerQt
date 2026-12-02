#pragma once

#include <QLoggingCategory>
#include <QString>
#include <QtLogging>

// Formats every qDebug/qInfo/qWarning/qCritical/qFatal call -- from any file,
// under any category below -- into one line (timestamp, level, category,
// file:line) and appends it to Logs/log_yyyyMMdd.txt next to the executable.
// Debug builds also echo to stderr. This is the Qt-side equivalent of the
// C# app's services/logger/Logger.cs.
class Logger
{
public:
    // Installs the message handler and points it at today's log file. Call
    // once, as early as possible in main() -- before any other Qt object
    // that might log is constructed.
    static void install();

    // Appends a line to the log file directly, bypassing the
    // qDebug/QLoggingCategory pipeline. For reporting a crash caught outside
    // normal Qt control flow (std::set_terminate, a try/catch around
    // app.exec()) where no QMessageLogContext exists.
    static void logFatal(const QString &message);

private:
    static void messageHandler(QtMsgType type, const QMessageLogContext &context, const QString &message);
    static void writeLine(const QString &line);
    static QString logFilePath();
};

// One category per service folder under src/services/, so a filter like
// QT_LOGGING_RULES="storymaker.bookfileservice.debug=true" can isolate one
// area at runtime without recompiling. Add one here as a service starts
// logging through it.
Q_DECLARE_LOGGING_CATEGORY(lcApp)
Q_DECLARE_LOGGING_CATEGORY(lcFileService)
Q_DECLARE_LOGGING_CATEGORY(lcBookFileService)
Q_DECLARE_LOGGING_CATEGORY(lcFileTracker)
Q_DECLARE_LOGGING_CATEGORY(lcLanguageManager)
Q_DECLARE_LOGGING_CATEGORY(lcAppSettings)
Q_DECLARE_LOGGING_CATEGORY(lcBookSettings)
Q_DECLARE_LOGGING_CATEGORY(lcThemeManager)
