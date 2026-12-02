#pragma once

#include <QString>

// Format/app version stamped into every book file on save, so a future
// version of the app can tell how an on-disk book was last written and
// decide whether/how to migrate it.
//
// The number itself lives in one place, CMakeLists.txt's project(VERSION),
// and reaches the app as the STORYMAKER_VERSION compile definition. The
// fallback only applies to code built outside the app target (the tests).
#ifndef STORYMAKER_VERSION
#define STORYMAKER_VERSION "0.0.0-dev"
#endif

inline QString currentAppVersion()
{
    return QStringLiteral(STORYMAKER_VERSION);
}
