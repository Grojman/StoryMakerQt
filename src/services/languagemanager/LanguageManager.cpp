#include "LanguageManager.h"

#include "../apppaths/AppPaths.h"
#include "../logger/Logger.h"

#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QTranslator>

#include <algorithm>

namespace {

const QString kCatalogPrefix = QStringLiteral("storymaker_");
const QString kQtBasePrefix = QStringLiteral("qtbase_");
const QString kCatalogSuffix = QStringLiteral(".qm");

}

QString LanguageManager::translationsDir()
{
    const QStringList dirs = AppPaths::bundledDataDirs(QStringLiteral("translations"));
    return dirs.isEmpty() ? QCoreApplication::applicationDirPath() + QStringLiteral("/translations") : dirs.first();
}

LanguageManager::LanguageManager(QObject *parent)
    : QObject(parent)
{
}

LanguageManager::~LanguageManager()
{
    delete m_appTranslator;
    delete m_qtBaseTranslator;
}

QVector<LanguageManager::AvailableLanguage> LanguageManager::availableLanguages() const
{
    QVector<AvailableLanguage> result;

    const QLocale english(QLocale::English);
    result.append({english, english.nativeLanguageName(), QString()});

    const QDir dir(translationsDir());
    const QStringList entries = dir.entryList({kCatalogPrefix + QStringLiteral("*") + kCatalogSuffix}, QDir::Files);

    for (const QString &fileName : entries) {
        const QString catalogName = fileName.mid(kCatalogPrefix.size(),
            fileName.size() - kCatalogPrefix.size() - kCatalogSuffix.size());

        const QLocale locale(catalogName);
        if (locale.language() == QLocale::C) {
            qCWarning(lcLanguageManager) << "Skipping unrecognized translation file name:" << fileName;
            continue;
        }

        result.append({locale, locale.nativeLanguageName(), catalogName});
    }

    return result;
}

bool LanguageManager::setLanguage(const AvailableLanguage &language)
{
    if (language.catalogName.isEmpty()) {
        // English / source language -- no catalog to load, just drop any
        // active translators so tr() falls back to its source text.
        delete m_appTranslator;
        m_appTranslator = nullptr;
        delete m_qtBaseTranslator;
        m_qtBaseTranslator = nullptr;

        m_currentLocale = language.locale;
        QGuiApplication::setLayoutDirection(language.locale.textDirection());
        emit languageChanged(m_currentLocale);
        return true;
    }

    const QString catalogPath = translationsDir() + QLatin1Char('/') + kCatalogPrefix
        + language.catalogName + kCatalogSuffix;

    auto *appTranslator = new QTranslator(this);
    if (!appTranslator->load(catalogPath)) {
        qCWarning(lcLanguageManager) << "Failed to load translation catalog:" << catalogPath;
        delete appTranslator;
        return false;
    }

    delete m_appTranslator;
    m_appTranslator = appTranslator;
    QCoreApplication::installTranslator(m_appTranslator);

    // Qt's own built-in strings (standard dialog buttons, etc.) -- optional,
    // silently skipped if this particular catalog was not shipped alongside
    // the app.
    delete m_qtBaseTranslator;
    m_qtBaseTranslator = new QTranslator(this);
    const QString qtBasePath = translationsDir() + QLatin1Char('/') + kQtBasePrefix
        + language.catalogName + kCatalogSuffix;
    if (m_qtBaseTranslator->load(qtBasePath))
        QCoreApplication::installTranslator(m_qtBaseTranslator);

    m_currentLocale = language.locale;
    QGuiApplication::setLayoutDirection(language.locale.textDirection());

    emit languageChanged(m_currentLocale);
    return true;
}

bool LanguageManager::setLanguage(const QLocale &locale)
{
    const auto languages = availableLanguages();
    const auto it = std::find_if(languages.begin(), languages.end(), [&locale](const AvailableLanguage &lang) {
        return lang.locale.language() == locale.language();
    });

    if (it == languages.end()) {
        qCWarning(lcLanguageManager) << "No translation catalog available for locale:" << locale.name();
        return false;
    }

    return setLanguage(*it);
}

QLocale LanguageManager::currentLanguage() const
{
    return m_currentLocale;
}
