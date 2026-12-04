cmake_minimum_required(VERSION 3.16)

project(StoryMakerQt VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.9 REQUIRED COMPONENTS Widgets Svg) # Svg: needed for QIcon to load the .svg icons in assets/assets.qrc
find_package(QuaZip-Qt6 REQUIRED)

qt_standard_project_setup()

qt_add_executable(StoryMakerQt
    src/main.cpp
    src/MainWindow.cpp
    src/MainWindow.h

    src/pages/mainpage/MainPage.h
    src/pages/mainpage/MainPage.cpp

    src/pages/NavPages.h
    src/pages/NavPages.cpp

    src/pages/bookworkspace/BookWorkspace.h
    src/pages/bookworkspace/BookWorkspace.cpp
    src/pages/bookworkspace/TopNavBar.h
    src/pages/bookworkspace/TopNavBar.cpp
    src/pages/bookworkspace/RadialNavDialog.h
    src/pages/bookworkspace/RadialNavDialog.cpp
    src/pages/bookworkspace/SearchDialog.h
    src/pages/bookworkspace/SearchDialog.cpp

    src/pages/bookcontent/BookContentPage.h
    src/pages/bookcontent/BookContentPage.cpp
    src/pages/bookcontent/ReviewPanel.h
    src/pages/bookcontent/ReviewPanel.cpp
    src/pages/bookcontent/ReferencePanel.h
    src/pages/bookcontent/ReferencePanel.cpp

    src/pages/characters/CharactersPage.h
    src/pages/characters/CharactersPage.cpp

    src/pages/locations/LocationsPage.h
    src/pages/locations/LocationsPage.cpp

    src/pages/notes/NoteItem.h
    src/pages/notes/NoteItem.cpp
    src/pages/notes/ConnectionItem.h
    src/pages/notes/ConnectionItem.cpp
    src/pages/notes/NotesScene.h
    src/pages/notes/NotesScene.cpp
    src/pages/notes/NotesPage.h
    src/pages/notes/NotesPage.cpp

    src/pages/chronology/ChronologyPage.h
    src/pages/chronology/ChronologyPage.cpp
    src/pages/chronology/TimelineWidget.h
    src/pages/chronology/TimelineWidget.cpp
    src/pages/chronology/EventDialog.h
    src/pages/chronology/EventDialog.cpp

    src/pages/plots/PlotsPage.h
    src/pages/plots/PlotsPage.cpp

    src/pages/workbench/WorkbenchStorage.h
    src/pages/workbench/WorkbenchStorage.cpp
    src/pages/workbench/WorkbenchPage.h
    src/pages/workbench/WorkbenchPage.cpp

    src/pages/wordcounter/WordCountStats.h
    src/pages/wordcounter/WordCountStats.cpp
    src/pages/wordcounter/WordCountGraph.h
    src/pages/wordcounter/WordCountGraph.cpp
    src/pages/wordcounter/WordCountGoalDialog.h
    src/pages/wordcounter/WordCountGoalDialog.cpp
    src/pages/wordcounter/WordCounterPage.h
    src/pages/wordcounter/WordCounterPage.cpp

    src/pages/settings/SettingsSearchEntry.h
    src/pages/settings/ThemeEditorDialog.h
    src/pages/settings/ThemeEditorDialog.cpp
    src/pages/settings/AppearancePanel.h
    src/pages/settings/AppearancePanel.cpp
    src/pages/settings/FieldTemplateEditor.h
    src/pages/settings/FieldTemplateEditor.cpp
    src/pages/settings/BookInfoPanel.h
    src/pages/settings/BookInfoPanel.cpp
    src/pages/settings/SettingsPage.h
    src/pages/settings/SettingsPage.cpp

    src/pages/export/ExportPage.h
    src/pages/export/ExportPage.cpp
    src/pages/export/PdfExportPage.h
    src/pages/export/PdfExportPage.cpp
    src/pages/export/PdfPreviewDialog.h
    src/pages/export/PdfPreviewDialog.cpp
    src/pages/export/PreflightDialog.h
    src/pages/export/PreflightDialog.cpp

    src/widgets/RichTextShortcuts.h
    src/widgets/RichTextShortcuts.cpp
    src/widgets/ImagePickerDialog.h
    src/widgets/ImagePickerDialog.cpp
    src/widgets/AboutDialog.h
    src/widgets/AboutDialog.cpp
    src/widgets/EditorToolbar.h
    src/widgets/EditorToolbar.cpp
    src/widgets/FindReplaceBar.h
    src/widgets/FindReplaceBar.cpp

    src/models/GroupID.h

    src/models/BookElement.h
    src/models/BookElement.cpp
    src/models/BookItem.h
    src/models/BookItem.cpp
    src/models/Book.h
    src/models/Book.cpp
    src/models/CoverPage.h
    src/models/CoverPage.cpp
    src/models/TimeValue.h
    src/models/TimeValue.cpp
    src/models/DataEntry.h
    src/models/DataEntry.cpp
    src/models/WordCountTypes.h
    src/models/WordCountTypes.cpp
    src/models/TextStats.h
    src/models/TextStats.cpp

    src/models/items/Chapter.h
    src/models/items/Chapter.cpp
    src/models/items/Interstitial.h
    src/models/items/Interstitial.cpp
    src/models/items/Character.h
    src/models/items/Character.cpp
    src/models/items/Location.h
    src/models/items/Location.cpp
    src/models/items/Note.h
    src/models/items/Note.cpp
    src/models/items/ChronologyEvent.h
    src/models/items/ChronologyEvent.cpp
    src/models/items/Subplot.h
    src/models/items/Subplot.cpp
    src/models/items/FieldTemplate.h
    src/models/items/FieldTemplate.cpp
    src/models/items/WordCountGoal.h
    src/models/items/WordCountGoal.cpp
    src/models/items/WordCountSample.h
    src/models/items/WordCountSample.cpp

    src/services/apppaths/AppPaths.h
    src/services/apppaths/AppPaths.cpp

    src/services/docxexporter/DocxExporter.h
    src/services/docxexporter/DocxExporter.cpp

    src/services/manuscriptimport/ManuscriptImporter.h
    src/services/manuscriptimport/ManuscriptImporter.cpp

    src/services/spellchecker/SpellChecker.h
    src/services/spellchecker/SpellChecker.cpp

    src/services/fileservice/FileService.h
    src/services/fileservice/FileService.cpp

    src/services/bookfileservice/BookFileService.h
    src/services/bookfileservice/BookFileService.cpp

    src/services/booksession/BookSession.h
    src/services/booksession/BookSession.cpp

    src/services/legacyimport/LegacyProjectImporter.h
    src/services/legacyimport/LegacyProjectImporter.cpp
    src/models/BookFormatVersion.h
    src/services/bookformat/BookFormatMigrator.h
    src/services/bookformat/BookFormatMigrator.cpp
    src/services/bookformat/migrations/LegacyToJsonMigration.h
    src/services/bookformat/migrations/LegacyToJsonMigration.cpp
    src/widgets/BookFormatPrompts.h
    src/widgets/BookFormatPrompts.cpp

    src/services/logger/Logger.h
    src/services/logger/Logger.cpp

    src/services/filetracker/FileTracker.h
    src/services/filetracker/FileTracker.cpp

    src/services/languagemanager/LanguageManager.h
    src/services/languagemanager/LanguageManager.cpp

    src/services/appsettings/AppSettings.h
    src/services/appsettings/AppSettings.cpp

    src/services/booksettings/BookSettings.h
    src/services/booksettings/BookSettings.cpp

    src/services/epubexporter/EpubExporter.h
    src/services/epubexporter/EpubExporter.cpp

    src/services/pdfexporter/PdfExporter.h
    src/services/pdfexporter/PdfExporter.cpp
    src/services/pdfexporter/PdfLayout.h
    src/services/pdfexporter/PdfLayout.cpp
    src/services/pdfexporter/PdfPageBoxes.h
    src/services/pdfexporter/PdfPageBoxes.cpp
    src/services/pdfexporter/PdfCoverExporter.h
    src/services/pdfexporter/PdfCoverExporter.cpp
    src/services/pdfexporter/PrintPreflight.h
    src/services/pdfexporter/PrintPreflight.cpp

    src/services/hyphenator/Hyphenator.h
    src/services/hyphenator/Hyphenator.cpp

    src/services/thememanager/Theme.h
    src/services/thememanager/Theme.cpp
    src/services/thememanager/ThemeManager.h
    src/services/thememanager/ThemeManager.cpp

    assets/assets.qrc
)

target_link_libraries(StoryMakerQt PRIVATE Qt6::Widgets Qt6::Svg QuaZip::QuaZip)

# Spell checking: optional. Without Hunspell the app builds and runs the
# same, minus the spelling underlines (see SpellChecker).
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(HUNSPELL IMPORTED_TARGET hunspell)
endif()
if(HUNSPELL_FOUND)
    target_link_libraries(StoryMakerQt PRIVATE PkgConfig::HUNSPELL)
    target_compile_definitions(StoryMakerQt PRIVATE STORYMAKER_HAVE_HUNSPELL)
    message(STATUS "Spell checking: enabled (Hunspell ${HUNSPELL_VERSION})")
else()
    message(STATUS "Spell checking: disabled -- Hunspell development files not found "
                   "(e.g. the libhunspell-dev package). The app builds without it.")
endif()

target_compile_definitions(StoryMakerQt PRIVATE STORYMAKER_VERSION="${PROJECT_VERSION}")

set_target_properties(StoryMakerQt PROPERTIES
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON
)

# The icon Explorer and the taskbar show for the .exe itself. (The window
# icon on every platform comes from assets/icons/app-icon.svg, see main.cpp.)
if(WIN32)
    target_sources(StoryMakerQt PRIVATE packaging/windows/storymaker.rc)
endif()

# Translation catalogs: .ts files are the human-editable source (edit by
# hand or with the free Qt Linguist GUI), compiled to binary .qm and copied
# next to the executable as loose files -- not embedded as a Qt resource --
# so LanguageManager can discover new ones at runtime without a rebuild.
find_package(Qt6 QUIET COMPONENTS LinguistTools)

set(TS_FILES
    translations/storymaker_es.ts
    translations/storymaker_ar.ts
)

if(Qt6LinguistTools_FOUND)
    qt6_add_lupdate(StoryMakerQt TS_FILES ${TS_FILES})

    qt6_add_lrelease(StoryMakerQt
        TS_FILES ${TS_FILES}
        QM_FILES_OUTPUT_VARIABLE QM_FILES
    )

    # Its own always-run target rather than a POST_BUILD step on the
    # executable: POST_BUILD only fires when the executable is relinked, so
    # a change to nothing but a .ts file used to leave the old .qm in place.
    add_custom_target(storymaker_translations ALL
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:StoryMakerQt>/translations"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${QM_FILES} "$<TARGET_FILE_DIR:StoryMakerQt>/translations/"
        DEPENDS ${QM_FILES}
        VERBATIM
    )
    add_dependencies(storymaker_translations StoryMakerQt)
else()
    message(STATUS "Qt Linguist Tools (lupdate/lrelease) not found -- translation catalogs will not be built. "
                    "Install that component (e.g. the qt6-l10n-tools package, or the Qt SDK's Linguist component) "
                    "and reconfigure to build them.")
endif()

# Themes: loose JSON files (see ThemeManager), same reasoning as
# translations/ -- copied next to the executable, not embedded, so a theme
# can be added or edited without a rebuild.
add_custom_target(storymaker_themes ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:StoryMakerQt>/themes"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/themes"
            "$<TARGET_FILE_DIR:StoryMakerQt>/themes"
    VERBATIM
)
add_dependencies(storymaker_themes StoryMakerQt)

# --- Installation --------------------------------------------------------
#
#   cmake --install <build-dir> --prefix <prefix>
#
# Linux gets a standard prefix layout (bin/, share/storymaker/, a .desktop
# entry, the .bkf file type and icons); Windows and macOS keep themes and
# translations next to the executable / inside the bundle. AppPaths is the
# runtime half of this: it looks in exactly these places.
include(GNUInstallDirs)

install(TARGETS StoryMakerQt
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(APPLE)
    set(STORYMAKER_DATA_DESTINATION "StoryMakerQt.app/Contents/Resources")
elseif(UNIX)
    set(STORYMAKER_DATA_DESTINATION "${CMAKE_INSTALL_DATADIR}/storymaker")
else()
    set(STORYMAKER_DATA_DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()

install(DIRECTORY assets/themes/ DESTINATION "${STORYMAKER_DATA_DESTINATION}/themes")
if(Qt6LinguistTools_FOUND)
    install(FILES ${QM_FILES} DESTINATION "${STORYMAKER_DATA_DESTINATION}/translations")
endif()
install(FILES LICENSE THIRD_PARTY_NOTICES.md DESTINATION "${STORYMAKER_DATA_DESTINATION}")
install(DIRECTORY licenses/ DESTINATION "${STORYMAKER_DATA_DESTINATION}/licenses")
foreach(font Libre_Baskerville Sono)
    install(FILES assets/fonts/${font}/OFL.txt
        DESTINATION "${STORYMAKER_DATA_DESTINATION}/licenses" RENAME OFL-${font}.txt)
endforeach()

if(UNIX AND NOT APPLE)
    install(FILES packaging/linux/storymaker.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
    install(FILES packaging/linux/storymaker.xml DESTINATION "${CMAKE_INSTALL_DATADIR}/mime/packages")
    install(FILES assets/icons/app-icon.svg
        DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps" RENAME storymaker.svg)
    foreach(size 16 32 48 64 128 256 512)
        install(FILES packaging/linux/icons/storymaker-${size}.png
            DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps" RENAME storymaker.png)
    endforeach()
endif()

set(CPACK_PACKAGE_NAME "storymaker")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "A writing studio for novelists")
set(CPACK_PACKAGE_EXECUTABLES "StoryMakerQt;StoryMaker")
include(CPack)

# Automated tests -- built when Qt Test is available, skipped (with a note)
# when it is not. See tests/CMakeLists.txt.
option(STORYMAKER_BUILD_TESTS "Build the automated tests" ON)
if(STORYMAKER_BUILD_TESTS)
    find_package(Qt6 QUIET COMPONENTS Test)
    if(Qt6Test_FOUND)
        enable_testing()
        file(GLOB STORYMAKER_MODEL_SOURCES CONFIGURE_DEPENDS
            ${CMAKE_SOURCE_DIR}/src/models/*.cpp
            ${CMAKE_SOURCE_DIR}/src/models/items/*.cpp)
        set(STORYMAKER_TESTED_SOURCES
            ${STORYMAKER_MODEL_SOURCES}
            ${CMAKE_SOURCE_DIR}/src/pages/wordcounter/WordCountStats.cpp
            ${CMAKE_SOURCE_DIR}/src/services/apppaths/AppPaths.cpp
            ${CMAKE_SOURCE_DIR}/src/services/bookfileservice/BookFileService.cpp
            ${CMAKE_SOURCE_DIR}/src/services/bookformat/BookFormatMigrator.cpp
            ${CMAKE_SOURCE_DIR}/src/services/bookformat/migrations/LegacyToJsonMigration.cpp
            ${CMAKE_SOURCE_DIR}/src/services/booksession/BookSession.cpp
            ${CMAKE_SOURCE_DIR}/src/services/legacyimport/LegacyProjectImporter.cpp
            ${CMAKE_SOURCE_DIR}/src/pages/workbench/WorkbenchStorage.cpp
            ${CMAKE_SOURCE_DIR}/src/services/booksettings/BookSettings.cpp
            ${CMAKE_SOURCE_DIR}/src/services/docxexporter/DocxExporter.cpp
            ${CMAKE_SOURCE_DIR}/src/services/fileservice/FileService.cpp
            ${CMAKE_SOURCE_DIR}/src/services/hyphenator/Hyphenator.cpp
            ${CMAKE_SOURCE_DIR}/src/services/pdfexporter/PdfCoverExporter.cpp
            ${CMAKE_SOURCE_DIR}/src/services/pdfexporter/PdfExporter.cpp
            ${CMAKE_SOURCE_DIR}/src/services/pdfexporter/PdfLayout.cpp
            ${CMAKE_SOURCE_DIR}/src/services/pdfexporter/PdfPageBoxes.cpp
            ${CMAKE_SOURCE_DIR}/src/services/pdfexporter/PrintPreflight.cpp
            ${CMAKE_SOURCE_DIR}/src/services/logger/Logger.cpp
            ${CMAKE_SOURCE_DIR}/src/services/manuscriptimport/ManuscriptImporter.cpp
            ${CMAKE_SOURCE_DIR}/src/services/spellchecker/SpellChecker.h
            ${CMAKE_SOURCE_DIR}/src/services/spellchecker/SpellChecker.cpp
            ${CMAKE_SOURCE_DIR}/src/services/thememanager/Theme.cpp
            ${CMAKE_SOURCE_DIR}/src/widgets/EditorToolbar.h
            ${CMAKE_SOURCE_DIR}/src/widgets/EditorToolbar.cpp
            ${CMAKE_SOURCE_DIR}/src/widgets/FindReplaceBar.h
            ${CMAKE_SOURCE_DIR}/src/widgets/FindReplaceBar.cpp
            ${CMAKE_SOURCE_DIR}/src/widgets/RichTextShortcuts.cpp
            ${CMAKE_SOURCE_DIR}/src/services/booksession/BookSession.h
        )
        add_subdirectory(tests)
    else()
        message(STATUS "Qt Test not found -- automated tests will not be built.")
    endif()
endif()
