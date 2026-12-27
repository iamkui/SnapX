if(NOT APPLE AND NOT SNAPX_DISTRIBUTION_CHANNEL STREQUAL "store")
    # The GPL updater is a standalone Rust package inside the SnapX license boundary. The main
    # application links only the Qt process/protocol adapter below.
    set(_snow_shot_updater_manifest_dir
        "${CMAKE_CURRENT_SOURCE_DIR}/rust/updater")
    snow_add_rust_executable(snow-shot-updater-binary
        PACKAGE snow-shot-updater
        MANIFEST_DIR "${_snow_shot_updater_manifest_dir}"
        OUTPUT_NAME snapx-updater
        PRODUCTION_PROFILE release-size
        REPRODUCIBLE
        SIZE_OPTIMIZED
        ENVIRONMENT
            "SNAPX_UPDATE_KEYS_PATH=${CMAKE_CURRENT_SOURCE_DIR}/resources/update-trusted-keys.json"
            "SNAPX_VERSION=${SNAPX_VERSION}"
            "SNAPX_ICON_PATH=${CMAKE_CURRENT_SOURCE_DIR}/resources/app-icon.ico"
    )
    # Imported executable targets do not create build-system targets. Keep the
    # public snow-shot-updater target used by scripts and release automation as a
    # real proxy for the Cargo build while the imported target supplies its path.
    # Also materialize the traditional build-tree output when this target is built
    # directly, rather than only as a dependency of snapx.
    add_custom_target(snow-shot-updater
        COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:snapx>"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_FILE:snow-shot-updater-binary>"
            "$<TARGET_FILE_DIR:snapx>/$<TARGET_FILE_NAME:snow-shot-updater-binary>"
        DEPENDS snow-shot-updater-binary_build
        VERBATIM)

endif()

if(APPLE)
    include("${CMAKE_CURRENT_LIST_DIR}/Sparkle.cmake")
    set(_snow_update_source src/update/macosupdateservice.cpp)
else()
    set(_snow_update_source src/update/updateservice.cpp)
endif()

add_library(snapx_updates STATIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include/snapx/update/updateservice.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/snapx/update/startupupdate.h"
    ${_snow_update_source}
    src/update/startupupdate.cpp
    # This file is an extraction-only inventory for stable translated Rust error messages.
    src/update/updateerrors.cpp)
target_include_directories(snapx_updates PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(snapx_updates PUBLIC Qt6::Core)
target_link_libraries(snapx_updates PRIVATE snapx_distribution)
if(APPLE)
    target_sources(snapx_updates PRIVATE src/update/sparkleupdatedriver.mm)
    set_source_files_properties(src/update/sparkleupdatedriver.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(snapx_updates PRIVATE SnowSparkle "-framework Foundation")
    target_compile_definitions(snapx_updates PRIVATE SNAPX_VERSION="${SNAPX_VERSION}")
endif()
target_link_libraries(snapx_settings PUBLIC snapx_updates)

target_link_libraries(snapx PRIVATE snapx_updates)
if(APPLE)
    # An incremental build may still contain the helper copied by an older configuration.
    add_custom_command(TARGET snapx POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E rm -f "$<TARGET_FILE_DIR:snapx>/updater")
endif()
if(NOT APPLE AND NOT SNAPX_DISTRIBUTION_CHANNEL STREQUAL "store")
    add_dependencies(snapx snow-shot-updater)
    add_custom_command(TARGET snapx POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_FILE:snow-shot-updater-binary>"
            "$<TARGET_FILE_DIR:snapx>/$<TARGET_FILE_NAME:snow-shot-updater-binary>")

    install(PROGRAMS "$<TARGET_FILE:snow-shot-updater-binary>"
        DESTINATION bin COMPONENT SnowShot)
elseif(SNAPX_DISTRIBUTION_CHANNEL STREQUAL "store")
    # A reused build directory must not carry executable self-update code into MSIX.
    add_custom_command(TARGET snapx POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E rm -f
            "$<TARGET_FILE_DIR:snapx>/snow-shot-updater${CMAKE_EXECUTABLE_SUFFIX}"
            "$<TARGET_FILE_DIR:snapx>/snow-shot-mini-updater${CMAKE_EXECUTABLE_SUFFIX}")
endif()

option(SNAPX_BUILD_UPDATE_TESTS "Build focused update tests without unrelated test targets"
    ${SNAPX_BUILD_TESTS})
if(SNAPX_BUILD_UPDATE_TESTS)
    enable_testing()
    add_executable(snow-shot-update-probe-tests tests/update_probe_tests.cpp)
    target_link_libraries(snow-shot-update-probe-tests PRIVATE Qt6::Core)
    add_test(NAME snow-shot-update-probe-tests COMMAND snow-shot-update-probe-tests)
    set_tests_properties(snow-shot-update-probe-tests PROPERTIES LABELS "unit" TIMEOUT 10)
    if(APPLE)
        add_executable(snow-shot-sparkle-fixture MACOSX_BUNDLE tests/macos_sparkle_fixture.cpp)
        target_link_libraries(snow-shot-sparkle-fixture PRIVATE snapx_updates Qt6::Widgets)
        set_target_properties(snow-shot-sparkle-fixture PROPERTIES
            MACOSX_BUNDLE_GUI_IDENTIFIER "com.snowshot.tests.sparkle-fixture")
        add_custom_command(TARGET snow-shot-sparkle-fixture POST_BUILD
            COMMAND /usr/bin/ditto "${SNOW_SPARKLE_FRAMEWORK}"
                "$<TARGET_BUNDLE_DIR:snow-shot-sparkle-fixture>/Contents/Frameworks/Sparkle.framework")
        add_executable(snow-shot-update-adapter-tests tests/macos_update_tests.cpp)
        target_link_libraries(snow-shot-update-adapter-tests PRIVATE Qt6::Network)
    else()
        add_executable(snow-shot-macos-update-tests tests/macos_update_tests.cpp
            src/update/macosupdateservice.cpp include/snapx/update/updateservice.h)
        target_include_directories(snow-shot-macos-update-tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
        target_link_libraries(snow-shot-macos-update-tests PRIVATE Qt6::Core)
        add_test(NAME snow-shot-macos-update-tests COMMAND snow-shot-macos-update-tests)
        set_tests_properties(snow-shot-macos-update-tests PROPERTIES LABELS "unit" TIMEOUT 30)
        add_executable(snow-shot-update-adapter-tests tests/update_adapter_tests.cpp)
        add_executable(snow-shot-startup-update-tests tests/startup_update_tests.cpp
            src/app/singleinstancecoordinator.cpp
            include/snapx/app/singleinstancecoordinator.h)
        target_link_libraries(snow-shot-startup-update-tests PRIVATE
            snapx_updates Qt6::Core Qt6::Network)
        add_test(NAME snow-shot-startup-update-tests COMMAND snow-shot-startup-update-tests)
        set_tests_properties(snow-shot-startup-update-tests PROPERTIES LABELS "unit" TIMEOUT 30)
    endif()
    target_link_libraries(snow-shot-update-adapter-tests PRIVATE snapx_updates Qt6::Core)
    add_test(NAME snow-shot-update-adapter-tests COMMAND snow-shot-update-adapter-tests)
    # This process fixture launches a helper for each operation and policy case.
    # Leave headroom for debug process startup while each assertion keeps its own deadline.
    set_tests_properties(snow-shot-update-adapter-tests PROPERTIES LABELS "unit" TIMEOUT 60)
endif()
