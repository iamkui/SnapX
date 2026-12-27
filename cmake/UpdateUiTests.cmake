# Focused offscreen checks also work with the production Qt kit, which omits QtTest.
if(SNAPX_BUILD_UPDATE_TESTS AND NOT SNAPX_BUILD_TESTS)
    add_executable(snow-shot-update-about-tests
        tests/about_page_tests.cpp
        include/snapx/presentation/mainwindow.h
        include/snapx/presentation/components/contentcardwidget.h
        include/snapx/presentation/components/maincontentheaderwidget.h
        include/snapx/presentation/components/sidebarwidget.h
        include/snapx/presentation/components/titlebarwidget.h
        src/presentation/mainwindow.cpp
        src/presentation/components/contentcardwidget.cpp
        src/presentation/components/maincontentheaderwidget.cpp
        src/presentation/components/sidebarwidget.cpp
        src/presentation/components/titlebarwidget.cpp
        src/presentation/services/screenshotclipboardservice.cpp
        src/platform/windows/windowchrome.cpp)
    target_link_libraries(snow-shot-update-about-tests PRIVATE snapx_settings snapx_image_codec)
    if(WIN32)
        target_link_libraries(snow-shot-update-about-tests PRIVATE PkgConfig::SNAPX_FFMPEG)
    endif()
    target_compile_definitions(snow-shot-update-about-tests PRIVATE
        SNAPX_TEST_VERSION="${SNAPX_VERSION}"
        SNAPX_TEST_WEBSITE_URL="${SNAPX_WEBSITE_URL}"
        SNAPX_TEST_PROJECT_URL="${SNAPX_PROJECT_URL}"
        SNAPX_TEST_QQ_GROUP_4_URL="${SNAPX_QQ_GROUP_4_URL}"
        SNAPX_TEST_TRANSLATIONS_DIR="${CMAKE_CURRENT_BINARY_DIR}")
    add_dependencies(snow-shot-update-about-tests snapx_release_translations)
    snapx_import_offscreen_platform(snow-shot-update-about-tests)
    add_test(NAME snow-shot-update-about-tests COMMAND snow-shot-update-about-tests)
    set_tests_properties(snow-shot-update-about-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "unit;windows" TIMEOUT 120)
    add_executable(snow-shot-update-settings-tests tests/settings_catalog_tests.cpp)
    target_link_libraries(snow-shot-update-settings-tests PRIVATE snapx_settings_search Qt6::Core)
    add_test(NAME snow-shot-update-settings-tests COMMAND snow-shot-update-settings-tests)
    set_tests_properties(snow-shot-update-settings-tests PROPERTIES LABELS "unit;windows" TIMEOUT 60)
endif()
