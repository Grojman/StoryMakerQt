#!/usr/bin/env bash
# Collects a self-contained Windows build in dist/StoryMaker: the app plus
# every library, plugin, dictionary and license it needs. Run from the
# repository root in an MSYS2 UCRT64 shell:
#
#   packaging/windows/build-dist.sh <build-dir>
set -euo pipefail

build=${1:?usage: build-dist.sh <build-dir>}
dist=dist/StoryMaker

rm -rf "$dist"
cmake --install "$build" --prefix "$PWD/dist/install"
mv dist/install/bin "$dist"
rm -rf dist/install

windeployqt6 --no-translations --no-compiler-runtime "$dist/StoryMakerQt.exe"

# windeployqt only knows about Qt. ldd is recursive, so one pass over the
# executable and the plugins finds everything else.
find "$dist" \( -name '*.exe' -o -name '*.dll' \) -print0 | xargs -0 -n1 ldd \
    | awk '$3 ~ /^\/ucrt64\/bin\// { print $3 }' | sort -u > dist/libraries.txt
while read -r library; do cp -n "$library" "$dist/"; done < dist/libraries.txt

# License texts of the packages all the shipped libraries came from (whether
# copied above or by windeployqt), and their exact versions (what the LGPL
# needs to identify the matching source).
mkdir -p "$dist/licenses"
for library in "$dist"/*.dll; do pacman -Qqo "/ucrt64/bin/${library##*/}"; done | sort -u > dist/packages.txt
for required in quazip hunspell qt6-base; do grep -q -- "-$required\$" dist/packages.txt; done
while read -r package; do
    pacman -Qlq "$package" | { grep '^/ucrt64/share/licenses/.*[^/]$' || true; } | while read -r file; do
        install -D -m 644 "$file" "$dist/licenses/${file#/ucrt64/share/licenses/}"
    done
    pacman -Q "$package"
done < dist/packages.txt > "$dist/licenses/PACKAGE_VERSIONS.txt"

packaging/fetch-dictionaries.sh "$dist/dictionaries"
for language in es ar; do
    cp "/ucrt64/share/qt6/translations/qtbase_$language.qm" "$dist/translations/"
done
