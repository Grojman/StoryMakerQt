#include "ThemeManager.h"

#include "../apppaths/AppPaths.h"

#include "../logger/Logger.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <algorithm>

namespace {

const QStringList &bundledFontResourcePaths()
{
    static const QStringList paths = {
        QStringLiteral(":/fonts/Libre_Baskerville/LibreBaskerville-Regular.ttf"),
        QStringLiteral(":/fonts/Libre_Baskerville/LibreBaskerville-Bold.ttf"),
        QStringLiteral(":/fonts/Libre_Baskerville/LibreBaskerville-Italic.ttf"),
        QStringLiteral(":/fonts/Sono/Sono-Light.ttf"),
        QStringLiteral(":/fonts/Sono/Sono-Regular.ttf"),
        QStringLiteral(":/fonts/Sono/Sono-Medium.ttf"),
        QStringLiteral(":/fonts/Sono/Sono-SemiBold.ttf"),
        QStringLiteral(":/fonts/Sono/Sono-Bold.ttf"),
    };
    return paths;
}

}

QString ThemeManager::themesDir()
{
    return AppPaths::userDataDir(QStringLiteral("themes"));
}

void ThemeManager::installBundledFonts()
{
    for (const QString &path : bundledFontResourcePaths()) {
        if (QFontDatabase::addApplicationFont(path) == -1)
            qCWarning(lcThemeManager) << "Failed to register bundled font:" << path;
    }
}

ThemeManager::ThemeManager(QObject *parent)
    : QObject(parent)
{
}

QVector<Theme> ThemeManager::availableThemes() const
{
    QVector<Theme> result;

    // Bundled themes first, then the user's own: a user theme with the same
    // name as a bundled one (an edited built-in) replaces it in the list.
    QStringList dirs = AppPaths::bundledDataDirs(QStringLiteral("themes"));
    dirs.append(themesDir());

    for (const QString &dirPath : std::as_const(dirs)) {
        const QDir dir(dirPath);
        const QStringList entries = dir.entryList({QStringLiteral("*.json")}, QDir::Files);

        for (const QString &fileName : entries) {
            QFile file(dir.filePath(fileName));
            if (!file.open(QIODevice::ReadOnly)) {
                qCWarning(lcThemeManager) << "Could not open theme file:" << fileName;
                continue;
            }

            QJsonParseError error;
            const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
            if (error.error != QJsonParseError::NoError || !doc.isObject()) {
                qCWarning(lcThemeManager) << "Invalid JSON in theme file:" << fileName << error.errorString();
                continue;
            }

            const auto theme = Theme::fromJson(doc.object());
            if (!theme) {
                qCWarning(lcThemeManager) << "Theme file missing required fields:" << fileName;
                continue;
            }

            const auto existing = std::find_if(result.begin(), result.end(), [&theme](const Theme &t) {
                return t.name.compare(theme->name, Qt::CaseInsensitive) == 0;
            });
            if (existing != result.end())
                *existing = *theme;
            else
                result.append(*theme);
        }
    }

    return result;
}

QString ThemeManager::themeFileNameFor(const QString &themeName)
{
    QString sanitized = themeName.trimmed().toLower();
    sanitized.replace(QRegularExpression(QStringLiteral("[^a-z0-9]+")), QStringLiteral("-"));
    sanitized = sanitized.trimmed();
    while (sanitized.endsWith(QLatin1Char('-')))
        sanitized.chop(1);
    return sanitized.isEmpty() ? QStringLiteral("theme") : sanitized;
}

bool ThemeManager::saveTheme(const Theme &theme)
{
    const QDir dir(themesDir());

    QFile file(dir.filePath(themeFileNameFor(theme.name) + QStringLiteral(".json")));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        qCWarning(lcThemeManager) << "Could not write theme file:" << file.fileName();
        return false;
    }

    file.write(QJsonDocument(theme.toJson()).toJson(QJsonDocument::Indented));
    file.close();

    if (m_current.name.compare(theme.name, Qt::CaseInsensitive) == 0)
        setTheme(theme.name);

    return true;
}

bool ThemeManager::deleteTheme(const QString &name) const
{
    return QFile::remove(QDir(themesDir()).filePath(themeFileNameFor(name) + QStringLiteral(".json")));
}

bool ThemeManager::setTheme(const QString &name)
{
    const auto themes = availableThemes();
    const auto it = std::find_if(themes.begin(), themes.end(), [&name](const Theme &theme) {
        return theme.name.compare(name, Qt::CaseInsensitive) == 0;
    });

    if (it == themes.end()) {
        qCWarning(lcThemeManager) << "No theme named:" << name;
        return false;
    }

    m_current = *it;
    qApp->setPalette(m_current.palette);
    emit themeChanged(m_current);
    return true;
}
