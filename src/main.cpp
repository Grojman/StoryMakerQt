#include <QApplication>
#include <QCoreApplication>
#include <QFile>
#include <QIcon>
#include <QLocale>
#include <QMessageBox>
#include <QString>

#include "MainWindow.h"
#include "models/AppVersion.h"
#include "services/appsettings/AppSettings.h"
#include "services/bookfileservice/BookFileService.h"
#include "services/filetracker/FileTracker.h"
#include "services/languagemanager/LanguageManager.h"
#include "services/logger/Logger.h"
#include "services/spellchecker/SpellChecker.h"
#include "services/thememanager/ThemeManager.h"

#include <exception>

namespace {

// Qt does not guarantee that an exception thrown from a slot invoked by the
// event loop unwinds cleanly across every platform -- std::set_terminate is
// the reliable backstop; the try/catch around app.exec() below is a
// best-effort improvement where it does work.
void logTerminate()
{
    Logger::logFatal(QStringLiteral("std::terminate called (uncaught exception or noexcept violation)"));
    std::abort();
}

}

int main(int argc, char *argv[])
{
    // AppSettings and Logger resolve their paths via QStandardPaths, which
    // factors in these names -- set them explicitly, and before anything can
    // log, rather than relying on the built executable's filename.
    QCoreApplication::setOrganizationName(QStringLiteral("StoryMaker"));
    QCoreApplication::setApplicationName(QStringLiteral("StoryMaker"));
    QCoreApplication::setApplicationVersion(currentAppVersion());

    Logger::install();
    std::set_terminate(&logTerminate);

    QApplication app(argc, argv);
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app-icon.svg")));
    // Wayland compositors and most Linux docks take a window's icon from the
    // installed .desktop file with this name, not from the window itself.
    QGuiApplication::setDesktopFileName(QStringLiteral("storymaker"));

    ThemeManager::installBundledFonts();

    AppSettings appSettings;
    ThemeManager themeManager;
    QString themeName = appSettings.themeName();
    if (themeName.isEmpty())
        themeName = QStringLiteral("Dark"); // the only theme the C# app ever shipped
    if (!themeManager.setTheme(themeName))
        themeManager.setTheme(QStringLiteral("Dark"));
    AppSettings::applyFontSizes(appSettings.fontSizes());

    LanguageManager languageManager;
    const QString savedLanguageCatalog = appSettings.languageCatalog();
    if (!savedLanguageCatalog.isEmpty())
        languageManager.setLanguage(QLocale(savedLanguageCatalog)); // no-op, harmlessly, if that catalog's .qm is missing

    if (SpellChecker::isAvailable()) {
        const QString spellLanguage = appSettings.spellCheckLanguage();
        if (spellLanguage.isEmpty())
            SpellChecker::instance().setLanguage(SpellChecker::instance().defaultLanguage());
        else if (spellLanguage != QLatin1String(AppSettings::kSpellCheckOff))
            SpellChecker::instance().setLanguage(spellLanguage); // stays off, harmlessly, if that dictionary is gone
    }

    FileTracker fileTracker;
    BookFileService bookFileService;

    MainWindow window(fileTracker, appSettings, bookFileService, themeManager, languageManager);
    window.show();

    // A file path argument opens straight into the book workspace, skipping
    // the welcome page -- e.g. double-clicking a .bkf, or a shell/OS
    // "open with" association.
    const bool recovered = window.offerCrashRecovery();

    const QStringList args = QCoreApplication::arguments();
    if (!recovered && args.size() > 1) {
        const QString requestedPath = args.at(1);
        bool opened = false;
        bool reported = false;

        if (QFile::exists(requestedPath)) {
            if (const auto session = bookFileService.openBook(requestedPath)) {
                opened = window.enterBookWorkspace(*session, &reported);
                if (!opened)
                    bookFileService.closeBook(session->sessionId); // not loaded -- don't leave it locked
            }
        }

        if (!opened && !reported) {
            QMessageBox::warning(&window, QObject::tr("Cannot Open Book"),
                QObject::tr("\"%1\" could not be opened. It may be missing, corrupted, or already "
                            "open elsewhere. Starting on the welcome page instead.").arg(requestedPath));
        }
    }

    try {
        return app.exec();
    } catch (const std::exception &ex) {
        Logger::logFatal(QStringLiteral("Uncaught exception from event loop: %1").arg(QString::fromUtf8(ex.what())));
        return 1;
    } catch (...) {
        Logger::logFatal(QStringLiteral("Uncaught non-standard exception from event loop"));
        return 1;
    }
}
