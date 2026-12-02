#include "AppPaths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

namespace AppPaths {

QStringList bundledDataDirs(const QString &subdir)
{
    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
        appDir + QLatin1Char('/') + subdir,
        appDir + QStringLiteral("/../share/storymaker/") + subdir,
        appDir + QStringLiteral("/../Resources/") + subdir,
    };

    QStringList result;
    for (const QString &candidate : candidates) {
        const QFileInfo info(candidate);
        if (!info.isDir())
            continue;
        const QString canonical = info.canonicalFilePath();
        if (!result.contains(canonical))
            result.append(canonical);
    }
    return result;
}

QString userDataDir(const QString &subdir)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QLatin1Char('/') + subdir;
    QDir().mkpath(dir);
    return dir;
}

}
