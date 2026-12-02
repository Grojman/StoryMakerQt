#include "AppSettings.h"

#include "../logger/Logger.h"

#include <QApplication>
#include <QDir>
#include <QFont>
#include <QStandardPaths>

#include <algorithm>

namespace {

const QString kLastOpenedFile = QStringLiteral("app/lastOpenedFile");
const QString kTrackedFolderPath = QStringLiteral("app/trackedFolderPath");
const QString kLanguageCatalog = QStringLiteral("app/languageCatalog");
const QString kSpellCheckLanguage = QStringLiteral("spellcheck/language");
const QString kThemeName = QStringLiteral("app/themeName");
const QString kRecentFilePaths = QStringLiteral("app/recentFilePaths");
const QString kRecentFileOpenedAt = QStringLiteral("app/recentFileOpenedAt");
const QString kUiPointSize = QStringLiteral("fonts/uiPointSize");
const QString kEditorPointSize = QStringLiteral("fonts/editorPointSize");
const QString kAutosaveEnabled = QStringLiteral("autosave/enabled");
const QString kAutosaveDelaySeconds = QStringLiteral("autosave/delaySeconds");

}

QString AppSettings::filePath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    QDir().mkpath(dir);
    return dir + QStringLiteral("/settings.ini");
}

AppSettings::AppSettings()
    : m_settings(filePath(), QSettings::IniFormat)
{
}

void AppSettings::syncAndCheckStatus()
{
    m_settings.sync();
    if (m_settings.status() != QSettings::NoError)
        qCWarning(lcAppSettings) << "Failed to write settings file:" << filePath() << "status:" << m_settings.status();
}

QString AppSettings::lastOpenedFile() const
{
    return m_settings.value(kLastOpenedFile).toString();
}

void AppSettings::setLastOpenedFile(const QString &path)
{
    m_settings.setValue(kLastOpenedFile, path);
    syncAndCheckStatus();
}

QString AppSettings::trackedFolderPath() const
{
    return m_settings.value(kTrackedFolderPath).toString();
}

void AppSettings::setTrackedFolderPath(const QString &path)
{
    m_settings.setValue(kTrackedFolderPath, path);
    syncAndCheckStatus();
}

QString AppSettings::languageCatalog() const
{
    return m_settings.value(kLanguageCatalog).toString();
}

void AppSettings::setLanguageCatalog(const QString &catalogName)
{
    m_settings.setValue(kLanguageCatalog, catalogName);
    syncAndCheckStatus();
}

QString AppSettings::spellCheckLanguage() const
{
    return m_settings.value(kSpellCheckLanguage).toString();
}

void AppSettings::setSpellCheckLanguage(const QString &code)
{
    m_settings.setValue(kSpellCheckLanguage, code);
    syncAndCheckStatus();
}

QString AppSettings::themeName() const
{
    return m_settings.value(kThemeName).toString();
}

void AppSettings::setThemeName(const QString &themeName)
{
    m_settings.setValue(kThemeName, themeName);
    syncAndCheckStatus();
}

AppSettings::FontSizes AppSettings::fontSizes() const
{
    FontSizes sizes;
    sizes.uiPointSize = m_settings.value(kUiPointSize, 0).toInt();
    sizes.editorPointSize = m_settings.value(kEditorPointSize, 0).toInt();
    return sizes;
}

void AppSettings::setFontSizes(const FontSizes &sizes)
{
    m_settings.setValue(kUiPointSize, sizes.uiPointSize);
    m_settings.setValue(kEditorPointSize, sizes.editorPointSize);
    syncAndCheckStatus();
}

void AppSettings::applyFontSizes(const FontSizes &sizes)
{
    if (sizes.uiPointSize > 0) {
        QFont uiFont = QApplication::font();
        uiFont.setPointSize(sizes.uiPointSize);
        QApplication::setFont(uiFont);
    }

    if (sizes.editorPointSize > 0) {
        QFont editorFont = QApplication::font("QTextEdit");
        editorFont.setPointSize(sizes.editorPointSize);
        QApplication::setFont(editorFont, "QTextEdit");
    }
}

bool AppSettings::autosaveEnabled() const
{
    return m_settings.value(kAutosaveEnabled, false).toBool();
}

void AppSettings::setAutosaveEnabled(bool enabled)
{
    m_settings.setValue(kAutosaveEnabled, enabled);
    syncAndCheckStatus();
}

int AppSettings::autosaveDelaySeconds() const
{
    return m_settings.value(kAutosaveDelaySeconds, 3).toInt();
}

void AppSettings::setAutosaveDelaySeconds(int seconds)
{
    m_settings.setValue(kAutosaveDelaySeconds, seconds);
    syncAndCheckStatus();
}

QVector<AppSettings::RecentFile> AppSettings::recentFiles(int max) const
{
    const QStringList paths = m_settings.value(kRecentFilePaths).toStringList();
    const QStringList openedAt = m_settings.value(kRecentFileOpenedAt).toStringList();

    QVector<RecentFile> result;
    const int count = std::min(paths.size(), openedAt.size()); // defensive: two lists could desync if the .ini is hand-edited
    for (int i = 0; i < count && i < max; ++i)
        result.append({paths.at(i), QDateTime::fromString(openedAt.at(i), Qt::ISODate)});

    return result;
}

void AppSettings::addRecentFile(const QString &path, int max)
{
    auto files = recentFiles(max);

    const auto existing = std::find_if(files.begin(), files.end(), [&path](const RecentFile &f) {
        return f.path == path;
    });
    if (existing != files.end())
        files.erase(existing);

    files.prepend({path, QDateTime::currentDateTime()});
    if (files.size() > max)
        files.resize(max);

    QStringList paths;
    QStringList openedAt;
    paths.reserve(files.size());
    openedAt.reserve(files.size());
    for (const RecentFile &f : files) {
        paths << f.path;
        openedAt << f.openedAt.toString(Qt::ISODate);
    }

    m_settings.setValue(kRecentFilePaths, paths);
    m_settings.setValue(kRecentFileOpenedAt, openedAt);
    syncAndCheckStatus();
}
