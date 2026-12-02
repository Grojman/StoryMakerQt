# Automated tests (Qt Test). Run with:  ctest --test-dir <build-dir> --output-on-failure
#
# The app is a single executable target, so rather than restructuring it into
# a library the tests compile the specific sources they exercise directly.

qt_add_executable(tst_storymaker
    tst_storymaker.cpp
    ${STORYMAKER_TESTED_SOURCES}
)

target_include_directories(tst_storymaker PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(tst_storymaker PRIVATE Qt6::Widgets Qt6::Test QuaZip::QuaZip)

if(HUNSPELL_FOUND)
    target_link_libraries(tst_storymaker PRIVATE PkgConfig::HUNSPELL)
    target_compile_definitions(tst_storymaker PRIVATE STORYMAKER_HAVE_HUNSPELL)
endif()

add_test(NAME tst_storymaker COMMAND tst_storymaker)
# Widgets are created but never shown -- no display needed (CI, SSH).
set_tests_properties(tst_storymaker PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
