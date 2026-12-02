#!/usr/bin/env bash
# Turns a finished build directory into dist/StoryMaker-Linux-x86_64.AppImage.
# Needs linuxdeploy and linuxdeploy-plugin-qt on PATH, and qmake on PATH (or
# in $QMAKE). Run from the repository root:
#
#   packaging/linux/build-appimage.sh <build-dir>
set -euo pipefail

build=${1:?usage: build-appimage.sh <build-dir>}
export QMAKE=${QMAKE:-$(command -v qmake6 || command -v qmake)}
share=AppDir/usr/share/storymaker

rm -rf AppDir
cmake --install "$build" --prefix "$PWD/AppDir/usr"
packaging/fetch-dictionaries.sh "$share/dictionaries"

# Qt's own strings (dialog buttons and so on); LanguageManager looks for them
# next to the app's catalogs.
for language in es ar; do
    cp "$("$QMAKE" -query QT_INSTALL_TRANSLATIONS)/qtbase_$language.qm" "$share/translations/"
done

mkdir -p dist
export LDAI_OUTPUT=dist/StoryMaker-Linux-x86_64.AppImage
export EXTRA_QT_PLUGINS="svg;"
linuxdeploy --appdir AppDir --plugin qt --output appimage \
    --desktop-file AppDir/usr/share/applications/storymaker.desktop \
    --icon-file AppDir/usr/share/icons/hicolor/256x256/apps/storymaker.png
