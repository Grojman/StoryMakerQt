#!/usr/bin/env bash
# Downloads the spelling and hyphenation dictionaries bundled with the packaged builds, plus
# their license files, into <destination>. Pinned to one commit so that a
# release can be reproduced; see THIRD_PARTY_NOTICES.md.
#
#   packaging/fetch-dictionaries.sh <destination>
set -euo pipefail

dest=${1:?usage: fetch-dictionaries.sh <destination>}
commit=79195b017e6d70151337856c59e7d13d311d6630
base=https://raw.githubusercontent.com/LibreOffice/dictionaries/$commit

files=(
    en/en_US.aff en/en_US.dic en/license.txt en/README_en_US.txt
    en/hyph_en_US.dic en/README_hyph_en_US.txt
    es/es_ES.aff es/es_ES.dic es/LICENSE.md es/GPLv3.txt es/README_hunspell_es.txt
    es/hyph_es.dic es/README_hyph_es.txt
    ar/ar.aff ar/ar.dic ar/COPYING.txt ar/AUTHORS.txt ar/README_ar.txt
)

for file in "${files[@]}"; do
    case $file in
        *.aff|*.dic) target=$dest/${file#*/} ;;
        *)           target=$dest/licenses/$file ;;
    esac
    mkdir -p "$(dirname "$target")"
    curl -fsSL --retry 3 -o "$target" "$base/$file"
done
