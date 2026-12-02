#pragma once

#include <QString>
#include <QStringList>

// Where the app's own files live once it is installed. Two different
// questions, deliberately two different answers:
//
// - Read-only data shipped with the app (bundled themes, compiled
//   translation catalogs): next to the executable in a build tree or a
//   portable/Windows layout, under ../share/storymaker in a Linux prefix
//   install, under ../Resources inside a macOS bundle.
// - Anything the app itself writes (logs, user-made themes, backups, the
//   personal spelling dictionary): always under
//   QStandardPaths::AppDataLocation -- an installed app's own directory
//   (Program Files, /usr, an AppImage mount, a signed .app) is read-only.
namespace AppPaths {

// Every existing directory named `subdir` that shipped with the app, most
// specific first. Empty if none exists.
QStringList bundledDataDirs(const QString &subdir);

// Writable per-user directory named `subdir`, created on demand.
QString userDataDir(const QString &subdir);

}
