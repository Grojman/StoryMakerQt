#pragma once

#include "../models/GroupID.h"

#include <QCoreApplication>
#include <QString>
#include <QVector>

struct NavPageInfo
{
    GroupID id;
    QString iconPath; // ":/icons/xxx.svg", see assets/assets.qrc
    QString label;
};

// Single source of truth for the book workspace's tab list -- both
// TopNavBar and RadialNavDialog build themselves from this, the same way
// the C# app's client/main.js has exactly one `pages` object feeding both
// its (never-built) top bar and its Ctrl+Tab radial wheel. Order here is
// display order in both.
//
// Returns a freshly-built vector on every call rather than a cached one:
// label goes through tr(), and the app supports switching language at
// runtime (LanguageManager::languageChanged) -- callers that keep UI built
// from this around should rebuild it on that signal, same as MainPage does
// for fonts on ThemeManager::themeChanged.
class NavPages
{
    Q_DECLARE_TR_FUNCTIONS(NavPages)

public:
    static QVector<NavPageInfo> all();
};
