<img src="packaging/linux/icons/storymaker-128.png" alt="" width="96">

# StoryMaker

A writing studio for novelists: manuscript, characters, locations, timeline, plots and notes in one
place. Free, offline, for Windows and Linux.

**[Download StoryMaker](https://grojman.github.io/StoryMakerQt/)** ·
[User guide](docs/USER_GUIDE.md) · [Architecture](docs/ARCHITECTURE.md)

![The chapter editor](site/img/editor-dark.png)

## Building

You need CMake 3.16+, a C++17 compiler, Qt 6.9+ (Widgets, Svg, Linguist tools, Test) and
[QuaZip](https://github.com/stachenov/quazip) for Qt 6. Hunspell is optional and enables spell
checking.

On a Debian/Ubuntu release that ships Qt 6.9 or later:

```
sudo apt install cmake g++ qt6-base-dev qt6-svg-dev qt6-tools-dev qt6-l10n-tools \
    libquazip1-qt6-dev libhunspell-dev pkg-config
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/StoryMakerQt
```

On Windows, use an [MSYS2](https://www.msys2.org) UCRT64 shell; the packages to install are listed in
[`build.yml`](.github/workflows/build.yml).

## Releasing

1. Change the version in `project(StoryMakerQt VERSION ...)` in `CMakeLists.txt`, commit and push.
2. Tag that commit with the same version and push the tag:
   `git tag v0.2.0 && git push origin v0.2.0`

GitHub Actions builds, tests and publishes the release. The website's download buttons always point
at the latest one. The website itself is `site/`, published whenever it changes on `main`.

## License

[GNU GPL v3](LICENSE). Third-party components are listed in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
