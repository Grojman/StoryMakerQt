# Third-party components

StoryMaker itself is licensed under the GNU GPL v3 (see `LICENSE`). It is
built with the software below. Each component remains under its
own license; this file must be distributed with any binary package of the app.
The same list is shown inside the app (click the app icon on the welcome page).

| Component | Used for | License |
|---|---|---|
| [Qt 6](https://www.qt.io) (Core, Gui, Widgets, Svg) | Application framework | GNU LGPL v3 |
| [QuaZip](https://github.com/stachenov/quazip) | Reading/writing `.bkf`, EPUB and DOCX archives | GNU LGPL v2.1 with static linking exception |
| [zlib](https://zlib.net) | Compression (via QuaZip) | zlib license |
| [Hunspell](https://hunspell.github.io) (optional) | Spell checking | GNU LGPL v2.1 / GPL v2 / MPL 1.1 tri-license |
| Libre Baskerville | Bundled typeface | SIL Open Font License 1.1 (`assets/fonts/Libre_Baskerville/OFL.txt`) |
| Sono | Bundled typeface | SIL Open Font License 1.1 (`assets/fonts/Sono/OFL.txt`) |

## What the LGPL components require of a binary distribution

- Ship this notice and the text of the LGPL alongside the app.
- Link Qt, QuaZip and Hunspell **dynamically** (the default build does), so a
  recipient can replace those libraries with their own builds.
- Make the source of those libraries available, or point to where the exact
  versions shipped can be obtained.

The LGPL texts are in `licenses/`. Where the libraries in the published
packages come from:

- **Linux (AppImage):** Qt from the official Qt binaries
  (source: <https://download.qt.io/archive/qt/>), QuaZip built from its tagged
  source, everything else from Ubuntu 22.04. The versions are in
  `.github/workflows/build.yml`.
- **Windows:** MSYS2 UCRT64 packages (source: <https://packages.msys2.org> and
  <https://repo.msys2.org/mingw/sources/>). The exact versions shipped are in
  `licenses/PACKAGE_VERSIONS.txt` inside the package, with each one's license.

## Spelling and hyphenation dictionaries

Not part of this repository, but added to the published packages by
`packaging/fetch-dictionaries.sh`, unmodified, from
[LibreOffice/dictionaries](https://github.com/LibreOffice/dictionaries). Their
full license texts are in `dictionaries/licenses/` inside each package.

| Dictionary | Source | License |
|---|---|---|
| English (`en_US`) | SCOWL | BSD-style / public domain mix, see `README_en_US.txt` |
| Spanish (`es_ES`) | RLA-ES | GNU GPL v3 / LGPL v3 / MPL 1.1 tri-license |
| Arabic (`ar`) | Ayaspell | GNU GPL / LGPL / MPL, see `COPYING.txt` |
| English hyphenation (`hyph_en_US`) | TeX hyphenation patterns (Liang) | BSD-style / TeX license, see `README_hyph_en_US.txt` |
| Spanish hyphenation (`hyph_es`) | Spanish TeX patterns (MIT), converted by RLA-ES | GNU GPL v3 / LGPL v3 / MPL 1.1 tri-license, see `README_hyph_es.txt` |

Any dictionary added to a package must be listed here.
