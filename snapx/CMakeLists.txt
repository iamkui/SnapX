if(APPLE)
    set_source_files_properties(src/presentation/core/screenshotgeometry.cpp
        src/presentation/selector/screenshotselectorserviceclient.cpp
        src/presentation/recording/screenrecordingareawindow.cpp
        src/presentation/recording/recordingregioninputrouter.cpp
        src/presentation/globalcanvas/globalcanvasplatform.cpp
        tests/global_canvas_tests.cpp
        tests/pinned_window_stacking_tests.cpp
        tests/screen_recording_shortcut_tests.cpp PROPERTIES LANGUAGE OBJCXX)
endif()

cmake_minimum_required(VERSION 3.30)

project(snapx_app VERSION ${SNAPX_VERSION_NUMERIC} LANGUAGES CXX)

add_compile_definitions(SNAPX_CONFIGURED_STORE_BUILD=${_SNAPX_CONFIGURED_STORE_BUILD}
    "SNAPX_PRIVACY_POLICY_URL=\"${SNAPX_PRIVACY_POLICY_URL}\"")

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../cmake")
include(RustStaticLibrary)
include(SourceDependencies)
snow_configure_windows_architecture()
snow_detect_rust_target(SNAPX_RUST_TARGET)

if(WIN32)
    if(SNOW_WINDOWS_ARCHITECTURE STREQUAL "arm64")
        set(_snow_ocr_manifest_default
            "${CMAKE_CURRENT_SOURCE_DIR}/packaging/ocr-asset-manifest-arm64.json")
    else()
        set(_snow_ocr_manifest_default
            "${CMAKE_CURRENT_SOURCE_DIR}/packaging/ocr-asset-manifest.json")
    endif()
    set(SNAPX_OCR_ASSET_MANIFEST "${_snow_ocr_manifest_default}" CACHE FILEPATH
        "Verified OCR asset manifest for the selected Windows architecture.")
    set(_snow_ocr_artifacts_directory "${CMAKE_CURRENT_SOURCE_DIR}/../artifacts")
    if(SNOW_WINDOWS_ARCHITECTURE STREQUAL "arm64")
        string(APPEND _snow_ocr_artifacts_directory "/windows-arm64")
    endif()
    if(EXISTS "${SNAPX_OCR_ASSET_MANIFEST}")
        file(READ "${SNAPX_OCR_ASSET_MANIFEST}" _snow_ocr_manifest)
        string(JSON _snow_ocr_manifest_platform GET "${_snow_ocr_manifest}" runtime platform)
        if(NOT _snow_ocr_manifest_platform STREQUAL SNOW_WINDOWS_PLATFORM)
            message(FATAL_ERROR
                "OCR asset manifest platform ${_snow_ocr_manifest_platform} disagrees with ${SNOW_WINDOWS_PLATFORM}")
        endif()
    else()
        message(WARNING
            "Verified ${SNOW_WINDOWS_PLATFORM} OCR assets are not prepared. Build the release OCR runtime, "
            "generate its audited asset manifest, then configure SNAPX_OCR_ASSET_MANIFEST to stage managed OCR assets.")
    endif()
endif()

set(CMAKE_AUTOUIC OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME SnowShot)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_OBJCXX_STANDARD 20)
set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
set(CMAKE_OBJCXX_EXTENSIONS OFF)

if(WIN32)
    add_compile_definitions(NOMINMAX)
endif()

if(APPLE)
    set(SNOW_SELECTED_FILES_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/macos/selectedfiles.mm)
    set(SNOW_SELECTED_FILES_LIBRARIES "-framework AppKit" "-framework ApplicationServices")
else()
    set(SNOW_SELECTED_FILES_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/windows/selectedfiles.cpp)
endif()

set(SNOW_PINNED_PLATFORM_SOURCES)
if(NOT APPLE)
    list(APPEND SNOW_PINNED_PLATFORM_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/pinned/pinnedwindowplatform.cpp)
endif()
if(WIN32)
    list(APPEND SNOW_PINNED_PLATFORM_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/windows/pinnedwindowevents.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/windows/pinnedwindownative.cpp)
endif()

set(SNOW_PINNED_STACKING_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/pinned/pinnedwindowstackingcoordinator.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/pinned/pinnedwindowstackingplatform.cpp)
if(APPLE)
    list(APPEND SNOW_PINNED_STACKING_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/macos/pinnedwindowstackingplatform.mm)
endif()

option(SNAPX_ENABLE_STRICT_COMPILE "Enable strict compiler warnings and treat warnings as errors." ON)
option(SNAPX_BUILD_TESTS "Build SnapX test executables." OFF)
option(SNAPX_BUILD_RUNTIME_TESTS
    "Build focused OCR and crash diagnostics tests without unrelated test targets." OFF)
option(SNAPX_BUILD_IMAGE_CODEC_SMOKE_TEST
    "Build the SnapX image-codec smoke test without the full QtTest suite." OFF)
option(SNAPX_BUILD_BENCHMARKS "Build opt-in native SnapX benchmarks." OFF)
option(SNAPX_ENABLE_MCP "Build and package the local SnapX MCP bridge." ON)
option(SNAPX_SCROLLING_PERF_DETAIL "Compile detailed scrolling C++ and Rust timings." OFF)
option(SNAPX_RELEASE_STATIC "Prefer static SnapX release linkage." OFF)
option(SNAPX_QT_STATIC "Link SnapX against a static Qt build." OFF)
set(SNAPX_WEBSITE_URL "https://snowshot.top" CACHE STRING "Public SnapX website URL.")
set(SNAPX_PROJECT_URL "https://github.com/iamkui/SnapX" CACHE STRING
    "Public SnapX source repository URL.")
set(SNAPX_QQ_GROUP_4_URL "https://qm.qq.com/q/GfZvSHi6E" CACHE STRING
    "QQ group 4 join URL.")
unset(SNAPX_CAMERA_SHUTTER_AUDIO_SOURCE CACHE)
set(
    SNAPX_CAMERA_SHUTTER_AUDIO_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/audios/camera_shutter.mp3"
)
option(
    SNAPX_ENABLE_AGGRESSIVE_RELEASE_OPTIMIZATION
    "Enable aggressive compiler and linker optimizations for Release."
    ON
)

include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/ProjectWarnings.cmake")
if(SNAPX_ENABLE_STRICT_COMPILE)
    snow_enable_strict_warnings()
endif()
snow_enable_clang_tidy()

if(WIN32 AND (SNAPX_BUILD_TESTS OR SNAPX_DISTRIBUTION_CHANNEL STREQUAL "store"))
    add_subdirectory(src/platform/windows/explorercommand)
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/Qt.cmake")
snow_find_qt(COMPONENTS Widgets LinguistTools Svg Network)

add_library(snapx_distribution STATIC
    include/snapx/app/distribution.h
    src/app/distribution.cpp)
target_include_directories(snapx_distribution PUBLIC include)
target_link_libraries(snapx_distribution PUBLIC Qt6::Core)
# Every SnapX target follows the same channel policy. Keep native SDK headers out of
# the shared policy header so their macros cannot change unrelated callers' C++ tokens.
link_libraries(snapx_distribution)

add_library(snapx_store_lifecycle STATIC
    include/snapx/app/storeupdatelifecycle.h
    src/app/storeupdatelifecycle.cpp)
target_include_directories(snapx_store_lifecycle PUBLIC include)
target_link_libraries(snapx_store_lifecycle PUBLIC Qt6::Core)
if(SNAPX_BUILD_TESTS)
    add_executable(snow-shot-store-distribution-tests tests/store_distribution_tests.cpp)
    target_link_libraries(snow-shot-store-distribution-tests PRIVATE snapx_store_lifecycle)
    add_test(NAME snow-shot-store-distribution-tests COMMAND snow-shot-store-distribution-tests)
    set_tests_properties(snow-shot-store-distribution-tests PROPERTIES LABELS "unit" TIMEOUT 30)
    add_executable(snow-shot-recording-recovery-tests tests/recording_recovery_tests.cpp)
    target_link_libraries(snow-shot-recording-recovery-tests PRIVATE Qt6::Core)
    add_test(NAME snow-shot-recording-recovery-tests COMMAND snow-shot-recording-recovery-tests)
    set_tests_properties(snow-shot-recording-recovery-tests PROPERTIES LABELS "unit" TIMEOUT 15)
endif()

add_library(snapx_canvas_status_readout STATIC
    include/snapx/presentation/canvasstatusreadout.h
    src/presentation/components/canvasstatusreadout.cpp)
target_include_directories(snapx_canvas_status_readout PUBLIC include)
target_link_libraries(snapx_canvas_status_readout PUBLIC Qt6::Widgets)

add_library(snapx_recording_effects_source STATIC
    src/presentation/recording/recordingeffectssource.cpp
    src/presentation/recording/recordingeffectssource.h)
target_link_libraries(snapx_recording_effects_source PUBLIC Qt6::Gui snow_recording_effects_c)
if(APPLE)
    add_library(snapx_macos_clipboard STATIC src/platform/macos/imageclipboard.mm)
    target_link_libraries(snapx_macos_clipboard PUBLIC Qt6::Gui
        PRIVATE "-framework AppKit" "-framework CoreGraphics" "-framework ImageIO")
    add_library(snapx_macos_cursor STATIC
        src/platform/macos/windowcursorcoordinator.cpp
        src/platform/macos/windowcursorcoordinator.mm)
    target_link_libraries(snapx_macos_cursor PUBLIC Qt6::Widgets PRIVATE "-framework AppKit")

    # Window adapters own their shared cursor dependency. Link this target instead
    # of compiling adapter sources in each executable.
    add_library(snapx_macos_window_platform STATIC
        src/platform/macos/screenshotnative.mm
        src/platform/macos/pinnedwindowplatform.mm
        src/presentation/pinned/pinnedwindowplatform.cpp)
    target_include_directories(snapx_macos_window_platform PRIVATE include)
    target_link_libraries(snapx_macos_window_platform PUBLIC Qt6::Widgets
        PRIVATE Qt6::GuiPrivate adqt::native_window snapx_macos_cursor "-framework AppKit" "-framework ApplicationServices"
        "-framework QuartzCore" "-framework IOSurface")
endif()


function(snapx_link_macos_window_platform target)
    if(APPLE)
        target_link_libraries(${target} PRIVATE snapx_macos_window_platform)
    endif()
endfunction()
include(TestCliGuard)
include(QtOffscreenTest)

set(_snow_shot_static_qt_plugins
    # The full-color application icon embeds SVG images. QtSvg renders the
    # outer document, but QImageReader needs this plugin for those images.
    Qt6::QSvgPlugin
    # The --update-probe startup path switches QT_QPA_PLATFORM to "offscreen"
    # before constructing QApplication. Static Qt registers platform plugins
    # at link time, so the release binary must import it here or the packaged
    # startup probe blocks forever on the missing-plugin dialog.
    Qt6::QOffscreenIntegrationPlugin
)
if(WIN32)
    list(APPEND _snow_shot_static_qt_plugins
        Qt6::QWindowsIntegrationPlugin
        Qt6::QSchannelBackendPlugin)
elseif(APPLE)
    list(APPEND _snow_shot_static_qt_plugins
        Qt6::QCocoaIntegrationPlugin
        Qt6::QMacStylePlugin
        Qt6::QSecureTransportBackendPlugin)
endif()

if(SNAPX_QT_STATIC)
    if(NOT QT_FEATURE_static)
        message(FATAL_ERROR
            "SNAPX_QT_STATIC requires a static Qt ${SNOW_QT_VERSION} kit. "
            "Set SNOW_QT_STATIC_DIR or Qt6_DIR to its lib/cmake/Qt6 directory.")
    endif()
    foreach(_snow_shot_static_qt_plugin IN LISTS _snow_shot_static_qt_plugins)
        if(NOT TARGET ${_snow_shot_static_qt_plugin})
            message(FATAL_ERROR
                "The static Qt kit does not provide ${_snow_shot_static_qt_plugin}.")
        endif()
    endforeach()
    unset(_snow_shot_static_qt_plugin)

    if(SNAPX_RELEASE_STATIC)
        get_target_property(_snow_shot_qt_core_private_features
            Qt6::Core QT_ENABLED_PRIVATE_FEATURES)
        get_target_property(_snow_shot_qt_gui_private_features
            Qt6::Gui QT_ENABLED_PRIVATE_FEATURES)
        if(NOT "system_zlib" IN_LIST _snow_shot_qt_core_private_features OR
           NOT "system_png" IN_LIST _snow_shot_qt_gui_private_features)
            message(FATAL_ERROR
                "The production static build requires Qt to use the same system "
                "zlib and libpng packages as Snow Image. Rebuild Qt with "
                "the platform build-static-qt script; bundled Qt codecs cannot be linked "
                "safely into the unified executable.")
        endif()
        unset(_snow_shot_qt_core_private_features)
        unset(_snow_shot_qt_gui_private_features)
    endif()
endif()

if(NOT DEFINED SNAPX_API_BASE_URL OR SNAPX_API_BASE_URL STREQUAL "")
    if(CMAKE_CONFIGURATION_TYPES)
        set(SNAPX_API_BASE_URL "https://snowshot.top" CACHE STRING
            "SnapX API base URL." FORCE)
    elseif(CMAKE_BUILD_TYPE STREQUAL "Debug")
        set(SNAPX_API_BASE_URL "https://test.snowshot.top" CACHE STRING
            "SnapX API base URL." FORCE)
    else()
        set(SNAPX_API_BASE_URL "https://snowshot.top" CACHE STRING
            "SnapX API base URL." FORCE)
    endif()
endif()
snow_find_qt_private(Gui)
set(SNAPX_DRAW_ENGINE_QT_DIR
    "${SNOW_DRAW_ENGINE_SOURCE_DIR}"
    CACHE PATH
    "Path to the snow_draw_engine_qt project."
)
set(SNAPX_CAPTURE_CRATES_DIR
    "${SNOW_CAPTURE_CRATES_DIR}"
    CACHE PATH
    "Path to the snow-crates workspace."
)

set(SNOW_DRAW_ENGINE_QT_BUILD_DEMO OFF CACHE BOOL "Build Snow Draw Engine Qt demo." FORCE)
if(NOT SNAPX_BUILD_TESTS)
    # Keep the production configuration free of test targets from the nested
    # draw engine project, including values left in an existing build cache.
    set(
        SNOW_DRAW_ENGINE_QT_BUILD_TESTS
        OFF
        CACHE BOOL
        "Build Snow Draw Engine Qt test executables."
        FORCE
    )
    set(
        SNOW_DRAW_ENGINE_QT_BUILD_BENCHMARKS
        OFF
        CACHE BOOL
        "Build opt-in Snow Draw Engine Qt benchmarks."
        FORCE
    )
endif()
if(NOT TARGET snow_draw_engine_qt_canvas)
    add_subdirectory("${SNAPX_DRAW_ENGINE_QT_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/draw_engine_qt")
endif()

if(WIN32)
    snow_resolve_rust_libclang_directory(_snow_shot_libclang_dir)
    set(SNAPX_LIBCLANG_DIR
        "${_snow_shot_libclang_dir}"
        CACHE PATH
        "Directory containing host-compatible libclang.dll for ffmpeg-sys bindgen."
        FORCE
    )
endif()

if(NOT TARGET snow_capture_c)
    set(_snow_scrolling_perf_features)
    if(SNAPX_SCROLLING_PERF_DETAIL)
        list(APPEND _snow_scrolling_perf_features stitch-images-c/perf-instrumentation)
    endif()
    snow_add_rust_static_libraries(snapx_rust_ffi
        MANIFEST_DIR "${SNAPX_CAPTURE_CRATES_DIR}"
        NO_DEFAULT_FEATURES
        FEATURES ${_snow_scrolling_perf_features}
        TARGETS
            snow_capture_c
            snow_ui_selector_c
            snow_stitch_images_c
        PACKAGES
            snow-capture-c
            snow-ui-selector-c
            snow-stitch-images-c
        OUTPUT_NAMES
            snow_capture_c
            snow_ui_selector_c
            snow_stitch_images_c
        STRIP_MSVC_DIRECTIVES
    )
endif()

# Selector framework requirements travel with the Rust static library on both Apple targets.
if(APPLE)
    target_link_libraries(snow_ui_selector_c INTERFACE
        "-framework ApplicationServices" "-framework CoreFoundation" "-framework CoreGraphics")
endif()

if(NOT TARGET snow_recording_c)
    snow_add_rust_static_library(snow_recording_c PACKAGE snow-recording-c
        MANIFEST_DIR "${SNAPX_CAPTURE_CRATES_DIR}" OUTPUT_NAME snow_recording_c
        NO_DEFAULT_FEATURES)
endif()

if(NOT TARGET snow_visual_region_detector_c)
    snow_add_rust_static_library(snow_visual_region_detector_c PACKAGE snow-visual-region-detector-c MANIFEST_DIR "${SNAPX_CAPTURE_CRATES_DIR}" OUTPUT_NAME snow_visual_region_detector_c)
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/SelectedText.cmake")

add_library(snapx_crosshair_cursor STATIC
    src/presentation/core/crosshaircursor.cpp
    include/snapx/presentation/crosshaircursor.h)
target_include_directories(snapx_crosshair_cursor PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(snapx_crosshair_cursor PUBLIC Qt6::Widgets
    PRIVATE snow_draw_engine_qt_canvas)
if(WIN32)
    target_include_directories(snapx_crosshair_cursor PRIVATE
        "${SNAPX_CAPTURE_CRATES_DIR}/crates/capture-c/include")
    target_link_libraries(snapx_crosshair_cursor PRIVATE snow_capture_c user32 gdi32)
endif()

# OpenCV's contrib wechat_qrcode module backs in-process QR recognition and
# objdetect's cv::barcode detector covers EAN/UPC 1-D symbologies; text
# recognition lives in the standalone OCR process. Pin the config package to
# the manifest-installed copy: the Rust OpenCV crates export a user-level
# OpenCV_DIR that would otherwise shadow it.
set(OpenCV_DIR "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/opencv4" CACHE PATH
    "OpenCV package configuration directory" FORCE)
find_package(OpenCV CONFIG REQUIRED)
include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/FetchQrModels.cmake")
snapx_fetch_qr_models(SNAPX_QR_MODELS_DIR)
find_package(minizip-ng CONFIG REQUIRED)
include(Diagnostics)
include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/OcrToolchain.cmake")
set(SNAPX_OCR_PROCESS_FEATURES)
set(SNAPX_OCR_PROCESS_ENVIRONMENT)
if(WIN32 OR (APPLE AND CMAKE_OSX_ARCHITECTURES STREQUAL "arm64"))
    list(APPEND SNAPX_OCR_PROCESS_FEATURES gpu)
endif()

if(WIN32 OR APPLE)
    list(APPEND SNAPX_OCR_PROCESS_ENVIRONMENT
        "CARGO_PROFILE_RELEASE_DEBUG=2" "CARGO_PROFILE_RELEASE_FAST_DEBUG=2")
endif()
if(APPLE)
    list(APPEND SNAPX_OCR_PROCESS_ENVIRONMENT
        "CARGO_PROFILE_RELEASE_SPLIT_DEBUGINFO=packed"
        "CARGO_PROFILE_RELEASE_FAST_SPLIT_DEBUGINFO=packed")
endif()
snow_add_rust_executable(snow_ocr_process
    PACKAGE snow-ocr-process
    MANIFEST_DIR "${SNAPX_CAPTURE_CRATES_DIR}"
    OUTPUT_NAME snow-ocr-process
    PERFORMANCE_PROFILE
    REPRODUCIBLE
    TOOLCHAIN "${SNAPX_OCR_TOOLCHAIN}"
    FEATURES ${SNAPX_OCR_PROCESS_FEATURES}
    ENVIRONMENT ${SNAPX_OCR_PROCESS_ENVIRONMENT}
)

# The MCP bridge is deliberately a small standalone process.  It only speaks
# MCP over stdio and connects to an already running SnapX instance through
# the per-user local endpoint published by the application.
if(SNAPX_ENABLE_MCP)
    set(_snow_shot_mcp_features)
    if(SNAPX_DISTRIBUTION_CHANNEL STREQUAL "store")
        list(APPEND _snow_shot_mcp_features store)
    endif()
    snow_add_rust_executable(snapx_mcp
        PACKAGE snow-shot-mcp
        MANIFEST_DIR "${CMAKE_CURRENT_SOURCE_DIR}/rust/mcp"
        OUTPUT_NAME snapx-mcp
        PRODUCTION_PROFILE release-size
        REPRODUCIBLE
        SIZE_OPTIMIZED
        FEATURES ${_snow_shot_mcp_features}
    )
endif()

if(WIN32 OR APPLE)
    add_dependencies(snow_ocr_process_build snow_ocr_diagnostics_bridge)
endif()

set(SNAPX_SNOW_IMAGE_DIR
    "${SNOW_IMAGE_SOURCE_DIR}"
    CACHE PATH
    "Path to the snow_image project used by SnapX."
)
if(NOT TARGET snow_image::snow_image)
    set(SNOW_IMAGE_BUILD_TESTS OFF CACHE BOOL "Build snow_image tests." FORCE)
    set(SNOW_IMAGE_BUILD_SHARED OFF CACHE BOOL "Build the shared snow_image library." FORCE)
    set(SNOW_IMAGE_BUILD_STATIC ON CACHE BOOL "Build the static snow_image library." FORCE)
    set(SNOW_IMAGE_CODEC_PNG ON CACHE BOOL "Enable the libpng codec." FORCE)
    set(SNOW_IMAGE_CODEC_JPEG ON CACHE BOOL "Enable the libjpeg-turbo codec." FORCE)
    set(SNOW_IMAGE_CODEC_GIF ON CACHE BOOL "Enable the giflib codec." FORCE)
    set(SNOW_IMAGE_CODEC_HEIF ON CACHE BOOL "Enable HEIF and AVIF codecs." FORCE)
    set(SNOW_IMAGE_CODEC_JXL ON CACHE BOOL "Enable JPEG XL codecs." FORCE)
    set(SNOW_IMAGE_CODEC_WEBP ON CACHE BOOL "Enable WebP codecs." FORCE)
    set(SNOW_IMAGE_CODEC_TIFF ON CACHE BOOL "Enable TIFF codecs." FORCE)
    add_subdirectory("${SNAPX_SNOW_IMAGE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/image")
endif()
if(NOT TARGET snow_image::snow_image_static)
    message(FATAL_ERROR
        "SnapX requires the snow_image static target for its isolated image codec backend.")
endif()
if(TARGET snow_image_static)
    set_property(TARGET snow_image_static PROPERTY POSITION_INDEPENDENT_CODE ON)
endif()

set(SNAPX_IMAGE_CODEC_BACKEND_SOURCES
    src/image/imagecodecbridge.h
    src/image/imagecodecbackend.cpp
    src/image/imageanimationbackend.cpp
)
if(SNAPX_RELEASE_STATIC AND SNAPX_QT_STATIC)
    set(SNAPX_IMAGE_CODEC_BACKEND_STATIC ON CACHE INTERNAL
        "Link the SnapX image codec backend statically." FORCE)
    set(_SNAPX_IMAGE_CODEC_BACKEND_TYPE STATIC)
else()
    set(SNAPX_IMAGE_CODEC_BACKEND_STATIC OFF CACHE INTERNAL
        "Link the SnapX image codec backend statically." FORCE)
    set(_SNAPX_IMAGE_CODEC_BACKEND_TYPE SHARED)
endif()
add_library(snapx_image_codec_backend ${_SNAPX_IMAGE_CODEC_BACKEND_TYPE}
    ${SNAPX_IMAGE_CODEC_BACKEND_SOURCES}
)
unset(_SNAPX_IMAGE_CODEC_BACKEND_TYPE)
target_include_directories(snapx_image_codec_backend PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src/image"
)
target_link_libraries(snapx_image_codec_backend PRIVATE
    $<BUILD_INTERFACE:snow_pixel_buffer>
    snow_image::snow_image_static
)
if(NOT SNAPX_IMAGE_CODEC_BACKEND_STATIC)
    # This backend is a DLL in the Debug/performance workspace builds and
    # cannot borrow codec symbols from the Qt executable. Keep its suppressed
    # static-library dependencies local to the DLL.
    if(NOT SNOW_IMAGE_LINK_PNG_DEPENDENCIES)
        find_package(PNG REQUIRED)
        target_link_libraries(snapx_image_codec_backend PRIVATE PNG::PNG)
    endif()
    # Snow Image selects its JPEG headers and library together, including Qt's
    # bundled libjpeg when requested. Its static target propagates those link
    # dependencies; adding vcpkg libjpeg here would override the matching ABI.
endif()
if(SNAPX_IMAGE_CODEC_BACKEND_STATIC)
    target_compile_definitions(snapx_image_codec_backend PUBLIC
        SNAPX_IMAGE_CODEC_BACKEND_STATIC=1
    )
else()
    target_compile_definitions(snapx_image_codec_backend PRIVATE
        SNAPX_IMAGE_CODEC_BACKEND_BUILD=1
    )
endif()
target_compile_features(snapx_image_codec_backend PUBLIC cxx_std_20)
set_target_properties(snapx_image_codec_backend PROPERTIES
    AUTOMOC OFF
    AUTORCC OFF
    AUTOUIC OFF
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN YES
    OUTPUT_NAME snapx_image_codec_backend
)

set(SNAPX_IMAGE_CODEC_SOURCES
    src/image/imageqtcodec.h
    src/image/imageqtcodec.cpp
    src/image/imageanimationqt.cpp
    src/image/imageqtsrgbrowreader.h
    src/image/screenshotimageencoding.cpp
)
add_library(snapx_image_codec STATIC ${SNAPX_IMAGE_CODEC_SOURCES})
snow_enable_unity_build(snapx_image_codec)
target_include_directories(snapx_image_codec PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/image"
    "${SNAPX_SNOW_IMAGE_DIR}/include"
)
target_link_libraries(snapx_image_codec PUBLIC
    snapx_image_codec_backend
    snow_canvas_image
    Qt6::Core
    Qt6::Gui
)
target_compile_features(snapx_image_codec PUBLIC cxx_std_20)
add_library(snapx_animation_playback STATIC
    include/snapx/presentation/screenshotanimationplayback.h
    src/presentation/services/screenshotanimationplayback.cpp
    src/presentation/services/screenshotpresentationframescheduler.cpp)
target_include_directories(snapx_animation_playback PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(snapx_animation_playback PUBLIC
    Qt6::Widgets snapx_image_codec snow_canvas_image)
target_compile_features(snapx_animation_playback PUBLIC cxx_std_20)
if(APPLE)
    target_link_libraries(snapx_macos_clipboard PRIVATE snapx_image_codec)
endif()

if(WIN32 AND NOT SNAPX_IMAGE_CODEC_BACKEND_STATIC)
    set(_SNAPX_IMAGE_RUNTIME_STAGING_SCRIPT
        "${CMAKE_CURRENT_SOURCE_DIR}/../cmake/StageRuntimeDependencies.cmake"
    )
    if(DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
        set(_SNAPX_IMAGE_RUNTIME_SEARCH_DIRECTORY
            "$<IF:$<CONFIG:Debug>,${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/debug/bin,${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/bin>"
        )
    else()
        set(_SNAPX_IMAGE_RUNTIME_SEARCH_DIRECTORY
            "$<TARGET_FILE_DIR:snapx_image_codec_backend>"
        )
    endif()

    function(_snow_shot_stage_image_runtime target)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND "${CMAKE_COMMAND}"
                "-DSNOW_RUNTIME_ROOT_LIBRARY=$<TARGET_FILE:snapx_image_codec_backend>"
                "-DSNOW_RUNTIME_DESTINATION=$<TARGET_FILE_DIR:${target}>"
                "-DSNOW_RUNTIME_SEARCH_DIRECTORY=${_SNAPX_IMAGE_RUNTIME_SEARCH_DIRECTORY}"
                -P "${_SNAPX_IMAGE_RUNTIME_STAGING_SCRIPT}"
            COMMENT "Staging Snow Image runtime dependencies for ${target}"
            VERBATIM
        )
    endfunction()

    function(_snow_shot_target_uses_image_codec target output visited_targets)
        if("${target}" IN_LIST visited_targets)
            set(${output} FALSE PARENT_SCOPE)
            return()
        endif()
        list(APPEND visited_targets "${target}")

        get_target_property(_snow_shot_link_libraries "${target}" LINK_LIBRARIES)
        if(NOT _snow_shot_link_libraries)
            set(${output} FALSE PARENT_SCOPE)
            return()
        endif()

        foreach(_snow_shot_link_library IN LISTS _snow_shot_link_libraries)
            if(_snow_shot_link_library MATCHES "snapx_image_codec")
                set(${output} TRUE PARENT_SCOPE)
                return()
            endif()
            if(TARGET "${_snow_shot_link_library}")
                get_target_property(_snow_shot_link_target_imported
                    "${_snow_shot_link_library}" IMPORTED)
                if(NOT _snow_shot_link_target_imported)
                    _snow_shot_target_uses_image_codec(
                        "${_snow_shot_link_library}"
                        _snow_shot_transitively_uses_image_codec
                        "${visited_targets}"
                    )
                    if(_snow_shot_transitively_uses_image_codec)
                        set(${output} TRUE PARENT_SCOPE)
                        return()
                    endif()
                endif()
            endif()
        endforeach()

        set(${output} FALSE PARENT_SCOPE)
    endfunction()
endif()

set(
    SNAPX_ADQT_DIR
    "${SNOW_ANT_DESIGN_SOURCE_DIR}"
    CACHE PATH
    "Path to the ant_design_qt source tree for standalone builds."
)

if(NOT EXISTS "${SNAPX_ADQT_DIR}/packages/ant_design_qt")
    message(
        FATAL_ERROR
        "Unable to locate ant_design_qt. Set SNAPX_ADQT_DIR to an external source tree for a standalone build."
    )
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)

# Recording input validation and both MCP catalogs share one reviewed contract.
# Check at configure time as well as in tests, including builds with MCP disabled.
set(_snow_mcp_contract_generator
    "${CMAKE_CURRENT_SOURCE_DIR}/scripts/generate_mcp_capabilities.py")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${_snow_mcp_contract_generator}"
    "${CMAKE_CURRENT_SOURCE_DIR}/mcp-capabilities.source.json"
    "${CMAKE_CURRENT_SOURCE_DIR}/mcp-capabilities.json"
    "${CMAKE_CURRENT_SOURCE_DIR}/mcp-capabilities-mini.json"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/snapx/app/mcp/recordingoptioncontracts.h")
execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${_snow_mcp_contract_generator}" --check
    COMMAND_ERROR_IS_FATAL ANY)
add_custom_target(snapx_check_mcp_capabilities
    COMMAND "${Python3_EXECUTABLE}" "${_snow_mcp_contract_generator}" --check
    VERBATIM)

set(SNAPX_ICON_MANIFEST
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons.manifest.json"
)
set(SNAPX_ICON_MANIFEST_BUILDER
    "${CMAKE_CURRENT_SOURCE_DIR}/tools/build_icon_manifest.py"
)
set(SNAPX_ICON_PACK_GENERATOR
    "${SNAPX_ADQT_DIR}/tools/generate_icon_pack.py"
)
set(SNAPX_ICON_HEADER
    "${CMAKE_CURRENT_SOURCE_DIR}/include/snapx/presentation/components/icons/icons.h"
)
set(SNAPX_ICON_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/components/icons/icons.cpp"
)
file(GLOB SNAPX_ICON_ASSETS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/components/icons/resources/*.svg"
)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${SNAPX_ICON_MANIFEST}"
    "${SNAPX_ICON_MANIFEST_BUILDER}"
    "${SNAPX_ICON_PACK_GENERATOR}"
    ${SNAPX_ICON_ASSETS}
)

execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${SNAPX_ICON_MANIFEST_BUILDER}" --check
    RESULT_VARIABLE _snow_shot_icon_manifest_is_stale
    OUTPUT_QUIET
    ERROR_QUIET
)
if(_snow_shot_icon_manifest_is_stale)
    execute_process(
        COMMAND "${Python3_EXECUTABLE}" "${SNAPX_ICON_MANIFEST_BUILDER}"
        COMMAND_ERROR_IS_FATAL ANY
    )
endif()

execute_process(
    COMMAND
        "${Python3_EXECUTABLE}" "${SNAPX_ICON_PACK_GENERATOR}"
        "${SNAPX_ICON_MANIFEST}"
        --header "${SNAPX_ICON_HEADER}"
        --source "${SNAPX_ICON_SOURCE}"
        --check
    RESULT_VARIABLE _snow_shot_icon_pack_is_stale
    OUTPUT_QUIET
    ERROR_QUIET
)
if(_snow_shot_icon_pack_is_stale)
    execute_process(
        COMMAND
            "${Python3_EXECUTABLE}" "${SNAPX_ICON_PACK_GENERATOR}"
            "${SNAPX_ICON_MANIFEST}"
            --header "${SNAPX_ICON_HEADER}"
            --source "${SNAPX_ICON_SOURCE}"
        COMMAND_ERROR_IS_FATAL ANY
    )
endif()

set(ADQT_ICON_CORE_DIR "${SNAPX_ADQT_DIR}/packages/adqt_icon_core")
set(ANT_DESIGN_ICONS_QT_DIR "${SNAPX_ADQT_DIR}/packages/ant_design_icons_qt")
set(ANT_DESIGN_QT_DIR "${SNAPX_ADQT_DIR}/packages/ant_design_qt")

if(NOT TARGET adqt::widgets)
    add_subdirectory("${SNAPX_ADQT_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/ant_design_qt")
endif()

set(SNAPX_STORAGE_SOURCES
    include/snapx/storage/preparedpngimage.h
    include/snapx/storage/applicationstorage.h
    include/snapx/storage/appstorageusage.h
    include/snapx/storage/capturehistoryrepository.h
    include/snapx/storage/capturehistorytypes.h
    include/snapx/storage/clipboardhistoryservice.h
    include/snapx/storage/configurationarchive.h
    include/snapx/storage/configurationstore.h
    include/snapx/storage/configurationschema.h
    include/snapx/storage/exportfilename.h
    include/snapx/storage/timevariables.h
    include/snapx/storage/persistedselectioncodec.h
    include/snapx/storage/persistedwindowgeometry.h
    include/snapx/storage/pinnedwindowrepository.h
    include/snapx/storage/pinnedwindowtypes.h
    include/snapx/storage/settingsadapters.h
    include/snapx/storage/storagelogging.h
    include/snapx/storage/storageresult.h
    include/snapx/storage/storageusagetracker.h
    src/storage/applicationstorage.cpp
    src/storage/storagedirectorychange.cpp
    src/storage/capturehistorypolicy_p.h
    src/storage/capturehistoryrepository.cpp
    src/storage/clipboardhistoryservice.cpp
    src/storage/configurationarchive.cpp
    src/storage/configurationstore.cpp
    src/storage/configurationschema.cpp
    src/storage/exportfilename.cpp
    src/storage/timevariables.cpp
    src/storage/screenshotexportvariables.cpp
    src/storage/persistedselectioncodec.cpp
    src/storage/persistedwindowgeometry.cpp
    src/storage/pinnedwindowrepository.cpp
    src/storage/preparedpngimage.cpp
    src/storage/settingsadapters.cpp
    src/storage/storagedirectoryutils_p.h
    src/storage/storagelogging.cpp
    src/storage/storageusagetracker.cpp
)
add_library(snapx_runtime_activity INTERFACE)
target_include_directories(snapx_runtime_activity INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_sources(snapx_runtime_activity INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/include/snapx/runtime/runtimeactivitytracker.h")
# Native sharing/printing and all export hosts share one scheduler and memory-admission budget.
add_library(snapx_export_scheduling STATIC src/presentation/services/screenshotexportcoordinator.cpp)
target_include_directories(snapx_export_scheduling PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(snapx_export_scheduling PUBLIC Qt6::Gui snapx_image_codec PRIVATE snapx_diagnostics)
snapx_register_source_capability(export_scheduling
    FULL_TARGET snapx_export_scheduling MINI_TARGET snapx_export_scheduling_mini)
snapx_source_requires(export_scheduling SOURCES
    include/snapx/presentation/screenshotexportcoordinator.h
    src/presentation/services/screenshotairdropservice.cpp
    src/presentation/services/screenshotprintservice.cpp)

add_library(snapx_memory_optimization STATIC
    src/runtime/memoryoptimizationcontroller.cpp)
target_link_libraries(snapx_memory_optimization PUBLIC snapx_runtime_activity Qt6::Core)
if(APPLE)
    target_sources(snapx_memory_optimization PRIVATE src/platform/macos/memoryoptimization.cpp)
    target_link_libraries(snapx_memory_optimization PRIVATE Qt6::Gui)
else()
    target_sources(snapx_memory_optimization PRIVATE src/platform/windows/memoryoptimization.cpp)
endif()
if(WIN32)
    target_link_libraries(snapx_memory_optimization PRIVATE psapi user32)
endif()

add_library(snapx_shortcuts STATIC
    include/snapx/shortcuts/shortcutbinding.h
    include/snapx/shortcuts/shortcutdisplayservice.h
    include/snapx/shortcuts/mathexpressionevaluator.h
    src/shortcuts/shortcutbinding.cpp
    src/shortcuts/shortcutdisplayservice.cpp
    src/shortcuts/mathexpressionevaluator.cpp
)
target_include_directories(snapx_shortcuts PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(snapx_shortcuts PUBLIC Qt6::Core Qt6::Gui)
if(APPLE)
    find_library(SNAPX_CARBON_FRAMEWORK NAMES Carbon REQUIRED)
    find_library(SNAPX_CORE_FOUNDATION_FRAMEWORK NAMES CoreFoundation REQUIRED)
    target_link_libraries(snapx_shortcuts PRIVATE
        "${SNAPX_CARBON_FRAMEWORK}"
        "${SNAPX_CORE_FOUNDATION_FRAMEWORK}"
    )
endif()

add_library(snapx_clipboard_files STATIC
    include/snapx/storage/clipboardfilecache.h
    src/storage/clipboardfilecache.cpp)
target_include_directories(snapx_clipboard_files PUBLIC include)
target_link_libraries(snapx_clipboard_files PUBLIC Qt6::Core)

add_library(snapx_storage STATIC ${SNAPX_STORAGE_SOURCES})
snow_enable_unity_build(snapx_storage)
# Repository implementations have independent anonymous-namespace helpers.
set_source_files_properties(
    src/storage/capturehistoryrepository.cpp
    src/storage/clipboardhistoryservice.cpp
    src/storage/pinnedwindowrepository.cpp
    src/storage/configurationschema.cpp
    PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
target_include_directories(snapx_storage PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(snapx_storage PRIVATE snow_draw_engine_c)
target_link_libraries(snapx_storage PUBLIC
    snapx_runtime_activity
    snapx_diagnostics
    snapx_image_codec
    snapx_shortcuts
    MINIZIP::minizip-ng
    Qt6::Core
    Qt6::Gui
)

add_library(snapx_translation STATIC
    include/snapx/app/accountsessionservice.h
    src/app/accountsessionservice.cpp
    include/snapx/storage/accountsecretstore.h
    src/storage/accountsecretstore.cpp
    include/snapx/translation/freetranslation.h
    include/snapx/translation/translationservice.h
    include/snapx/translation/translationlanguages.h
    include/snapx/translation/translationlanguagecatalog.h
    include/snapx/translation/translationlanguagedetector.h
    src/app/translationlanguagedetector.cpp
    src/app/translationservice.cpp
    include/snapx/presentation/selectedtexttranslationcontroller.h
    src/presentation/services/selectedtexttranslationcontroller.cpp
    include/snapx/network/apiclient.h
    src/network/boundednetworkresponse.h
    src/network/freetranslationprotocol.h
    src/network/apiclient.cpp
    include/snapx/presentation/translationlanguages.h
    src/presentation/services/translationlanguages.cpp
    include/snapx/presentation/translationpagecontroller.h
    src/presentation/services/translationpagecontroller.cpp
)
if(WIN32)
    target_link_libraries(snapx_translation PRIVATE crypt32)
elseif(APPLE)
    target_sources(snapx_translation PRIVATE src/platform/macos/accountsecretstore.mm)
    target_compile_options(snapx_translation PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
    target_link_libraries(snapx_translation PRIVATE
        "-framework Security" "-framework Foundation" "-framework LocalAuthentication")
    if(SNAPX_BUILD_TESTS)
        add_executable(snow-shot-macos-account-secret-store-tests
            tests/macos_account_secret_store_tests.mm
            src/storage/accountsecretstore.cpp
            src/platform/macos/accountsecretstore.mm)
        target_include_directories(snow-shot-macos-account-secret-store-tests PRIVATE include)
        target_compile_options(snow-shot-macos-account-secret-store-tests PRIVATE
            $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
        target_link_libraries(snow-shot-macos-account-secret-store-tests PRIVATE Qt6::Core
            "-framework Security" "-framework Foundation" "-framework LocalAuthentication")
        add_test(NAME snow-shot-macos-account-secret-store-tests
            COMMAND snow-shot-macos-account-secret-store-tests)
        set_tests_properties(snow-shot-macos-account-secret-store-tests PROPERTIES LABELS "unit;macos")
    endif()
endif()
snow_enable_unity_build(snapx_translation)
target_include_directories(snapx_translation PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(snapx_translation PUBLIC snapx_storage Qt6::Network
    PRIVATE snow_selected_text_c snow_language_detection_c)
target_compile_definitions(snapx_translation PRIVATE
    SNAPX_API_BASE_URL=\"${SNAPX_API_BASE_URL}\"
    SNAPX_FREE_TRANSLATION_API_BASE_URL=\"${SNAPX_FREE_TRANSLATION_API_BASE_URL}\"
)

add_library(snapx_window_shortcuts STATIC
    include/snapx/presentation/mousereleaseactioncontroller.h
    src/presentation/services/mousereleaseactioncontroller.cpp
    include/snapx/presentation/windowshortcutmanager.h
    src/presentation/services/windowshortcutmanager.cpp
)
target_include_directories(snapx_window_shortcuts PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_link_libraries(snapx_window_shortcuts PUBLIC Qt6::Widgets PRIVATE Qt6::GuiPrivate)
target_link_libraries(snapx_window_shortcuts PUBLIC snapx_shortcuts)
if(APPLE)
    target_sources(snapx_window_shortcuts PRIVATE src/platform/macos/windowshortcutinput.mm)
    target_link_libraries(snapx_window_shortcuts PRIVATE "-framework AppKit")
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/Translations.cmake")

set(SNAPX_SETTINGS_CATALOG_SOURCES
    include/snapx/presentation/settings/settingscatalog.h
    include/snapx/presentation/settings/settingsregistry.h
    src/presentation/components/icons/icons.cpp
    src/presentation/settings/settingscatalog.cpp
    src/presentation/settings/settingsregistry.cpp
)
# Widget targets also compile these icons. Keep their definitions separate from
# the catalog so pulling the catalog from its archive does not pull duplicate icons.
set_source_files_properties(src/presentation/components/icons/icons.cpp
    PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
add_library(snapx_settings_catalog STATIC ${SNAPX_SETTINGS_CATALOG_SOURCES})
snow_enable_unity_build(snapx_settings_catalog)
target_include_directories(snapx_settings_catalog PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(snapx_settings_catalog PUBLIC
    ant_design_icons_qt
    snapx_storage
    Qt6::Widgets
)

set(SNAPX_SETTINGS_SEARCH_SOURCES
    include/snapx/presentation/components/applicationsearchwidget.h
    include/snapx/presentation/languagemanager.h
    include/snapx/presentation/settings/settingssearchindex.h
    src/presentation/components/applicationsearchwidget.cpp
    src/presentation/services/languagemanager.cpp
    src/presentation/settings/settingssearchindex.cpp
)
add_library(snapx_settings_search STATIC ${SNAPX_SETTINGS_SEARCH_SOURCES})
snow_enable_unity_build(snapx_settings_search)
target_include_directories(snapx_settings_search PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(snapx_settings_search PUBLIC
    ant_design_icons_qt
    ant_design_qt
    snapx_settings_catalog
    snapx_storage
    Qt6::Widgets
)

add_library(snapx_main_window_skin STATIC
    include/snapx/presentation/mainwindowskincontroller.h
    include/snapx/presentation/mainwindowskinwidget.h
    src/presentation/services/mainwindowskincontroller.cpp
    src/presentation/components/mainwindowskinwidget.cpp)
target_include_directories(snapx_main_window_skin PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(snapx_main_window_skin PUBLIC Qt6::Widgets
    PRIVATE snapx_storage snapx_image_codec snow_draw_engine_qt_canvas)

set(SNAPX_SETTINGS_SOURCES
    include/snapx/presentation/components/accountpagewidget.h
    src/presentation/components/accountpagewidget.cpp
    src/presentation/services/pinnedtextstylecapture.cpp
    include/snapx/presentation/selectedtexttranslationcoordinator.h
    src/presentation/services/selectedtexttranslationcoordinator.cpp
    include/snapx/presentation/components/standalonetranslationwindow.h
    src/presentation/components/standalonetranslationwindow.cpp
    include/snapx/presentation/components/clipboardhistorypagewidget.h
    src/presentation/components/clipboardhistorypagewidget.cpp
    include/snapx/presentation/components/clipboardpreviewwindow.h
    src/presentation/components/clipboardpreviewwindow.cpp
    include/snapx/presentation/components/clipboardexportwindow.h
    src/presentation/components/clipboardexportwindow.cpp
    include/snapx/presentation/components/standaloneclipboardhistorywindow.h
    src/presentation/components/standaloneclipboardhistorywindow.cpp
    include/snapx/presentation/components/standaloneeverythingsearchwindow.h
    src/presentation/components/standaloneeverythingsearchwindow.cpp
    include/snapx/platform/windows/everythingsearchclient.h
    src/platform/windows/everythingsearchclient.cpp
    include/snapx/presentation/windowgeometrymemory.h
    src/presentation/windowgeometrymemory.cpp
    include/snapx/presentation/components/translationpagewidget.h
    include/snapx/presentation/components/translationserviceoptions.h
    src/presentation/components/translationpagewidget.cpp
    include/snapx/presentation/components/aboutpagewidget.h
    include/snapx/platform/windows/autostartregistration.h
    include/snapx/platform/windows/focusedfullscreenwindow.h
    include/snapx/platform/windows/printscreenshortcutrecorder.h
    include/snapx/shortcuts/shortcutrecorder.h
    include/snapx/presentation/components/pathinput.h
    include/snapx/presentation/components/formfields.h
    include/snapx/presentation/translatabletext.h
    include/snapx/presentation/settings/settingsformfield.h
    include/snapx/presentation/components/globalmouserow.h
    include/snapx/presentation/components/toolbareditorsettingswidget.h
    include/snapx/presentation/components/infotooltipicon.h
    include/snapx/presentation/components/pagecontainerwidget.h
    include/snapx/presentation/components/sectionheaderwidget.h
    include/snapx/presentation/components/confirmationskipbutton.h
    include/snapx/presentation/components/modalwindow.h
    include/snapx/presentation/components/windowconfirmation.h
    include/snapx/presentation/components/overlaycontrolbutton.h
    include/snapx/presentation/components/canvasactiontoolbar.h
    include/snapx/presentation/styles/sequencenumberbadgestyle.h
    include/snapx/presentation/components/imagedropsurface.h
    include/snapx/presentation/components/screenshothistorypagewidget.h
    include/snapx/presentation/components/emptystateicon.h
    include/snapx/presentation/components/texttranslationsettingswidget.h
    include/snapx/presentation/components/customaimodelssettingswidget.h
    include/snapx/presentation/components/settingscustomwidget.h
    include/snapx/presentation/components/settingspagewidget.h
    include/snapx/presentation/shortcutdisplaytext.h
    include/snapx/presentation/components/actionrow.h
    include/snapx/presentation/components/shortcutkeyrow.h
    include/snapx/presentation/components/shortcutconfigurationbutton.h
    include/snapx/presentation/components/storagestatussettingswidget.h
    include/snapx/presentation/screenshottoolbarlayoutmodel.h
    include/snapx/presentation/settings/settingsbackend.h
    include/snapx/presentation/settings/settingsruntimesession.h
    include/snapx/presentation/settings/applicationpriority.h
    include/snapx/presentation/styles/thememanager.h
    src/presentation/components/aboutpagewidget.cpp
    src/presentation/components/infotooltipicon.cpp
    src/presentation/components/globalmouserow.cpp
    src/presentation/components/pathinput.cpp
    src/presentation/components/formfields.cpp
    src/presentation/settings/settingsformfield.cpp
    src/presentation/components/pagecontainerwidget.cpp
    src/presentation/components/sectionheaderwidget.cpp
    src/presentation/components/screenshothistorypagewidget.cpp
    include/snapx/presentation/components/historyentrycard.h
    src/presentation/components/historyentrycard.cpp
    include/snapx/presentation/components/historyentryviewport.h
    src/presentation/components/historyentryviewport.cpp
    include/snapx/presentation/components/historyselectionbar.h
    include/snapx/presentation/components/historypagecommon.h
    src/presentation/components/historypagecommon.cpp
    include/snapx/presentation/components/pinnedwindowmanagementpagewidget.h
    src/presentation/components/pinnedwindowmanagementpagewidget.cpp
    src/presentation/services/screenshotclipboardcontent.cpp
    src/presentation/services/screenshotclipboardplacement.cpp
    src/presentation/services/screenshotclipboardappearance.cpp
    src/presentation/services/pinnedcolorswatch.cpp
    src/presentation/services/imageimportsourcereader_p.h
    src/presentation/services/imageimportsourcereader_p.cpp
    src/presentation/services/screenshotclipboarddibdecoder_avx2.cpp
    src/presentation/components/texttranslationsettingswidget.cpp
    src/presentation/components/customaimodelssettingswidget.cpp
    src/presentation/components/settingscustomwidget.cpp
    src/presentation/components/settingspagewidget.cpp
    include/snapx/presentation/components/screenrecordingsettingsdialog.h
    include/snapx/presentation/components/screenrecordingmodal.h
    src/presentation/components/screenrecordingsettingsdialog.cpp
    src/presentation/components/actionrow.cpp
    src/presentation/components/shortcutkeyrow.cpp
    src/presentation/components/shortcutconfigurationbutton.cpp
    src/presentation/components/storagestatussettingswidget.cpp
    src/presentation/settings/settingsbackend.cpp
    src/presentation/settings/settingsruntimesession.cpp
    src/presentation/settings/applicationpriority.cpp
    src/presentation/styles/buttonborder.cpp
    src/presentation/styles/mainwindowcomponenttoken.cpp
    src/presentation/styles/themecolorscheme.cpp
    src/presentation/styles/thememanager.cpp
    include/snapx/presentation/styles/uistyleconfig.h
    src/presentation/styles/uistyleconfig.cpp
    src/presentation/services/shortcutrecorder.cpp
)
if(WIN32)
    list(APPEND SNAPX_SETTINGS_SOURCES
        include/snapx/platform/windows/processpowerqos.h
        src/platform/windows/processpowerqos.cpp
        src/platform/windows/printscreenshortcutrecorder.cpp)
endif()
set(SNAPX_GLOBAL_SHORTCUT_SOURCES
    include/snapx/platform/gamewindowclassification.h
    src/platform/gamewindowclassification.cpp
    include/snapx/platform/focusedfullscreenwindow.h
    include/snapx/presentation/globalshortcutmanager.h
    include/snapx/presentation/globalshortcuttypes.h
    src/presentation/services/globalshortcutbackend_p.h
    src/presentation/services/globalshortcutbackend.cpp
    src/presentation/services/globalshortcutmanager.cpp
    src/platform/focusedfullscreenwindow.cpp
)
if(WIN32)
    list(APPEND SNAPX_GLOBAL_SHORTCUT_SOURCES
        include/snapx/platform/windows/windowalwaysontop.h
        src/platform/windows/windowalwaysontop.cpp
        src/platform/windows/globalshortcutbackend.cpp
        src/platform/windows/focusedfullscreenwindow.cpp)
elseif(APPLE)
    enable_language(OBJCXX)
    list(APPEND SNAPX_GLOBAL_SHORTCUT_SOURCES
        src/platform/macos/globalshortcutbackend.cpp
        src/platform/macos/focusedfullscreenwindow.mm)
endif()
list(APPEND SNAPX_SETTINGS_SOURCES ${SNAPX_GLOBAL_SHORTCUT_SOURCES})
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/components/screenshothistorypagewidget.cpp"
     _snow_shot_history_source)
string(FIND "${_snow_shot_history_source}" "QThreadPool::globalInstance()"
       _snow_shot_history_global_pool_call)
if(NOT _snow_shot_history_global_pool_call EQUAL -1)
    message(FATAL_ERROR
        "Screenshot History must use its dedicated executor, not QThreadPool::globalInstance().")
endif()
unset(_snow_shot_history_source)
unset(_snow_shot_history_global_pool_call)
add_library(snapx_file_manager STATIC
    include/snapx/platform/filemanager.h
    src/platform/filemanagerbackend_p.h
    src/platform/filemanager.cpp)
target_include_directories(snapx_file_manager PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(snapx_file_manager PUBLIC Qt6::Gui)
if(WIN32)
    target_sources(snapx_file_manager PRIVATE
        src/platform/windows/filemanagerbackend.cpp
        src/platform/windows/filemanagerbackend_p.h)
    target_link_libraries(snapx_file_manager PRIVATE shell32 shlwapi ole32 uuid)
elseif(APPLE)
    target_sources(snapx_file_manager PRIVATE src/platform/macos/filemanagerbackend.mm)
    target_link_libraries(snapx_file_manager PRIVATE "-framework AppKit")
endif()
if(SNAPX_BUILD_TESTS)
    add_executable(snow-shot-file-manager-tests tests/file_manager_tests.cpp)
    target_link_libraries(snow-shot-file-manager-tests PRIVATE snapx_file_manager)
    target_include_directories(snow-shot-file-manager-tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    if(WIN32)
        target_sources(snow-shot-file-manager-tests PRIVATE tests/file_manager_windows_tests.cpp)
        target_link_libraries(snow-shot-file-manager-tests PRIVATE shell32 shlwapi advapi32 ole32 uuid)
    endif()
    add_test(NAME snow-shot-file-manager-tests COMMAND snow-shot-file-manager-tests)
    set_tests_properties(snow-shot-file-manager-tests PROPERTIES LABELS unit
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
endif()

add_library(snapx_login_item STATIC
    include/snapx/platform/macos/loginitemservice.h
    src/platform/macos/loginitemservice.cpp)
target_include_directories(snapx_login_item PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(snapx_login_item PUBLIC Qt6::Core)
if(APPLE)
    target_sources(snapx_login_item PRIVATE src/platform/macos/loginitembackend.mm)
    target_link_libraries(snapx_login_item PRIVATE snapx_storage
        "-framework AppKit" "-framework Carbon" "-framework ServiceManagement")
endif()
if(SNAPX_BUILD_TESTS)
    add_executable(snow-shot-login-item-tests tests/login_item_tests.cpp)
    target_link_libraries(snow-shot-login-item-tests PRIVATE snapx_login_item)
    add_test(NAME snow-shot-login-item-tests COMMAND snow-shot-login-item-tests)
    set_tests_properties(snow-shot-login-item-tests PROPERTIES LABELS unit)
endif()
add_library(snapx_system_notification_controller STATIC
    include/snapx/presentation/systemnotificationcontroller.h
    src/presentation/services/systemnotificationcontroller.cpp)
target_include_directories(snapx_system_notification_controller PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(snapx_system_notification_controller PUBLIC Qt6::Core)
if(SNAPX_BUILD_TESTS)
    add_executable(snow-shot-system-notification-controller-tests
        tests/system_notification_controller_tests.cpp)
    target_link_libraries(snow-shot-system-notification-controller-tests PRIVATE
        snapx_system_notification_controller)
    add_test(NAME snow-shot-system-notification-controller-tests
        COMMAND snow-shot-system-notification-controller-tests)
    set_tests_properties(snow-shot-system-notification-controller-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
endif()
if(APPLE)
    add_library(snapx_system_notifications STATIC
        src/platform/macos/systemnotificationservice.h
        src/platform/macos/systemnotificationservice.mm)
    target_include_directories(snapx_system_notifications PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/macos"
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(snapx_system_notifications PUBLIC Qt6::Core
        PRIVATE "-framework Foundation" "-framework UserNotifications")
    if(SNAPX_BUILD_TESTS)
        add_executable(snow-shot-macos-system-notification-tests
            tests/macos_system_notification_tests.mm)
        target_link_libraries(snow-shot-macos-system-notification-tests PRIVATE
            snapx_system_notifications "-framework UserNotifications")
        add_test(NAME snow-shot-macos-system-notification-tests
            COMMAND snow-shot-macos-system-notification-tests)
        set_tests_properties(snow-shot-macos-system-notification-tests PROPERTIES
            LABELS "unit;macos" TIMEOUT 30)
    endif()
endif()
add_library(snapx_administrator STATIC
    src/platform/windows/autostartregistration.cpp
    src/platform/windows/shellcontextmenuregistration.cpp
    src/platform/windows/administratorlaunch.cpp)
target_include_directories(snapx_administrator PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(snapx_administrator PUBLIC Qt6::Core Qt6::Network)
if(WIN32)
    target_link_libraries(snapx_administrator PRIVATE taskschd ole32 oleaut32 advapi32 shell32 uuid comsuppw windowsapp)
endif()
if(SNAPX_BUILD_TESTS)
    if(WIN32)
        add_executable(snow-shot-store-platform-tests
            tests/store_platform_tests.cpp
            src/storage/storagedirectorychange.cpp
            src/platform/windows/autostartregistration.cpp
            src/platform/windows/shellcontextmenuregistration.cpp
            src/platform/windows/administratorlaunch.cpp)
        target_include_directories(snow-shot-store-platform-tests PRIVATE include)
        target_compile_definitions(snow-shot-store-platform-tests PRIVATE SNAPX_STORE_BUILD=1)
        target_link_libraries(snow-shot-store-platform-tests PRIVATE snapx_shortcuts
            Qt6::Core Qt6::Network taskschd ole32 oleaut32 advapi32 shell32 uuid comsuppw windowsapp)
        add_test(NAME snow-shot-store-platform-tests COMMAND snow-shot-store-platform-tests)
        set_tests_properties(snow-shot-store-platform-tests PROPERTIES LABELS "unit;windows" TIMEOUT 30)
    endif()
    add_executable(snow-shot-shell-image-launch-tests tests/shell_image_launch_tests.cpp)
    target_include_directories(snow-shot-shell-image-launch-tests PRIVATE include)
    target_link_libraries(snow-shot-shell-image-launch-tests PRIVATE Qt6::Core)
    add_test(NAME snow-shot-shell-image-launch-tests COMMAND snow-shot-shell-image-launch-tests)
    set_tests_properties(snow-shot-shell-image-launch-tests PROPERTIES LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_executable(snow-shot-shell-launch-coordinator-tests
        tests/shell_launch_coordinator_tests.cpp src/app/shelllaunchcoordinator.cpp)
    target_include_directories(snow-shot-shell-launch-coordinator-tests PRIVATE include)
    target_link_libraries(snow-shot-shell-launch-coordinator-tests PRIVATE Qt6::Core)
    add_test(NAME snow-shot-shell-launch-coordinator-tests
        COMMAND snow-shot-shell-launch-coordinator-tests)
    set_tests_properties(snow-shot-shell-launch-coordinator-tests PROPERTIES LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-administrator-launch-tests tests/administrator_launch_tests.cpp)
    target_link_libraries(snow-shot-administrator-launch-tests PRIVATE snapx_administrator)
    add_test(NAME snow-shot-administrator-launch-tests COMMAND snow-shot-administrator-launch-tests)
    set_tests_properties(snow-shot-administrator-launch-tests PROPERTIES LABELS "unit;windows" TIMEOUT 30)

    add_executable(snow-shot-startup-registration-report-tests
        tests/startup_registration_report_tests.cpp)
    target_link_libraries(snow-shot-startup-registration-report-tests PRIVATE Qt6::Widgets)
    snapx_import_offscreen_platform(snow-shot-startup-registration-report-tests)
    snapx_offscreen_qpa_environment(_SNAPX_STARTUP_REPORT_QPA_ENVIRONMENT)
    add_test(NAME snow-shot-startup-registration-report-tests
        COMMAND snow-shot-startup-registration-report-tests)
    set_tests_properties(snow-shot-startup-registration-report-tests PROPERTIES
        LABELS unit TIMEOUT 30 ENVIRONMENT "${_SNAPX_STARTUP_REPORT_QPA_ENVIRONMENT}")

    add_executable(snow-shot-application-restart-tests
        tests/application_restart_tests.cpp
        src/app/applicationrestart.cpp)
    target_include_directories(snow-shot-application-restart-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(snow-shot-application-restart-tests PRIVATE Qt6::Core Qt6::Network)
    add_test(NAME snow-shot-application-restart-tests COMMAND snow-shot-application-restart-tests)
    set_tests_properties(snow-shot-application-restart-tests PROPERTIES LABELS "unit" TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
endif()
add_library(snapx_permissions STATIC
    include/snapx/presentation/apppermissionservice.h
    src/presentation/services/apppermissionservice.cpp)
target_include_directories(snapx_permissions PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(snapx_permissions PUBLIC Qt6::Widgets snapx_shortcuts
    PRIVATE snapx_diagnostics)
if(APPLE)
    target_sources(snapx_permissions PRIVATE src/platform/macos/apppermissionbackend.mm)
    target_link_libraries(snapx_permissions PRIVATE
        "-framework AppKit"
        "-framework ApplicationServices"
        "-framework AVFoundation")
endif()
find_package(Qt6 REQUIRED COMPONENTS Concurrent)
add_library(snapx_cloud_upload STATIC
    include/snapx/presentation/screenshotclouduploadservice.h
    src/presentation/services/screenshotclouduploadservice.cpp
    src/presentation/services/screenshotexporttasks.cpp)
target_include_directories(snapx_cloud_upload PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(snapx_cloud_upload PUBLIC snapx_storage Qt6::Network Qt6::Concurrent)

add_library(snapx_settings STATIC ${SNAPX_SETTINGS_SOURCES}
    include/snapx/presentation/permissionguidecontroller.h
    include/snapx/presentation/components/permissionguidewidget.h
    src/presentation/services/permissionguidecontroller.cpp
    src/presentation/components/permissionguidewidget.cpp)
if(APPLE)
    target_sources(snapx_settings PRIVATE src/platform/macos/permissionguideplatform.mm)
endif()
target_sources(snapx_settings PRIVATE
    include/snapx/presentation/components/clouduploadsettingswidget.h
    src/presentation/components/clouduploadsettingswidget.cpp)
target_link_libraries(snapx_settings PUBLIC snapx_permissions snapx_login_item
    snapx_store_lifecycle)
qt_add_resources(snapx_settings "snapx_about_assets"
    PREFIX "/snapx/about"
    BASE "resources/about"
    FILES resources/about/illustration.svg
)
target_compile_definitions(snapx_settings PRIVATE
    SNAPX_WEBSITE_URL="${SNAPX_WEBSITE_URL}"
    SNAPX_PROJECT_URL="${SNAPX_PROJECT_URL}"
    SNAPX_QQ_GROUP_4_URL="${SNAPX_QQ_GROUP_4_URL}"
)
target_link_libraries(snapx_settings PRIVATE snapx_image_codec Qt6::Svg Qt6::Network snapx_administrator)
add_library(snapx_global_mouse STATIC
    include/snapx/presentation/globalmousemanager.h
    include/snapx/presentation/globalmousegesture.h
    include/snapx/presentation/globalmousetypes.h
    src/presentation/services/globalmousemanager.cpp
    src/presentation/services/globalmousegesture.cpp
    src/platform/globalmousebackend.cpp
)
target_include_directories(snapx_global_mouse PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(snapx_global_mouse PUBLIC snapx_storage Qt6::Gui)
if(WIN32)
    target_sources(snapx_global_mouse PRIVATE
        src/platform/windows/globalmousebackend.cpp
        src/platform/windows/globalmousebackend_p.h)
    target_link_libraries(snapx_global_mouse PRIVATE dwmapi user32)
endif()
if(APPLE)
    enable_language(OBJCXX)
    target_sources(snapx_global_mouse PRIVATE
        src/platform/macos/globalmousebackend.mm
        src/platform/macos/globalmouseinput.cpp
        src/platform/macos/globalmousebackend_p.h)
    find_library(SNAPX_APPKIT_FRAMEWORK NAMES AppKit REQUIRED)
    find_library(SNAPX_APPLICATION_SERVICES_FRAMEWORK NAMES ApplicationServices REQUIRED)
    find_library(SNAPX_CORE_FOUNDATION_FRAMEWORK NAMES CoreFoundation REQUIRED)
    find_library(SNAPX_CORE_GRAPHICS_FRAMEWORK NAMES CoreGraphics REQUIRED)
    target_link_libraries(snapx_global_mouse PRIVATE
        "${SNAPX_CARBON_FRAMEWORK}"
        "${SNAPX_APPKIT_FRAMEWORK}"
        "${SNAPX_APPLICATION_SERVICES_FRAMEWORK}"
        "${SNAPX_CORE_FOUNDATION_FRAMEWORK}"
        "${SNAPX_CORE_GRAPHICS_FRAMEWORK}")
    target_link_libraries(snapx_settings PRIVATE
        "${SNAPX_CARBON_FRAMEWORK}"
        "${SNAPX_APPKIT_FRAMEWORK}"
        "${SNAPX_CORE_GRAPHICS_FRAMEWORK}")
endif()
target_link_libraries(snapx_settings PRIVATE snapx_global_mouse)
snow_enable_unity_build(snapx_settings)
set_source_files_properties(
    src/presentation/styles/thememanager.cpp
    src/presentation/components/shortcutkeyrow.cpp
    src/platform/macos/globalshortcutbackend.cpp
    PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
target_include_directories(snapx_settings
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/network")
target_link_libraries(snapx_settings PUBLIC
    snapx_file_manager
    snapx_main_window_skin
    snapx_window_shortcuts
    snapx_translation
    ant_design_icons_qt
    ant_design_qt
    snapx_settings_search
    snapx_storage
    Qt6::Widgets
)
if(WIN32)
    target_link_libraries(snapx_settings PUBLIC advapi32 bcrypt dwmapi ntdll user32)
endif()

add_library(snapx_collage_core STATIC
    include/snapx/presentation/collagedocument.h
    src/presentation/collage/collagedocument.cpp
    src/presentation/collage/collagetransformedrows_p.h
    src/presentation/collage/collageresourcebudget.cpp
    src/presentation/collage/collageresourcebudget_p.h)
target_include_directories(snapx_collage_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/image")
target_link_libraries(snapx_collage_core PUBLIC snapx_image_codec
    snow_draw_engine_qt_canvas Qt6::Widgets)

add_library(snapx_collage STATIC
    include/snapx/presentation/collagewindow.h
    include/snapx/presentation/collagewindowcoordinator.h
    include/snapx/presentation/collagesettingsstore.h
    include/snapx/presentation/components/collageeditorwidget.h
    include/snapx/presentation/components/collagepdfpagegrid.h
    include/snapx/presentation/components/collagepdftemplatewidget.h
    include/snapx/presentation/components/collagepdfsettingswidget.h
    include/snapx/presentation/collagepdfexport.h
    src/presentation/collage/collagewindow.cpp
    src/presentation/collage/collagewindowcoordinator.cpp
    src/presentation/collage/collageeditorwidget.cpp
    src/presentation/collage/collagepdfpagegrid.cpp
    src/presentation/collage/collagepdftemplatewidget.cpp
    src/presentation/collage/collagepdfsettingswidget.cpp
    src/presentation/collage/collagepdfexport.cpp)
target_include_directories(snapx_collage PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/image")
target_link_libraries(snapx_collage PUBLIC snapx_collage_core snapx_settings
    snapx_image_split_core PRIVATE snapx_canvas_status_readout)

add_library(snapx_image_split_core STATIC
    include/snapx/presentation/imagesplitdocument.h
    src/presentation/imagesplit/imagesplitdocument.cpp
    src/presentation/imagesplit/imagesplitsmartlayout.cpp)
target_include_directories(snapx_image_split_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(snapx_image_split_core PUBLIC Qt6::Widgets)
add_library(snapx_image_split STATIC
    include/snapx/presentation/imagesplitwindow.h
    include/snapx/presentation/components/imagespliteditorwidget.h
    src/presentation/imagesplit/imagespliteditorwidget.cpp
    src/presentation/imagesplit/imagesplitwindow.cpp
    src/presentation/imagesplit/imagesplitimagepreparation_p.cpp
    src/presentation/imagesplit/imagesplitexport.cpp)
target_link_libraries(snapx_image_split PUBLIC snapx_image_split_core
    snapx_collage_core snapx_settings)

# Tests reuse the same export implementations as the application; the collage
# library itself supplies composition and never publishes history or auto-saves.
# Clipboard content and DIB decoding are supplied by snapx_settings.
set(SNAPX_COLLAGE_EXPORT_TEST_SOURCES
    include/snapx/presentation/screenshotsavepreviewcanvas.h
    src/presentation/services/screenshotmanualsave.cpp
    src/presentation/services/imageexporteditor.cpp
    src/presentation/services/screenshotsaveasfiledialog.cpp
    src/presentation/services/screenshotsavefooter.h
    src/presentation/services/screenshotsavefooter.cpp
    src/presentation/services/screenshotsaveresult.h
    src/presentation/services/screenshotsaveresult.cpp
    src/presentation/services/screenshotsaveexportpipeline.cpp
    src/presentation/services/screenshotsavepreviewcanvas.cpp
    src/presentation/services/screenshotclipboardservice.cpp
    src/presentation/services/screenshotexportartifact.cpp
    include/snapx/presentation/screenshotexportcoordinator.h
    src/presentation/services/screenshotexportpinnedsource.cpp
    src/presentation/services/screenshotimagefileservice.cpp
    src/presentation/services/screenshotpdfexport.cpp
    src/presentation/ocr/screenshotrecognitionimage.cpp
    src/presentation/ocr/screenshotocrpresentation.cpp
    src/presentation/ocr/screenshotocrtextlayout.cpp
    src/presentation/overlay/screenshotselectionshadowrenderer.cpp)
if(SNAPX_BUILD_TESTS)
    add_executable(snow-shot-collage-pdf-document-tests tests/collage_pdf_document_tests.cpp)
    target_link_libraries(snow-shot-collage-pdf-document-tests PRIVATE
        snapx_collage_core snapx_storage)
    add_test(NAME snow-shot-collage-pdf-document-tests COMMAND snow-shot-collage-pdf-document-tests)
    set_tests_properties(snow-shot-collage-pdf-document-tests PROPERTIES LABELS unit)
    add_executable(snow-shot-collage-pdf-export-tests tests/collage_pdf_export_tests.cpp
        src/presentation/collage/collagepdfexport.cpp
        src/presentation/services/screenshotpdfexport.cpp)
    target_include_directories(snow-shot-collage-pdf-export-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/image")
    target_link_libraries(snow-shot-collage-pdf-export-tests PRIVATE
        snapx_collage_core snapx_storage)
    add_test(NAME snow-shot-collage-pdf-export-tests COMMAND snow-shot-collage-pdf-export-tests)
    set_tests_properties(snow-shot-collage-pdf-export-tests PROPERTIES LABELS unit)
    add_executable(snow-shot-collage-document-tests tests/collage_document_tests.cpp)
    target_link_libraries(snow-shot-collage-document-tests PRIVATE snapx_collage_core)
    add_test(NAME snow-shot-collage-document-tests COMMAND snow-shot-collage-document-tests)
    set_tests_properties(snow-shot-collage-document-tests PROPERTIES LABELS unit
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    foreach(_collage_test IN ITEMS editor window)
        add_executable(snow-shot-collage-${_collage_test}-tests
            tests/collage_${_collage_test}_tests.cpp ${SNAPX_COLLAGE_EXPORT_TEST_SOURCES})
        target_include_directories(snow-shot-collage-${_collage_test}-tests PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/src/image"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/services")
        target_link_libraries(snow-shot-collage-${_collage_test}-tests PRIVATE
            snapx_collage snapx_diagnostics)
        snapx_import_offscreen_platform(snow-shot-collage-${_collage_test}-tests)
        snapx_add_translations(snow-shot-collage-${_collage_test}-tests)
        add_test(NAME snow-shot-collage-${_collage_test}-tests
            COMMAND snow-shot-collage-${_collage_test}-tests -platform offscreen)
        set_tests_properties(snow-shot-collage-${_collage_test}-tests PROPERTIES LABELS unit
            ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endforeach()
    foreach(_collage_pdf_test IN ITEMS grid settings window template)
        add_executable(snow-shot-collage-pdf-${_collage_pdf_test}-tests
            tests/collage_pdf_${_collage_pdf_test}_tests.cpp ${SNAPX_COLLAGE_EXPORT_TEST_SOURCES})
        target_include_directories(snow-shot-collage-pdf-${_collage_pdf_test}-tests PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/src/image"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/services")
        target_link_libraries(snow-shot-collage-pdf-${_collage_pdf_test}-tests PRIVATE
            snapx_collage snapx_diagnostics)
        snapx_import_offscreen_platform(snow-shot-collage-pdf-${_collage_pdf_test}-tests)
        snapx_add_translations(snow-shot-collage-pdf-${_collage_pdf_test}-tests)
        add_test(NAME snow-shot-collage-pdf-${_collage_pdf_test}-tests
            COMMAND snow-shot-collage-pdf-${_collage_pdf_test}-tests -platform offscreen)
        set_tests_properties(snow-shot-collage-pdf-${_collage_pdf_test}-tests PROPERTIES LABELS unit
            ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endforeach()
    foreach(_collage_drop_test IN ITEMS editor window)
        add_test(NAME snow-shot-collage-${_collage_drop_test}-drag-drop-tests
            COMMAND snow-shot-collage-${_collage_drop_test}-tests --drag-drop-only -platform offscreen)
        set_tests_properties(snow-shot-collage-${_collage_drop_test}-drag-drop-tests PROPERTIES
            LABELS unit
            ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endforeach()
    add_test(NAME snow-shot-collage-selection-outline-tests
        COMMAND snow-shot-collage-editor-tests --selection-outline-only -platform offscreen)
    set_tests_properties(snow-shot-collage-selection-outline-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-collage-footer-tests
        COMMAND snow-shot-collage-window-tests --footer-only -platform offscreen)
    set_tests_properties(snow-shot-collage-footer-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-collage-export-feedback-tests
        COMMAND snow-shot-collage-window-tests --export-feedback-only -platform offscreen)
    set_tests_properties(snow-shot-collage-export-feedback-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-collage-import-feedback-tests
        COMMAND snow-shot-collage-window-tests --import-feedback-only -platform offscreen)
    set_tests_properties(snow-shot-collage-import-feedback-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-collage-file-dialog-tests
        COMMAND snow-shot-collage-window-tests --file-dialog-only -platform offscreen)
    set_tests_properties(snow-shot-collage-file-dialog-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-collage-singleton-tests
        COMMAND snow-shot-collage-window-tests --singleton-only -platform offscreen)
    set_tests_properties(snow-shot-collage-singleton-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-collage-selected-files-tests
        COMMAND snow-shot-collage-window-tests --selected-files-only -platform offscreen)
    set_tests_properties(snow-shot-collage-selected-files-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-collage-layout-control-tests
        COMMAND snow-shot-collage-window-tests --layout-controls-only -platform offscreen)
    set_tests_properties(snow-shot-collage-layout-control-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-collage-fit-control-tests
        COMMAND snow-shot-collage-editor-tests --fit-control-only -platform offscreen)
    set_tests_properties(snow-shot-collage-fit-control-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-collage-thumbnail-action-tests
        COMMAND snow-shot-collage-editor-tests --thumbnail-actions-only -platform offscreen)
    set_tests_properties(snow-shot-collage-thumbnail-action-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-collage-spacing-unit-tests
        COMMAND snow-shot-collage-editor-tests --spacing-units-only -platform offscreen)
    set_tests_properties(snow-shot-collage-spacing-unit-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-collage-empty-state-tests
        COMMAND snow-shot-collage-editor-tests --empty-state-only -platform offscreen)
    set_tests_properties(snow-shot-collage-empty-state-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-collage-history-import-tests
        COMMAND snow-shot-capture-history-repository-tests --collage-only)
    add_test(NAME snow-shot-collage-history-selection-tests
        COMMAND snow-shot-screenshot-history-page-tests --collage-only -platform offscreen)
    add_test(NAME snow-shot-collage-pinned-import-tests
        COMMAND snow-shot-collage-window-tests --pinned-import-only -platform offscreen)
    add_test(NAME snow-shot-collage-live-pinned-import-tests
        COMMAND snow-shot-collage-window-tests --live-pinned-import-only -platform offscreen)
    set_tests_properties(snow-shot-collage-live-pinned-import-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-collage-pinned-import-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-collage-history-import-tests
        snow-shot-collage-history-selection-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
endif()
if(SNAPX_WORKSPACE_BUILD_BENCHMARKS)
    add_executable(snow-shot-collage-pdf-performance-benchmark
        tests/collage_pdf_performance_benchmark.cpp ${SNAPX_COLLAGE_EXPORT_TEST_SOURCES})
    target_link_libraries(snow-shot-collage-pdf-performance-benchmark PRIVATE
        snapx_collage snapx_diagnostics)
    target_include_directories(snow-shot-collage-pdf-performance-benchmark PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/image")
    snapx_import_offscreen_platform(snow-shot-collage-pdf-performance-benchmark)
    add_executable(snow-shot-collage-performance-benchmark tests/collage_performance_benchmark.cpp
        ${SNAPX_COLLAGE_EXPORT_TEST_SOURCES})
    target_link_libraries(snow-shot-collage-performance-benchmark PRIVATE
        snapx_collage snapx_diagnostics)
    target_include_directories(snow-shot-collage-performance-benchmark PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/image")
    if(WIN32)
        target_link_libraries(snow-shot-collage-performance-benchmark PRIVATE psapi)
    endif()
    snapx_import_offscreen_platform(snow-shot-collage-performance-benchmark)

    add_executable(snow-shot-collage-rows-performance-benchmark
        tests/collage_rows_performance_benchmark.cpp)
    target_link_libraries(snow-shot-collage-rows-performance-benchmark PRIVATE
        snapx_collage_core)
    if(WIN32)
        target_link_libraries(snow-shot-collage-rows-performance-benchmark PRIVATE psapi)
    endif()

    add_executable(snow-shot-collage-workflow-performance-benchmark
        tests/collage_workflow_performance_benchmark.cpp
        ${SNAPX_COLLAGE_EXPORT_TEST_SOURCES})
    target_link_libraries(snow-shot-collage-workflow-performance-benchmark PRIVATE
        snapx_collage snapx_diagnostics)
    target_include_directories(snow-shot-collage-workflow-performance-benchmark PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/image")
    snapx_import_offscreen_platform(snow-shot-collage-workflow-performance-benchmark)

    add_executable(snow-shot-collage-clipboard-performance-benchmark
        tests/collage_clipboard_performance_benchmark.cpp
        ${SNAPX_COLLAGE_EXPORT_TEST_SOURCES})
    target_link_libraries(snow-shot-collage-clipboard-performance-benchmark PRIVATE
        snapx_collage snapx_diagnostics)
    target_include_directories(snow-shot-collage-clipboard-performance-benchmark PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/image")
    snapx_import_offscreen_platform(snow-shot-collage-clipboard-performance-benchmark)

    add_executable(snow-shot-collage-import-performance-benchmark
        tests/collage_import_performance_benchmark.cpp
        src/presentation/services/screenshotclipboardcontent.cpp
    src/presentation/services/screenshotclipboardplacement.cpp
    src/presentation/services/screenshotclipboardappearance.cpp
        src/presentation/services/pinnedcolorswatch.cpp
        src/presentation/services/screenshotclipboarddibdecoder_avx2.cpp)
    target_link_libraries(snow-shot-collage-import-performance-benchmark PRIVATE
        snapx_storage snapx_clipboard_placement snapx_image_codec
        snapx_diagnostics Qt6::Widgets)
    target_include_directories(snow-shot-collage-import-performance-benchmark PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include" "${CMAKE_CURRENT_SOURCE_DIR}/src/image")
    snapx_import_offscreen_platform(snow-shot-collage-import-performance-benchmark)
    if(WIN32)
        target_link_libraries(snow-shot-collage-workflow-performance-benchmark PRIVATE psapi)
        target_link_libraries(snow-shot-collage-clipboard-performance-benchmark PRIVATE psapi)
        target_link_libraries(snow-shot-collage-import-performance-benchmark PRIVATE psapi)
    endif()
    add_custom_target(snow-shot-collage-workflow-benchmarks DEPENDS
        snow-shot-collage-performance-benchmark
        snow-shot-collage-rows-performance-benchmark
        snow-shot-collage-workflow-performance-benchmark
        snow-shot-collage-import-performance-benchmark
        snow-shot-collage-clipboard-performance-benchmark
        snow-shot-save-to-file-performance-benchmark
        snow_image_memory_performance_benchmark)
endif()

if(SNAPX_BUILD_TESTS)
    # Compile the focused collage workflows in one dependency graph so MSBuild
    # can share codec/library work while building independent test executables.
    add_custom_target(snow-shot-collage-optimization-tests DEPENDS
        snow-shot-collage-document-tests
        snow-shot-collage-editor-tests
        snow-shot-collage-window-tests
        snow-shot-pinned-window-repository-tests
        snow-shot-clipboard-content-tests
        snow-shot-export-artifact-tests
        snow-shot-export-dialog-workflow-tests)
    if(TARGET snow-canvas-image-tests)
        add_dependencies(snow-shot-collage-optimization-tests snow-canvas-image-tests)
    endif()
    foreach(_collage_native_test IN ITEMS snow_image_core_tests snow_image_raster_export_tests
            snow_image_resource_plan_tests)
        if(TARGET ${_collage_native_test})
            add_dependencies(snow-shot-collage-optimization-tests ${_collage_native_test})
        endif()
    endforeach()
    add_test(NAME snow-shot-collage-source-only-pin-tests
        COMMAND snow-shot-pinned-window-repository-tests --source-only)
    add_test(NAME snow-shot-collage-first-frame-import-tests
        COMMAND snow-shot-clipboard-content-tests --first-frame-only)
    add_test(NAME snow-shot-collage-lazy-row-tests
        COMMAND snow-shot-export-artifact-tests --row-source-only)
    add_test(NAME snow-shot-collage-fused-clipboard-tests
        COMMAND snow-shot-export-artifact-tests --clipboard-fusion-only)
    set_tests_properties(snow-shot-collage-source-only-pin-tests
        snow-shot-collage-first-frame-import-tests
        snow-shot-collage-lazy-row-tests
        snow-shot-collage-fused-clipboard-tests PROPERTIES
        LABELS unit TIMEOUT 90
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    if(SNAPX_WORKSPACE_BUILD_BENCHMARKS)
        add_custom_target(snow-shot-collage-validation DEPENDS
            snow-shot-collage-optimization-tests snow-shot-collage-workflow-benchmarks)
    endif()
endif()

if(SNAPX_BUILD_TESTS)
    add_executable(snow-shot-image-split-document-tests tests/imagesplit_document_tests.cpp)
    snapx_offscreen_qpa_environment(_SNAPX_IMAGE_SPLIT_QPA_ENVIRONMENT)
    if(WIN32)
        list(APPEND _SNAPX_IMAGE_SPLIT_QPA_ENVIRONMENT "QT_QPA_FONTDIR=$ENV{SystemRoot}/Fonts")
    endif()
    target_link_libraries(snow-shot-image-split-document-tests PRIVATE snapx_image_split_core)
    add_test(NAME snow-shot-image-split-document-tests COMMAND snow-shot-image-split-document-tests)
    set_tests_properties(snow-shot-image-split-document-tests PROPERTIES LABELS unit
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_executable(snow-shot-image-split-smart-tests tests/imagesplit_smart_tests.cpp)
    target_link_libraries(snow-shot-image-split-smart-tests PRIVATE snapx_image_split_core)
    add_test(NAME snow-shot-image-split-smart-tests COMMAND snow-shot-image-split-smart-tests)
    set_tests_properties(snow-shot-image-split-smart-tests PROPERTIES LABELS unit
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    foreach(_image_split_test IN ITEMS editor window export)
        add_executable(snow-shot-image-split-${_image_split_test}-tests
            tests/imagesplit_${_image_split_test}_tests.cpp ${SNAPX_COLLAGE_EXPORT_TEST_SOURCES})
        target_include_directories(snow-shot-image-split-${_image_split_test}-tests PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/src/image"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/services")
        target_link_libraries(snow-shot-image-split-${_image_split_test}-tests PRIVATE
            snapx_image_split snapx_diagnostics)
        snapx_import_offscreen_platform(snow-shot-image-split-${_image_split_test}-tests)
        snapx_add_translations(snow-shot-image-split-${_image_split_test}-tests)
        add_test(NAME snow-shot-image-split-${_image_split_test}-tests
            COMMAND snow-shot-image-split-${_image_split_test}-tests -platform offscreen)
        set_tests_properties(snow-shot-image-split-${_image_split_test}-tests PROPERTIES LABELS unit
            ENVIRONMENT "${_SNAPX_IMAGE_SPLIT_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endforeach()
    add_test(NAME snow-shot-split-selected-images-tests
        COMMAND snow-shot-image-split-window-tests --selected-files-only -platform offscreen)
    set_tests_properties(snow-shot-split-selected-images-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_IMAGE_SPLIT_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-image-paste-tests tests/image_paste_tests.cpp
        ${SNAPX_COLLAGE_EXPORT_TEST_SOURCES})
    target_include_directories(snow-shot-image-paste-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/image"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/services")
    target_link_libraries(snow-shot-image-paste-tests PRIVATE
        snapx_image_split snapx_collage snapx_diagnostics)
    snapx_import_offscreen_platform(snow-shot-image-paste-tests)
    snapx_add_translations(snow-shot-image-paste-tests)
    add_test(NAME snow-shot-image-paste-tests COMMAND snow-shot-image-paste-tests -platform offscreen)
    set_tests_properties(snow-shot-image-paste-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_IMAGE_SPLIT_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-image-split-pdf-handoff-tests tests/imagesplit_pdf_handoff_tests.cpp
        ${SNAPX_COLLAGE_EXPORT_TEST_SOURCES})
    target_include_directories(snow-shot-image-split-pdf-handoff-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/image"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/services")
    target_link_libraries(snow-shot-image-split-pdf-handoff-tests PRIVATE
        snapx_image_split snapx_collage snapx_diagnostics)
    snapx_import_offscreen_platform(snow-shot-image-split-pdf-handoff-tests)
    snapx_add_translations(snow-shot-image-split-pdf-handoff-tests)
    add_test(NAME snow-shot-image-split-pdf-handoff-tests
        COMMAND snow-shot-image-split-pdf-handoff-tests -platform offscreen)
    set_tests_properties(snow-shot-image-split-pdf-handoff-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_IMAGE_SPLIT_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-image-split-preview-tests tests/imagesplit_preview_tests.cpp)
    target_include_directories(snow-shot-image-split-preview-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/imagesplit")
    target_link_libraries(snow-shot-image-split-preview-tests PRIVATE snapx_image_split)
    add_test(NAME snow-shot-image-split-preview-tests COMMAND snow-shot-image-split-preview-tests)
    set_tests_properties(snow-shot-image-split-preview-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_IMAGE_SPLIT_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-image-split-canvas-tests
        COMMAND snow-shot-image-split-editor-tests --canvas-only -platform offscreen)
    set_tests_properties(snow-shot-image-split-canvas-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_IMAGE_SPLIT_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-image-split-icon-tests
        COMMAND snow-shot-generated-icon-pack-tests --image-splitting-only)
    add_test(NAME snow-shot-image-split-pinned-source-tests
        COMMAND snow-shot-pinned-window-tests --splitting-snapshot-only -platform offscreen)
    set_tests_properties(snow-shot-image-split-icon-tests snow-shot-image-split-pinned-source-tests
        PROPERTIES LABELS unit ENVIRONMENT "${_SNAPX_IMAGE_SPLIT_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    if(WIN32)
        set_tests_properties(snow-shot-image-split-icon-tests PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=windows;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QWindowsIntegrationPlugin>")
    endif()
endif()
if(SNAPX_WORKSPACE_BUILD_BENCHMARKS)
    add_executable(snow-shot-image-split-performance-benchmark
        tests/imagesplit_performance_benchmark.cpp ${SNAPX_COLLAGE_EXPORT_TEST_SOURCES})
    target_link_libraries(snow-shot-image-split-performance-benchmark PRIVATE
        snapx_image_split snapx_diagnostics)
    target_include_directories(snow-shot-image-split-performance-benchmark PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/image"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/imagesplit")
    if(WIN32)
        target_link_libraries(snow-shot-image-split-performance-benchmark PRIVATE psapi)
    endif()
    snapx_import_offscreen_platform(snow-shot-image-split-performance-benchmark)
    # Capture these two Release libraries before a change to compare new scenarios against the
    # actual previous implementation with the same fixture, dependencies and measurement code.
    set(SNAPX_IMAGE_SPLIT_BASELINE_LIBRARY_DIR "" CACHE PATH
        "Directory containing captured Release Image Splitting libraries for comparison")
    if(SNAPX_IMAGE_SPLIT_BASELINE_LIBRARY_DIR)
        foreach(_part IN ITEMS core ui)
            add_library(snapx_image_split_baseline_${_part} STATIC IMPORTED)
        endforeach()
        set_target_properties(snapx_image_split_baseline_core PROPERTIES
            IMPORTED_LOCATION "${SNAPX_IMAGE_SPLIT_BASELINE_LIBRARY_DIR}/${CMAKE_STATIC_LIBRARY_PREFIX}snapx_image_split_core${CMAKE_STATIC_LIBRARY_SUFFIX}"
            INTERFACE_LINK_LIBRARIES Qt6::Widgets)
        set_target_properties(snapx_image_split_baseline_ui PROPERTIES
            IMPORTED_LOCATION "${SNAPX_IMAGE_SPLIT_BASELINE_LIBRARY_DIR}/${CMAKE_STATIC_LIBRARY_PREFIX}snapx_image_split${CMAKE_STATIC_LIBRARY_SUFFIX}"
            INTERFACE_LINK_LIBRARIES "snapx_image_split_baseline_core;snapx_collage_core;snapx_settings")
        add_executable(snow-shot-image-split-baseline-performance-benchmark
            tests/imagesplit_performance_benchmark.cpp ${SNAPX_COLLAGE_EXPORT_TEST_SOURCES})
        target_compile_definitions(snow-shot-image-split-baseline-performance-benchmark PRIVATE
            SNAPX_IMAGE_SPLIT_BASELINE=1)
        target_include_directories(snow-shot-image-split-baseline-performance-benchmark PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/include" "${CMAKE_CURRENT_SOURCE_DIR}/src/image"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/imagesplit")
        target_link_libraries(snow-shot-image-split-baseline-performance-benchmark PRIVATE
            snapx_image_split_baseline_ui snapx_diagnostics)
        if(TARGET snapx_full_rust_ffi_bundle)
            set_property(TARGET snow-shot-image-split-baseline-performance-benchmark PROPERTY
                SNOW_RUST_BUNDLE_OVERRIDE snapx_full_rust_ffi_bundle)
        endif()
        if(WIN32)
            target_link_libraries(snow-shot-image-split-baseline-performance-benchmark PRIVATE psapi)
        endif()
        snapx_import_offscreen_platform(snow-shot-image-split-baseline-performance-benchmark)
    endif()
endif()

set(PROJECT_HEADERS
    include/snapx/app/mcp/mcpstartuperror.h
    include/snapx/app/mcp/screenshotmcpsession.h
    include/snapx/app/mcp/screenshotmcpserver.h
    include/snapx/app/mcp/mcpapplicationservice.h
    include/snapx/app/mcp/mcpdocumentservice.h
    include/snapx/app/mcp/mcpjobregistry.h
    include/snapx/app/mcp/mcpmediaservice.h
    include/snapx/app/mcp/mcpruntimegraph.h
    include/snapx/app/applicationactiongate.h
    include/snapx/app/applicationinputguard.h
    include/snapx/app/deferredstartup.h
    include/snapx/presentation/screenshotencodingsettings.h
    include/snapx/presentation/directcapturecontroller.h
    include/snapx/presentation/directcaptureworkflow.h
    include/snapx/presentation/directcapturehistory.h
    include/snapx/presentation/screenshottabledocument.h
    include/snapx/presentation/screenshottableeditor.h
    include/snapx/app/applicationcontroller.h
    include/snapx/app/applicationrestart.h
    include/snapx/app/singleinstancecoordinator.h
    include/snapx/platform/windows/autostartregistration.h
    include/snapx/platform/windows/focusedfullscreenwindow.h
    include/snapx/platform/windows/monitorgeometry.h
    include/snapx/platform/windows/windowchrome.h
    include/snapx/platform/windowcaptureexclusion.h
    include/snapx/platform/physicalcursor.h
    include/snapx/presentation/components/aspectratiolockbutton.h
    include/snapx/presentation/components/contentcardwidget.h
    include/snapx/presentation/components/maincontentheaderwidget.h
    include/snapx/presentation/components/icons/icons.h
    include/snapx/presentation/components/settingspageutils.h
    include/snapx/presentation/components/sidebarwidget.h
    include/snapx/presentation/components/titlebarwidget.h
    include/snapx/presentation/mainwindow.h
    include/snapx/presentation/screenshotcapturecoordinator.h
    include/snapx/presentation/screenshotcapturedisplaymodelreconciler.h
    include/snapx/presentation/screenshotcaptureruntimeadapter.h
    include/snapx/presentation/screenshotcapturestate.h
    include/snapx/presentation/screenshotcaptureworkflow.h
    include/snapx/presentation/screenshotstartupcontext.h
    include/snapx/presentation/screenshotcanvascolorsampler.h
    include/snapx/presentation/screenshotcanvascolorsamplerwindow.h
    include/snapx/presentation/screenshotcaptureworkflowports.h
    include/snapx/presentation/screenshotcanvasrenderer.h
    include/snapx/presentation/screenshotclipboardcontent.h
    include/snapx/presentation/screenshotclipboardservice.h
    include/snapx/presentation/screenshotresultcompositor.h
    include/snapx/presentation/screenshotselectionshadowrenderer.h
    include/snapx/presentation/screenshotshadowprofile.h
    include/snapx/presentation/screenshotcolorpickercontroller.h
    include/snapx/presentation/screenshotcolorpickerwindow.h
    include/snapx/presentation/screenshotcontroller.h
    include/snapx/presentation/screenshotdialogowner.h
    include/snapx/presentation/screenshotshortcutexitconfirmation.h
    include/snapx/presentation/windowgroupswitchercontroller.h
    include/snapx/presentation/windowgroupswitcherpopup.h
    include/snapx/presentation/pinnedwindowgroupmanager.h
    include/snapx/presentation/globalshortcuttypes.h
    include/snapx/presentation/screenshotdefaultstyles.h
    include/snapx/presentation/canvasdrawingpreferences.h
    include/snapx/presentation/screenshotcanvastoolstyles.h
    include/snapx/presentation/screenshotdisplayconfigurationobserver.h
    include/snapx/presentation/screenshotdisplaysession.h
    include/snapx/presentation/screenshotexportservice.h
    include/snapx/presentation/screenshotexportartifact.h
    include/snapx/presentation/screenshotexportcoordinator.h
    include/snapx/presentation/screenshotimagefileservice.h
    include/snapx/presentation/screenshotimagerowsource.h
    include/snapx/presentation/screenshotfloatingtoolpalettewindow.h
    include/snapx/presentation/historypinplacement.h
    include/snapx/presentation/screenshotselectionpin.h
    include/snapx/presentation/screenshotgeometry.h
    include/snapx/presentation/screenshotguidelinerendering.h
    include/snapx/presentation/screenshothistoryservice.h
    include/snapx/presentation/screenshothistorytypes.h
    include/snapx/presentation/screenshotintelligentselectionmodel.h
    include/snapx/presentation/screenshotinteractionstate.h
    include/snapx/presentation/screenshotocrcontroller.h
    include/snapx/presentation/screenshotocrrecognitionservice.h
    include/snapx/presentation/screenshotocrassets.h
    include/snapx/presentation/screenshotrecognitionresults.h
    include/snapx/presentation/screenshotqrrecognitionservice.h
    include/snapx/presentation/screenshotmessageservice.h
    include/snapx/presentation/screenshotocrpresentation.h
    include/snapx/ocrtextoptions.h
    include/snapx/presentation/screenshotocrtexteditingsession.h
    include/snapx/presentation/screenshotocrvisuals.h
    include/snapx/presentation/screenshotocrtextlayer.h
    include/snapx/presentation/screenshotrecognitionwindow.h
    include/snapx/presentation/screenshotrecognitionsessioncontroller.h
    include/snapx/presentation/screenshotpinnededitcontroller.h
    include/snapx/presentation/screenshotpinnedwindow.h
    include/snapx/presentation/screenshotpresentationservices.h
    include/snapx/presentation/screenshotshortcuthints.h
    include/snapx/presentation/screenshotsmartselectiontransition.h
    include/snapx/presentation/screenshotselectioneditworkflow.h
    include/snapx/presentation/screenshotselectioneditworkflowports.h
    include/snapx/presentation/screenshotselectionexportuiservices.h
    include/snapx/presentation/screenshotselectiongeometry.h
    include/snapx/presentation/screenshotselectionlimits.h
    include/snapx/image/screenshotregiongeometry.h
    include/snapx/image/screenshotregionpoints.h
    include/snapx/presentation/screenshotregionpreferences.h
    include/snapx/presentation/screenshotregiontypecontrol.h
    include/snapx/presentation/screenshotselectionmodel.h
    include/snapx/presentation/screenshotselectionexportworkflowports.h
    include/snapx/presentation/screenshotselectionparams.h
    include/snapx/presentation/screenshotselectionresizemodalcontent.h
    include/snapx/presentation/screenshotselectionresizeworkflow.h
    include/snapx/presentation/screenshotsaveasfiledialog.h
    include/snapx/presentation/screenshotselectionsettingsstore.h
    include/snapx/presentation/screenshotsourceimagecomposer.h
    include/snapx/presentation/screenshotselectiontoolbarwidget.h
    include/snapx/presentation/screenshotscrollingcapturecontroller.h
    include/snapx/presentation/screenshotscrollingsnapshot.h
    include/snapx/presentation/screenshotscrollingtypes.h
    include/snapx/presentation/screenshotscrollingthumbnailwidget.h
    include/snapx/presentation/screenshotoverlaycanvaspresenter.h
    include/snapx/presentation/screenshotoverlaycoordinator.h
    include/snapx/presentation/screenshotoverlayeventsink.h
    include/snapx/presentation/screenshotoverlayinteractionadapter.h
    include/snapx/presentation/screenshotoverlayinputhandler.h
    include/snapx/presentation/screenshotoverlayshortcutcontroller.h
    include/snapx/presentation/screenshotoverlaypool.h
    include/snapx/presentation/screenshotoverlayuihost.h
    include/snapx/presentation/screenshotoverlaywindow.h
    include/snapx/presentation/screenshotselectorcoordinator.h
    src/presentation/selector/screenshotselectorpolicy.h
    src/presentation/selector/screenshotselectordisplaygeometry.h
    include/snapx/presentation/screenshotselectorworkflow.h
    include/snapx/presentation/screenshotselectorworkflowports.h
    include/snapx/presentation/screenshottoolbarcommands.h
    include/snapx/presentation/screenshottoolbarpresenter.h
    include/snapx/presentation/screenshottoolbarpresentationstatefactory.h
    include/snapx/presentation/screenshottoolcommandworkflow.h
    include/snapx/presentation/screenshottoolcommandworkflowports.h
    include/snapx/presentation/screenshottoolbarmainpanel.h
    include/snapx/presentation/screenshottoolpalette.h
    include/snapx/presentation/screenshottoolpalettehost.h
    include/snapx/presentation/screenshottoolbarwindow.h
    include/snapx/presentation/screenshottypes.h
    include/snapx/presentation/screenshotuipreferences.h
    include/snapx/presentation/screenshotselectiondisplayunit.h
    include/snapx/presentation/screenrecordingareawindow.h
    include/snapx/presentation/screenrecordingcontroller.h
    include/snapx/presentation/screenrecordingfolder.h
    include/snapx/presentation/screenrecordingshortcutcontroller.h
    include/snapx/presentation/screenrecordingtoolbarwindow.h
    include/snapx/presentation/styles/mainwindowcomponenttoken.h
    include/snapx/presentation/styles/buttonborder.h
    include/snapx/presentation/styles/themecolorscheme.h
    include/snapx/presentation/floatingtoolbarcontroller.h
    include/snapx/presentation/systemtraycontroller.h
)

add_library(snapx_airdrop STATIC src/presentation/services/screenshotairdropservice.cpp)
snapx_register_source_capability(airdrop
    FULL_TARGET snapx_airdrop MINI_TARGET snapx_airdrop_mini)
snapx_source_requires(airdrop SOURCES
    src/presentation/services/screenshotcontroller.cpp
    src/presentation/pinned/screenshotpinnedlive.cpp
    src/presentation/pinned/screenshotpinnedwindow.cpp)
target_include_directories(snapx_airdrop PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${SNAPX_SNOW_IMAGE_DIR}/include")
target_link_libraries(snapx_airdrop PUBLIC Qt6::Widgets snapx_image_codec PRIVATE snapx_diagnostics)
if(APPLE)
    target_sources(snapx_airdrop PRIVATE src/platform/macos/nativeairdrop.mm)
    target_compile_options(snapx_airdrop PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
    target_link_libraries(snapx_airdrop PRIVATE "-framework AppKit")
else()
    target_sources(snapx_airdrop PRIVATE src/presentation/services/nativeairdropunsupported.cpp)
endif()

add_library(snapx_print STATIC src/presentation/services/screenshotprintservice.cpp)
snapx_register_source_capability(print
    FULL_TARGET snapx_print MINI_TARGET snapx_print_mini)
snapx_source_requires(print SOURCES
    src/presentation/services/screenshotcontroller.cpp
    src/presentation/pinned/screenshotpinnedlive.cpp
    src/presentation/pinned/screenshotpinnedwindow.cpp
    src/presentation/imageediting/imageeditingexportcontroller.cpp)
target_include_directories(snapx_print PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${SNAPX_SNOW_IMAGE_DIR}/include")
target_link_libraries(snapx_print PUBLIC Qt6::Widgets snapx_image_codec PRIVATE snapx_diagnostics)
if(WIN32)
    target_sources(snapx_print PRIVATE src/platform/windows/nativeprint.cpp
        src/platform/windows/nativeprintdocument.cpp)
    target_link_libraries(snapx_print PRIVATE Qt6::Concurrent shell32 uuid ole32 runtimeobject windowsapp
        d2d1 d3d11 dxgi windowscodecs)
elseif(APPLE)
    target_sources(snapx_print PRIVATE src/platform/macos/nativeprint.mm
        src/platform/macos/nativeprintimage.mm)
    target_compile_options(snapx_print PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
    target_link_libraries(snapx_print PRIVATE "-framework AppKit")
else()
    target_sources(snapx_print PRIVATE src/presentation/services/nativeprintunsupported.cpp)
endif()

add_library(snapx_export_naming STATIC)
target_include_directories(snapx_export_naming PUBLIC include)
target_link_libraries(snapx_export_naming PUBLIC Qt6::Gui)
if(APPLE)
    target_sources(snapx_export_naming PRIVATE src/platform/macos/screenshotwindownames.mm)
    target_link_libraries(snapx_export_naming PRIVATE "-framework AppKit" "-framework CoreGraphics")
else()
    target_sources(snapx_export_naming PRIVATE src/platform/windows/screenshotwindownames.cpp)
    if(WIN32)
        target_link_libraries(snapx_export_naming PRIVATE dwmapi version)
    endif()
endif()

set(SNAPX_IMAGE_EDITING_SOURCES
    include/snapx/presentation/imageeditingdocument.h
    include/snapx/presentation/imageeditingcanvas.h
    include/snapx/presentation/imageeditingwindow.h
    src/presentation/imageediting/imageeditingdocument.cpp
    src/presentation/imageediting/imageeditingexportcontroller.cpp
    src/presentation/imageediting/imageeditingexportcontroller.h
    src/presentation/imageediting/imageeditingsource.cpp
    src/presentation/imageediting/imageeditingcanvas.cpp
    src/presentation/imageediting/imageeditingwindow.cpp)

set(PROJECT_CXX_SOURCES
    src/presentation/services/imagecompressionwindow.cpp
    ${SNAPX_IMAGE_EDITING_SOURCES}
    ${SNOW_SELECTED_FILES_SOURCES}
    src/presentation/services/screenshotfilepinbatch.cpp
    src/presentation/capture/directcapturecontroller.cpp
    src/presentation/capture/directcapturenative.cpp
    src/presentation/capture/directcaptureworkflow.cpp
    src/presentation/capture/directcapturehistory.cpp
    src/presentation/capture/camerashuttersound.cpp
    src/app/applicationcontroller.cpp
    src/app/shelllaunchcoordinator.cpp
    src/app/mcp/screenshotmcpsession.cpp
    src/app/mcp/screenshotmcpserver.cpp
    src/app/mcp/mcpapplicationservice.cpp
    src/app/mcp/mcpdocumentservice.cpp
    src/app/mcp/mcpsourceresolver.cpp
    src/app/mcp/mcpjobregistry.cpp
    src/app/mcp/mcpmediaservice.cpp
    src/app/mcp/mcpruntimegraph.cpp
    src/app/mcp/mcppinnedstate.cpp
    src/app/applicationrestart.cpp
    src/app/main.cpp
    src/app/singleinstancecoordinator.cpp
    src/platform/physicalcursor.cpp
    src/platform/windows/windowchrome.cpp
    src/platform/windows/windowcursorrefresh.h
    src/platform/windows/scrollinput.cpp
    src/presentation/components/contentcardwidget.cpp
    src/presentation/components/maincontentheaderwidget.cpp
    src/presentation/components/sidebarwidget.cpp
    src/presentation/components/titlebarwidget.cpp
    src/presentation/mainwindow.cpp
    src/presentation/capture/screenshotcapturecoordinator.cpp
    src/presentation/capture/screenshotcapturedisplaymodelreconciler.cpp
    src/presentation/capture/screenshotcaptureruntimeadapter.cpp
    src/presentation/capture/screenshotcaptureworker.cpp
    src/presentation/capture/screenshotcapturepolicy.cpp
    src/presentation/capture/screenshotcaptureperfinstrumentation.cpp
    src/presentation/capture/screenshotcaptureworkflow.cpp
    src/presentation/capture/screenshotglobalmousedrag.cpp
    src/presentation/capture/adaptivescrollingcapturecadence.h
    src/presentation/capture/windowcaptureexclusion.h
    src/presentation/capture/windowinputtransparency.h
    src/presentation/capture/latestframemailbox.h
    src/presentation/capture/screenshotscrollingcapturecontroller.cpp
    src/presentation/capture/screenshotscrollingpipeline.cpp
    src/presentation/capture/screenshotscrollingnativesource.cpp
    src/presentation/capture/screenshotscrollingthumbnailwidget.cpp
    src/presentation/capture/scrollinghoverpreview.h
    src/presentation/services/screenshotcanvascolorsampler.cpp
    src/presentation/services/screenshotcanvascolorsamplerwindow.cpp
    src/presentation/services/screenshotcolorpickercontroller.cpp
    src/presentation/services/screenshotclipboardservice.cpp
    src/presentation/services/screenshotcolorpickerwindow.cpp
    src/presentation/services/screenshotcontroller.cpp
    src/presentation/services/screenshotshortcutexitconfirmation.cpp
    include/snapx/presentation/screenshotexportcoordinator.h
    src/presentation/services/screenshotmessageservice.cpp
    src/presentation/services/screenshothistoryservice.cpp
    src/presentation/services/screenshotdisplayconfigurationobserver.cpp
    src/presentation/services/screenshotexportservice.cpp
    src/presentation/services/screenshotmanualsave.cpp
    src/presentation/services/screenshotexportartifact.cpp
    src/presentation/services/screenshotexportpinnedsource.cpp
    src/presentation/ocr/screenshotrecognitionimage.cpp
    src/presentation/services/screenshotexportscrollingsource.cpp
    src/presentation/services/screenshotimagefileservice.cpp
    src/presentation/services/screenshotdocumentexport.cpp
    src/presentation/ocr/screenshotrecognizeddocument.cpp
    src/presentation/services/screenshotrecognitionfileexport.cpp
        src/presentation/services/screenshotpdfexport.cpp
    src/presentation/tools/screenshotfloatingtoolpalettenative.cpp
    src/presentation/tools/screenshotfloatingtoolpalettewindow.cpp
    src/presentation/core/screenshotcanvastoolstyles.cpp
    src/presentation/core/screenshotstylebinding.cpp
    src/presentation/core/screenshotintelligentselectionmodel.cpp
    src/presentation/core/screenshotinteractionstate.cpp
    src/presentation/core/screenshotsmartselectiontransition.cpp
    src/presentation/ocr/screenshotocrcontroller.cpp
    src/presentation/ocr/screenshottableconversioncontroller.cpp
    include/snapx/presentation/screenshottableconversioncontroller.h
    src/presentation/ocr/screenshotrecognitionsessioncontroller.cpp
    src/presentation/ocr/screenshotocrlayout.cpp
    src/presentation/ocr/screenshotrecognitionwindow.cpp
    src/presentation/ocr/screenshottabledocument.cpp
    src/presentation/ocr/screenshottableeditor.cpp
    src/presentation/ocr/screenshotocrtexttransform.cpp
    src/presentation/ocr/screenshotocrrecognitionservice.cpp
    src/presentation/ocr/screenshotocrassets.cpp
    src/presentation/ocr/screenshotqrcontroller.cpp
    include/snapx/presentation/screenshotqrcontroller.h
    src/presentation/ocr/screenshotqrrecognitionservice.cpp
    src/presentation/ocr/screenshotocrpresentation.cpp
    src/presentation/ocr/screenshotocrvisuals.cpp
    src/presentation/ocr/screenshotocrtexteditingsession.cpp
    src/presentation/pinned/screenshotpinnednativegeometrycontroller.cpp
    src/presentation/pinned/screenshotpinnednativegeometrycontroller.h
    src/presentation/pinned/screenshotpinnedclickthroughgeometry.cpp
    src/presentation/pinned/screenshotpinnedclickthroughgeometry.h
    src/presentation/pinned/screenshotpinnedcrop.cpp
    src/presentation/pinned/screenshotpinnedinteraction.cpp
    include/snapx/presentation/pinnedwindowselectioncontroller.h
    src/presentation/pinned/pinnedwindowselectioncontroller.cpp
    src/presentation/pinned/pinnedwindowselectioninteraction.cpp
    src/presentation/pinned/pinnedwindowselectiongeometry.cpp
    src/presentation/pinned/screenshotpinneddragexport.cpp
    ${SNOW_PINNED_PLATFORM_SOURCES}
    src/presentation/pinned/screenshotpinnededitcontroller.cpp
    include/snapx/presentation/globalcanvascontroller.h
    src/presentation/globalcanvas/globalcanvascontroller.cpp
    src/presentation/globalcanvas/globalcanvasplatform.cpp
    src/presentation/pinned/screenshotpinnedresizegeometry.cpp
    src/presentation/pinned/screenshotpinnedrestoregeometry.cpp
    src/presentation/pinned/screenshotpinnedhidetotopcontroller.cpp
    src/presentation/pinned/screenshotpinnedlive.cpp
    src/presentation/pinned/screenshotpinnedwindow.cpp
    src/presentation/pinned/screenshotpinnedbatchsave.cpp
    src/presentation/pinned/screenshotpintoperfinstrumentation.cpp
    src/presentation/services/screenshotpresentationservices.cpp
    src/presentation/services/screenshotpresentationframescheduler.cpp
    src/presentation/services/windowgroupswitchercontroller.cpp
    src/presentation/components/windowgroupswitcherpopup.cpp
    src/presentation/services/pinnedwindowgroupmanager.cpp
    ${SNOW_PINNED_STACKING_SOURCES}
    src/presentation/services/screenshotsourceimagecomposer.cpp
    src/presentation/services/systemtraycontroller.cpp
    src/presentation/selection/screenshotselectioneditworkflow.cpp
    src/presentation/selection/screenshotselectionexportuiservices.cpp
    src/presentation/selection/screenshotselectiongeometry.cpp
    src/presentation/selection/screenshotselectionmodel.cpp
    src/presentation/selection/screenshotselectionparams.cpp
    src/presentation/selection/screenshotselectionresizemodalcontent.cpp
    src/presentation/selection/screenshotselectionresizeworkflow.cpp
    src/presentation/services/imageexporteditor.cpp
    src/presentation/services/screenshotsaveasfiledialog.cpp
    src/presentation/services/screenshotsavefooter.h
    src/presentation/services/screenshotsavefooter.cpp
    src/presentation/services/screenshotsaveresult.h
    src/presentation/services/screenshotsaveresult.cpp
    src/presentation/services/screenshotsaveexportpipeline.cpp
    include/snapx/presentation/screenshotsavepreviewcanvas.h
    src/presentation/services/screenshotsavepreviewcanvas.cpp
    src/presentation/selection/screenshotselectionsettingsstore.cpp
    src/presentation/selection/screenshotselectiontoolbarwidget.cpp
    src/presentation/selection/screenshotselectiontoolbarwidgets.cpp
    src/presentation/overlay/screenshotoverlaycanvaspresenter.cpp
    src/presentation/overlay/screenshotoverlaycanvaswidget.cpp
    src/presentation/overlay/screenshotoverlaycanvaswidget.h
    src/presentation/ocr/screenshotocrtextlayout.cpp
    src/presentation/overlay/screenshotcanvasrenderer.cpp
    src/presentation/overlay/screenshotoverlaycoordinator.cpp
    src/presentation/overlay/screenshotoverlayinteractionadapter.cpp
    src/presentation/overlay/screenshotoverlayinputhandler.cpp
    src/presentation/overlay/screenshotoverlayshortcutcontroller.cpp
    src/presentation/overlay/screenshotoverlaypool.cpp
    src/presentation/overlay/screenshotoverlayuihost.cpp
    src/presentation/overlay/screenshotoverlayframepresenter.cpp
    src/presentation/overlay/screenshotoverlayframepresenter.h
    src/presentation/overlay/screenshotoverlaywindow.cpp
    src/presentation/selector/screenshotselectorserviceclient.cpp
    src/presentation/selector/screenshotselectorcoordinator.cpp
    src/presentation/selector/screenshotselectorworkflow.cpp
    src/presentation/toolbar/screenshottoolbarpresenter.cpp
    src/presentation/toolbar/screenshottoolbarpresentationstatefactory.cpp
    src/presentation/tools/screenshotautofiltercontroller.cpp
    include/snapx/presentation/screenshotautofiltercontroller.h
    src/presentation/tools/screenshottoolcommandworkflow.cpp
    src/presentation/tools/screenshottoolbarmainpanel.cpp
    src/presentation/tools/screenshottoolpalettebuttons.cpp
    src/presentation/tools/screenshottoolpalettestylecontrols.cpp
    src/presentation/tools/screenshottoolpalettestylecomponents.cpp
    src/presentation/tools/screenshottoolpalettestylemodel.cpp
    src/presentation/tools/screenshottoolpalettestylepresets.cpp
    src/presentation/tools/screenshottoolpalette.cpp
    src/presentation/recording/recordingaudiogainpopover.cpp
    src/presentation/recording/recordingaudiogainpopover.h
    src/presentation/tools/screenshottoolpalettehost.cpp
    src/presentation/toolbar/floatingtoolbarcontroller.cpp
    src/presentation/toolbar/screenshottoolbarwindow.cpp
    src/presentation/recording/screenrecordingareawindow.cpp
    src/presentation/recording/recordingtrimtoolbar.cpp
    src/presentation/recording/recordingtrimsession.cpp
    src/presentation/recording/recordingrenderdialog.cpp
    src/presentation/recording/recordingrenderdialog.h
    src/presentation/recording/recordingrenderjob.cpp
    src/presentation/recording/recordingrenderjob.h
    src/presentation/recording/screenrecordingcontroller.cpp
    src/presentation/recording/recordingcolorsampler.cpp
    src/presentation/recording/recordingcolorsampler.h
    src/presentation/recording/screenrecordingfolder.cpp
    src/presentation/recording/recordingcountdownoverlay.cpp
    src/presentation/recording/recordingcountdownoverlay.h
        src/presentation/recording/recordingeffectpreview.cpp
        src/presentation/recording/recordingeffectpreview.h
        src/presentation/recording/recordingeffectstyle.h
    src/presentation/recording/screenrecordingshortcutcontroller.cpp
    src/presentation/recording/screenrecordinggeometry.cpp
    src/presentation/recording/screenrecordingtoolbarwindow.cpp
    src/presentation/core/screenshotgeometry.cpp
    src/presentation/ocr/screenshotimageconversioncontroller.cpp
    src/presentation/ocr/screenshotimageconversionview.cpp
    src/presentation/ocr/screenshotoriginalimagepreviewwindow.cpp
    src/presentation/overlay/screenshotimagerendering.cpp
    src/presentation/overlay/screenshotselectionshadowrenderer.cpp
    src/presentation/pinned/screenshotpinnedaccessibility.cpp
    src/presentation/pinned/screenshotpinneddecorationrenderer.cpp
    src/presentation/pinned/screenshotpinnedtextannotation.cpp
    src/presentation/pinned/screenshotquicktextannotationtoolbar.cpp
    src/presentation/pinned/screenshottextannotation.cpp
    src/presentation/pinned/screenshottextannotationrenderer.cpp
    src/presentation/pinned/livewindowsource.cpp
    src/presentation/recording/recordingregiondraghandle.cpp
    src/presentation/recording/recordingregioninputrouter.cpp
    src/presentation/recording/recordingwebcamcontrol.cpp
    src/presentation/services/historypinplacement.cpp
    src/presentation/services/screenshotclipboardformularenderer.cpp
    src/presentation/services/screenshotexporttasks.cpp
    src/presentation/ocr/screenshottextannotationgeometry.cpp
    src/presentation/components/screenshottranslationsettingsdialog.cpp
    src/presentation/services/screenshotpinnedrecognition.cpp
    src/presentation/services/screenshotpinnedimagerecord.cpp
    src/presentation/services/screenshotselectionpin.cpp
    src/diagnostics/ffmpegdiagnostics.cpp
    include/snapx/presentation/livewindowsource.h
    include/snapx/presentation/screenshotimageconversioncontroller.h
    include/snapx/presentation/screenshotimageconversionview.h
    include/snapx/presentation/screenshotoriginalimagepreviewwindow.h
    include/snapx/presentation/screenshotquicktextannotationtoolbar.h
)
if(WIN32)
    list(APPEND PROJECT_CXX_SOURCES
        src/platform/windows/captureexclusioncomposition.cpp
        src/platform/windows/monitorgeometry.cpp
        src/platform/windows/livewindownative.cpp
        src/platform/windows/livewindowpresentation.cpp)
endif()
if(APPLE)
    list(APPEND PROJECT_CXX_SOURCES
        src/platform/macos/screenshotsessionfocus.mm
        src/platform/macos/applicationactivation.mm
        src/platform/macos/systemtraymenu.mm
        src/platform/macos/windowcaptureexclusion.mm)
    list(APPEND PROJECT_HEADERS include/snapx/platform/macos/applicationactivation.h)
endif()

include(Simd)
snow_configure_avx2_sources(src/presentation/services/screenshotclipboarddibdecoder_avx2.cpp)

set(PROJECT_RCC_SOURCES)

set(PROJECT_SOURCES
    ${PROJECT_CXX_SOURCES}
    ${PROJECT_HEADERS}
    ${PROJECT_RCC_SOURCES}
    ${TS_FILES}
)

qt_add_executable(snapx
    MANUAL_FINALIZATION
    ${PROJECT_SOURCES}
)
set_target_properties(snapx PROPERTIES
    OUTPUT_NAME snapx
    WIN32_EXECUTABLE TRUE
)
if(MSVC)
    target_link_options(snapx PRIVATE "/ENTRY:mainCRTStartup")
endif()
target_include_directories(snapx PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${SNAPX_CAPTURE_CRATES_DIR}/crates/capture-c/include"
    "${SNAPX_CAPTURE_CRATES_DIR}/crates/recording-c/include"
    "${SNAPX_CAPTURE_CRATES_DIR}/crates/recording-effects-c/include"
    "${SNAPX_CAPTURE_CRATES_DIR}/crates/stitch-images-c/include"
    "${SNAPX_CAPTURE_CRATES_DIR}/crates/ui-selector-c/include"
    "${SNAPX_CAPTURE_CRATES_DIR}/crates/selected-text-c/include"
    "${SNAPX_CAPTURE_CRATES_DIR}/crates/language-detection-c/include"
    "${SNAPX_CAPTURE_CRATES_DIR}/crates/visual-region-detector-c/include"
    ${OpenCV_INCLUDE_DIRS}
)
snapx_link_macos_window_platform(snapx)
if(WIN32 AND SNAPX_DISTRIBUTION_CHANNEL STREQUAL "store")
    add_dependencies(snapx snapx_explorer_command)
endif()
if(SNAPX_BUILD_TESTS)
    target_compile_definitions(snapx PRIVATE SNAPX_MCP_TEST_FIXTURE=1)
    target_compile_definitions(snapx PRIVATE SNAPX_CONTROLLER_LIFETIME_TESTS=1)
    target_sources(snapx PRIVATE tests/screenshot_controller_lifetime_tests.cpp
        tests/screenshot_controller_clipboard_tests.cpp
        tests/mcp_application_lifecycle_tests.cpp
        tests/mcp_source_resolver_tests.cpp)
    snapx_import_offscreen_platform(snapx)
endif()

if(WIN32)
    set(SNAPX_PRODUCT_NAME "SnapX")
    set(SNAPX_EXECUTABLE_NAME snapx)
    configure_file(
        resources/windows-app-resource.rc.in
        "${CMAKE_CURRENT_BINARY_DIR}/generated/windows-app-resource.rc"
        @ONLY
    )
    target_sources(snapx PRIVATE
        resources/app-icon.ico
        "${CMAKE_CURRENT_BINARY_DIR}/generated/windows-app-resource.rc"
    )
endif()

target_compile_definitions(snapx PRIVATE
    SNAPX_API_BASE_URL=\"${SNAPX_API_BASE_URL}\"
)
if(WIN32)
    target_compile_definitions(snapx PRIVATE
        SNAPX_CAMERA_SHUTTER_AUDIO_SOURCE=\"${SNAPX_CAMERA_SHUTTER_AUDIO_SOURCE}\"
    )
endif()
include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/MicroTeX.cmake")
snapx_add_latex_renderer()
target_link_libraries(snapx PRIVATE
    snapx_crosshair_cursor
    snapx_latex_renderer
    snapx_settings
    snapx_settings_catalog
    snapx_settings_search
    snapx_main_window_skin
    snapx_storage
    snapx_translation
    snapx_shortcuts
    snapx_window_shortcuts
    snapx_clipboard_files
    snapx_cloud_upload
    snapx_airdrop
    snapx_print
    snapx_export_scheduling
    snapx_recording_effects_source
    snapx_file_manager
    snow_draw_engine_qt_canvas
    adqt_icon_core
    ant_design_icons_qt
    ant_design_qt
    Qt6::Widgets
    Qt6::Network
    snow_recording_effects_c
    snow_capture_c
    snow_stitch_images_c
    snow_ui_selector_c
    snow_selected_text_c
    snow_language_detection_c
    snow_visual_region_detector_c
    snapx_export_naming
    snapx_collage
    snapx_image_split
    snapx_animation_playback
    snapx_memory_optimization
    snapx_crash_bridge
    snapx_image_codec
    MINIZIP::minizip-ng
    Qt6::GuiPrivate
    Qt6::Concurrent
    ${OpenCV_LIBS}
)
include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/Updates.cmake")
if(WIN32)
    find_package(FFMPEG REQUIRED)
    target_link_libraries(snapx PRIVATE ole32 oleaut32 shell32 uuid ntdll winmm ${FFMPEG_LIBRARIES})
endif()
target_compile_definitions(snapx PRIVATE
    QT_MESSAGELOGCONTEXT
    SNOW_DIAGNOSTICS_VERSION="${SNAPX_VERSION}"
    SNOW_DIAGNOSTICS_REVISION="${SNOW_DIAGNOSTICS_REVISION}"
    SNOW_DIAGNOSTICS_BUILD="$<CONFIG>")
if(WIN32)
    add_custom_command(TARGET snapx POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${SNOW_CRASHPAD_HANDLER}"
            "$<TARGET_FILE_DIR:snapx>/crashpad_handler.exe")
    install(PROGRAMS "${SNOW_CRASHPAD_HANDLER}" DESTINATION bin)
endif()
if(MSVC)
    target_compile_options(snapx PRIVATE $<$<CONFIG:Release>:/Z7>)
    target_link_options(snapx PRIVATE $<$<CONFIG:Release>:/DEBUG:FULL>)
endif()

target_link_libraries(snapx PRIVATE snapx_system_notification_controller)
if(APPLE)
    target_link_libraries(snapx PRIVATE ${SNOW_SELECTED_FILES_LIBRARIES})
    target_link_libraries(snapx PRIVATE snapx_system_notifications)
    target_sources(snapx PRIVATE src/platform/macos/camerashuttersound.mm)
    target_link_libraries(snapx PRIVATE "-framework AVFoundation" "-framework Foundation" objc)
    qt_add_resources(snapx "snapx_shutter_audio"
        PREFIX "/snapx"
        BASE "resources"
        FILES "${SNAPX_CAMERA_SHUTTER_AUDIO_SOURCE}")
endif()

if(WIN32 AND EXISTS "${SNAPX_CAMERA_SHUTTER_AUDIO_SOURCE}")
    add_custom_command(TARGET snapx POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E make_directory
            "$<TARGET_FILE_DIR:snapx>/audios"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${SNAPX_CAMERA_SHUTTER_AUDIO_SOURCE}"
            "$<TARGET_FILE_DIR:snapx>/audios/camera_shutter.mp3"
        COMMENT "Staging the camera shutter audio"
        VERBATIM
    )
elseif(WIN32)
    message(WARNING
        "Camera shutter audio was not found: ${SNAPX_CAMERA_SHUTTER_AUDIO_SOURCE}")
endif()

if(EXISTS "${SNAPX_QR_MODELS_DIR}")
    add_custom_command(TARGET snapx POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E make_directory
            "$<TARGET_FILE_DIR:snapx>/assets/qrcode"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${SNAPX_QR_MODELS_DIR}/detect.prototxt"
            "${SNAPX_QR_MODELS_DIR}/detect.caffemodel"
            "${SNAPX_QR_MODELS_DIR}/sr.prototxt"
            "${SNAPX_QR_MODELS_DIR}/sr.caffemodel"
            "$<TARGET_FILE_DIR:snapx>/assets/qrcode"
        COMMENT "Staging WeChat QR models for snapx"
        VERBATIM
    )
endif()

if(WIN32 AND EXISTS "${SNAPX_OCR_ASSET_MANIFEST}")
    add_custom_command(TARGET snapx POST_BUILD
        COMMAND "${CMAKE_COMMAND}"
            "-DSNOW_OCR_ASSET_MANIFEST=${SNAPX_OCR_ASSET_MANIFEST}"
            "-DSNOW_OCR_ARTIFACTS_DIR=${_snow_ocr_artifacts_directory}"
            "-DSNOW_OCR_DESTINATION=$<TARGET_FILE_DIR:snapx>/assets/ocr"
            "-DSNOW_OCR_PLATFORM=${SNOW_WINDOWS_PLATFORM}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/../cmake/StageOcrAssets.cmake"
        COMMENT "Staging SnapX OCR assets for snapx"
        VERBATIM
    )
endif()

qt_add_resources(snapx "snapx_app_assets"
    PREFIX "/snapx/app-icons"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/resources"
    FILES
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/tray-default.png"
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/tray-light.png"
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/tray-dark.png"
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/tray-snapx-default.png"
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/tray-snapx-light.png"
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/tray-snapx-dark.png"
)
snapx_add_translations(snapx)

function(snapx_add_image_codec_smoke_test)
    add_executable(snow-shot-image-codec-backend-smoke-tests
        tests/image_codec_backend_smoke_tests.cpp
    )
    target_link_libraries(snow-shot-image-codec-backend-smoke-tests PRIVATE
        snapx_image_codec_backend
    )
    set_target_properties(snow-shot-image-codec-backend-smoke-tests PROPERTIES
        AUTOMOC OFF
        AUTORCC OFF
        AUTOUIC OFF
    )
endfunction()

if(SNAPX_BUILD_IMAGE_CODEC_SMOKE_TEST AND NOT SNAPX_BUILD_TESTS)
    snapx_add_image_codec_smoke_test()
    set_target_properties(snow-shot-image-codec-backend-smoke-tests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/verification-bin"
    )
endif()

set(SNAPX_RECOGNITION_IMAGE_RENDER_SOURCES
    src/presentation/ocr/screenshotrecognitionimage.cpp
    src/presentation/ocr/screenshotocrtextlayout.cpp
    src/presentation/ocr/screenshotocrpresentation.cpp
    src/presentation/overlay/screenshotselectionshadowrenderer.cpp)

include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/RuntimeTests.cmake")

if(SNAPX_BUILD_TESTS)
    # Private C ABI names keep these fixtures' mocks distinct from the real
    # exports in the Rust bundle used by unrelated transitive dependencies.
    function(snapx_alias_test_rust_ffi target)
        foreach(symbol IN LISTS ARGN)
            string(REGEX REPLACE "^snow_" "snow_test_" alias "${symbol}")
            target_compile_definitions(${target} PRIVATE "${symbol}=${alias}")
        endforeach()
    endfunction()

    add_test(NAME snow-shot-translation-catalog-tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/translation_catalog_tests.py")
    set_tests_properties(snow-shot-translation-catalog-tests PROPERTIES LABELS "unit")

    add_test(NAME snow-shot-recording-build-profiles-tests
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/test-recording-build-profiles.py")
    set_tests_properties(snow-shot-recording-build-profiles-tests PROPERTIES
        LABELS "unit" TIMEOUT 180)

    if(WIN32)
        add_test(NAME snow-shot-windows-architecture-tests
            COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/test-windows-architecture.py")
        set_tests_properties(snow-shot-windows-architecture-tests PROPERTIES
            LABELS "unit;windows" TIMEOUT 120)
        find_program(SNAPX_INSTALLER_TEST_POWERSHELL NAMES pwsh powershell REQUIRED)
        add_test(NAME snow-shot-msix-packaging-tests
            COMMAND "${SNAPX_INSTALLER_TEST_POWERSHELL}" -NoProfile -ExecutionPolicy Bypass
                -File "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/test-msix.ps1")
        set_tests_properties(snow-shot-msix-packaging-tests PROPERTIES
            LABELS "unit;windows" TIMEOUT 120)
        add_test(NAME snow-shot-installer-running-app-tests
            COMMAND "${SNAPX_INSTALLER_TEST_POWERSHELL}" -NoProfile -ExecutionPolicy Bypass
                -File "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/test-installer.ps1")
        set_tests_properties(snow-shot-installer-running-app-tests PROPERTIES
            LABELS "unit;windows" TIMEOUT 180)
        if(TARGET snow-shot-updater-binary)
            add_test(NAME snow-shot-installer-upgrade-tests
                COMMAND "${SNAPX_INSTALLER_TEST_POWERSHELL}" -NoProfile -ExecutionPolicy Bypass
                    -File "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/test-installer-upgrade.ps1"
                    -HelperPath "$<TARGET_FILE:snow-shot-updater-binary>"
                    -Architecture "${SNOW_WINDOWS_ARCHITECTURE}")
            set_tests_properties(snow-shot-installer-upgrade-tests PROPERTIES
                LABELS "unit;windows" TIMEOUT 180)
        endif()
        add_test(NAME snow-shot-installer-i18n-tests
            COMMAND "${SNAPX_INSTALLER_TEST_POWERSHELL}" -NoProfile -ExecutionPolicy Bypass
                -File "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/test-installer-i18n.ps1")
        set_tests_properties(snow-shot-installer-i18n-tests PROPERTIES
            LABELS "unit;windows" TIMEOUT 180)
        add_test(NAME snow-shot-package-compression-tests
            COMMAND "${SNAPX_INSTALLER_TEST_POWERSHELL}" -NoProfile -ExecutionPolicy Bypass
                -File "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/test-package-compression.ps1")
        set_tests_properties(snow-shot-package-compression-tests PROPERTIES
            LABELS "unit;windows" TIMEOUT 60)
        add_test(NAME snow-shot-codec-profile-tests
            COMMAND "${SNAPX_INSTALLER_TEST_POWERSHELL}" -NoProfile -ExecutionPolicy Bypass
                -File "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/test-codec-profile.ps1")
        set_tests_properties(snow-shot-codec-profile-tests PROPERTIES
            LABELS "unit;windows" TIMEOUT 60)
    endif()
    if(DEFINED CMAKE_RUNTIME_OUTPUT_DIRECTORY)
        set(_SNAPX_RUNTIME_OUTPUT_DIRECTORY_WAS_DEFINED TRUE)
        set(
            _SNAPX_SAVED_RUNTIME_OUTPUT_DIRECTORY
            "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}"
        )
    else()
        set(_SNAPX_RUNTIME_OUTPUT_DIRECTORY_WAS_DEFINED FALSE)
    endif()
    set(
        CMAKE_RUNTIME_OUTPUT_DIRECTORY
        "${CMAKE_CURRENT_BINARY_DIR}/test-bin"
    )

    enable_testing()

    add_executable(snow-shot-recognition-image-tests tests/screenshot_recognition_image_tests.cpp
        ${SNAPX_RECOGNITION_IMAGE_RENDER_SOURCES})
    target_include_directories(snow-shot-recognition-image-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(snow-shot-recognition-image-tests PRIVATE adqt::widgets Qt6::Gui snow_canvas_image)
    snapx_import_offscreen_platform(snow-shot-recognition-image-tests)
    qt_import_plugins(snow-shot-recognition-image-tests
        NO_DEFAULT INCLUDE Qt6::QOffscreenIntegrationPlugin)
    add_test(NAME snow-shot-recognition-image-tests
        COMMAND snow-shot-recognition-image-tests -platform offscreen)
    set_tests_properties(snow-shot-recognition-image-tests PROPERTIES LABELS "unit" TIMEOUT 60)

    if(WIN32 OR APPLE)
        if(APPLE)
            set(_snow_shot_shortcut_platform_label macos)
        else()
            set(_snow_shot_shortcut_platform_label windows)
        endif()
        add_executable(snow-shot-global-shortcut-manager-tests
            tests/global_shortcut_manager_tests.cpp
            ${SNAPX_GLOBAL_SHORTCUT_SOURCES})
        target_link_libraries(snow-shot-global-shortcut-manager-tests PRIVATE
            snapx_global_mouse Qt6::Widgets)
        add_test(NAME snow-shot-global-shortcut-manager-tests
            COMMAND snow-shot-global-shortcut-manager-tests)

        set_tests_properties(snow-shot-global-shortcut-manager-tests PROPERTIES
            LABELS "unit;${_snow_shot_shortcut_platform_label}" TIMEOUT 60)
        add_test(NAME snow-shot-global-shortcut-native-smoke-tests
            COMMAND snow-shot-global-shortcut-manager-tests --native-registration-smoke)
        set_tests_properties(snow-shot-global-shortcut-native-smoke-tests PROPERTIES
            LABELS "interactive;${_snow_shot_shortcut_platform_label}" TIMEOUT 60)
        if(WIN32)
            add_test(NAME snow-shot-fullscreen-game-native-smoke-tests
                COMMAND snow-shot-global-shortcut-manager-tests --native-fullscreen-game-smoke)
            set_tests_properties(snow-shot-fullscreen-game-native-smoke-tests PROPERTIES
                LABELS "interactive;windows" TIMEOUT 30)
        endif()
        if(APPLE)
            target_link_libraries(snow-shot-global-shortcut-manager-tests PRIVATE
                "${SNAPX_CARBON_FRAMEWORK}"
                "${SNAPX_APPKIT_FRAMEWORK}"
                "${SNAPX_CORE_GRAPHICS_FRAMEWORK}")
        endif()
        unset(_snow_shot_shortcut_platform_label)
    endif()

    add_executable(snow-shot-game-window-classification-tests
        tests/game_window_classification_tests.cpp src/platform/gamewindowclassification.cpp)
    target_include_directories(snow-shot-game-window-classification-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(snow-shot-game-window-classification-tests PRIVATE Qt6::Core)
    add_test(NAME snow-shot-game-window-classification-tests
        COMMAND snow-shot-game-window-classification-tests)
    set_tests_properties(snow-shot-game-window-classification-tests PROPERTIES LABELS unit)

    add_executable(snow-shot-global-mouse-tests tests/global_mouse_tests.cpp
        ${SNAPX_GLOBAL_SHORTCUT_SOURCES}
        src/presentation/capture/screenshotglobalmousedrag.cpp)
    target_link_libraries(snow-shot-global-mouse-tests PRIVATE snapx_global_mouse Qt6::Widgets)
    if(APPLE)
        target_link_libraries(snow-shot-global-mouse-tests PRIVATE
            "${SNAPX_CARBON_FRAMEWORK}"
            "${SNAPX_APPKIT_FRAMEWORK}"
            "${SNAPX_CORE_GRAPHICS_FRAMEWORK}")
    endif()
    add_test(NAME snow-shot-global-mouse-tests COMMAND snow-shot-global-mouse-tests)
    add_test(NAME snow-shot-global-mouse-storage-tests
        COMMAND snow-shot-application-storage-tests --global-mouse-only)
    add_test(NAME snow-shot-fullscreen-filter-storage-tests
        COMMAND snow-shot-application-storage-tests --fullscreen-filter-only)
    set_tests_properties(snow-shot-fullscreen-filter-storage-tests PROPERTIES LABELS unit)
    add_test(NAME snow-shot-global-mouse-settings-runtime-tests
        COMMAND snow-shot-settings-runtime-session-tests --global-mouse-only)
    set_tests_properties(snow-shot-global-mouse-storage-tests
        snow-shot-global-mouse-settings-runtime-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    set_tests_properties(snow-shot-global-mouse-tests PROPERTIES
        LABELS "unit" TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    snapx_import_offscreen_platform(snow-shot-global-mouse-tests)
    if(WIN32)
        target_sources(snow-shot-global-mouse-tests PRIVATE tests/global_mouse_native_input_tests.cpp)
        add_test(NAME snow-shot-global-mouse-native-smoke-tests
            COMMAND snow-shot-global-mouse-tests --native-hook-smoke)
        set_tests_properties(snow-shot-global-mouse-native-smoke-tests PROPERTIES
            LABELS "interactive;windows" TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=windows")
    elseif(APPLE)
        add_executable(snow-shot-macos-global-mouse-tests tests/macos_global_mouse_tests.mm)
        target_link_libraries(snow-shot-macos-global-mouse-tests PRIVATE snapx_global_mouse Qt6::Widgets)
        add_test(NAME snow-shot-macos-global-mouse-tests COMMAND snow-shot-macos-global-mouse-tests)
        set_tests_properties(snow-shot-macos-global-mouse-tests PROPERTIES
            LABELS "unit;macos" TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
        add_test(NAME snow-shot-global-mouse-native-smoke-tests
            COMMAND snow-shot-macos-global-mouse-tests --native-hook-smoke)
        set_tests_properties(snow-shot-global-mouse-native-smoke-tests PROPERTIES
            LABELS "interactive;macos" TIMEOUT 30 SKIP_RETURN_CODE 77 ENVIRONMENT "QT_QPA_PLATFORM=cocoa")
    endif()

    add_executable(snow-shot-diagnostics-tests tests/diagnostics_tests.cpp)
    target_link_libraries(snow-shot-diagnostics-tests PRIVATE snapx_diagnostics)
    add_test(NAME snow-shot-diagnostics-tests COMMAND snow-shot-diagnostics-tests)
    set_tests_properties(snow-shot-diagnostics-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_executable(snow-shot-diagnostics-export-tests tests/diagnostics_export_tests.cpp)
    target_link_libraries(snow-shot-diagnostics-export-tests PRIVATE
        snapx_diagnostics MINIZIP::minizip-ng)
    add_test(NAME snow-shot-diagnostics-export-tests COMMAND snow-shot-diagnostics-export-tests)
    set_tests_properties(snow-shot-diagnostics-export-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    if(WIN32)
        set_tests_properties(snow-shot-diagnostics-export-tests PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()
    if(WIN32)
        set_tests_properties(snow-shot-diagnostics-tests PROPERTIES
            ENVIRONMENT "PATH=$<TARGET_FILE_DIR:Qt6::Core>\;$ENV{PATH}")
    endif()
    snapx_add_diagnostics_crash_tests()

    snapx_offscreen_qpa_environment(_SNAPX_OFFSCREEN_QPA_ENVIRONMENT)

    # Test binaries must report failures as stderr output plus a non-zero
    # exit code instead of blocking on modal dialogs.
    snow_link_test_cli_guard(qt)

    # The image-codec backend smoke test is Qt-free; give it the Qt-free
    # dialog guard so the guard does not add a Qt runtime dependency.
    set_property(DIRECTORY PROPERTY LINK_LIBRARIES snow_test_cli_guard_native)

    snapx_add_image_codec_smoke_test()
    set_property(DIRECTORY PROPERTY LINK_LIBRARIES snow_test_cli_guard_qt)

    add_executable(snow-shot-qt-graphicsview-rendering-tests tests/qt_graphicsview_rendering_tests.cpp)
    target_link_libraries(snow-shot-qt-graphicsview-rendering-tests PRIVATE Qt6::Widgets)
    snapx_import_offscreen_platform(snow-shot-qt-graphicsview-rendering-tests)
    snow_apply_strict_warnings(snow-shot-qt-graphicsview-rendering-tests)
    snow_apply_release_options(snow-shot-qt-graphicsview-rendering-tests POLICY size)
    add_test(NAME snow-shot-qt-graphicsview-rendering-tests
        COMMAND snow-shot-qt-graphicsview-rendering-tests -platform offscreen)
    set_tests_properties(snow-shot-qt-graphicsview-rendering-tests PROPERTIES
        LABELS unit TIMEOUT 30 ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")

    add_test(NAME snow-shot-image-codec-backend-smoke-tests
             COMMAND snow-shot-image-codec-backend-smoke-tests)

    add_test(NAME snow-shot-arm64-stack-cookie-image-tests
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/test-arm64-stack-cookie.py")
    set_tests_properties(snow-shot-arm64-stack-cookie-image-tests PROPERTIES
        LABELS unit TIMEOUT 30)

    if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "MSVC" AND
       SNOW_WINDOWS_ARCHITECTURE STREQUAL "arm64")
        add_executable(snow-shot-arm64-stack-cookie-tests tests/arm64_stack_cookie_tests.cpp)
        target_link_libraries(snow-shot-arm64-stack-cookie-tests PRIVATE Qt6::Core)
        snow_apply_strict_warnings(snow-shot-arm64-stack-cookie-tests)
        snow_apply_release_options(snow-shot-arm64-stack-cookie-tests POLICY size)
        add_test(NAME snow-shot-arm64-stack-cookie-tests COMMAND snow-shot-arm64-stack-cookie-tests)
        set_tests_properties(snow-shot-arm64-stack-cookie-tests PROPERTIES
            LABELS "unit;windows" TIMEOUT 30
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()

    if(WIN32)
        add_executable(snow-shot-storage-directory-change-tests tests/storage_directory_change_tests.cpp)
        target_link_libraries(snow-shot-storage-directory-change-tests PRIVATE snapx_storage Qt6::Core)
        add_test(NAME snow-shot-storage-directory-change-tests COMMAND snow-shot-storage-directory-change-tests)
        add_test(NAME snow-shot-pinned-stacking-migration-tests
            COMMAND snow-shot-storage-directory-change-tests --stacking-only)
        set_tests_properties(snow-shot-pinned-stacking-migration-tests PROPERTIES
            LABELS "unit;windows" TIMEOUT 90
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
        set_tests_properties(snow-shot-storage-directory-change-tests PROPERTIES LABELS "unit;windows" TIMEOUT 90
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

        add_executable(snow-shot-storage-directory-crash-capture-tests
            tests/storage_directory_crash_capture_tests.cpp)
        target_link_libraries(snow-shot-storage-directory-crash-capture-tests PRIVATE
            snapx_storage Qt6::Core)
        target_compile_definitions(snow-shot-storage-directory-crash-capture-tests PRIVATE
            SNOW_TEST_CRASHPAD_HANDLER="${SNOW_CRASHPAD_HANDLER}")
        add_test(NAME snow-shot-storage-directory-crash-capture-tests
            COMMAND snow-shot-storage-directory-crash-capture-tests)
        set_tests_properties(snow-shot-storage-directory-crash-capture-tests PROPERTIES
            LABELS "unit;windows;crash" TIMEOUT 120)
    endif()
    add_executable(snow-shot-application-storage-tests
        tests/application_storage_tests.cpp
    )
    target_link_libraries(snow-shot-application-storage-tests PRIVATE snapx_storage Qt6::Core)
    add_test(NAME snow-shot-storage-checkpoint-tests
        COMMAND snow-shot-application-storage-tests --checkpoint-only)
    set_tests_properties(snow-shot-storage-checkpoint-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-isolated-storage-initialization-tests
        COMMAND snow-shot-application-storage-tests --isolated-initialization-only)
    set_tests_properties(snow-shot-isolated-storage-initialization-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-portable-system-integration-tests
        COMMAND snow-shot-application-storage-tests --portable-system-integration-only)
    set_tests_properties(snow-shot-portable-system-integration-tests PROPERTIES LABELS "unit"
        TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-tray-theme-icon-storage-tests
        COMMAND snow-shot-application-storage-tests --tray-theme-icons-only)
    set_tests_properties(snow-shot-tray-theme-icon-storage-tests PROPERTIES LABELS "unit" TIMEOUT 30)
    add_test(NAME snow-shot-tray-click-storage-tests
        COMMAND snow-shot-application-storage-tests --tray-click-settings-only)
    set_tests_properties(snow-shot-tray-click-storage-tests PROPERTIES LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-local-shortcut-migration-tests
        COMMAND snow-shot-application-storage-tests --local-shortcut-migration-only)
    set_tests_properties(snow-shot-local-shortcut-migration-tests PROPERTIES LABELS "unit"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-update-settings-tests
        COMMAND snow-shot-application-storage-tests --update-settings-only)
    set_tests_properties(snow-shot-update-settings-tests PROPERTIES LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    if(APPLE)
        add_test(NAME snow-shot-storage-startup-directory-tests
            COMMAND snow-shot-application-storage-tests --directory-resolution-only)
        set_tests_properties(snow-shot-storage-startup-directory-tests PROPERTIES
            LABELS "unit;macos" TIMEOUT 30)
    endif()
    add_test(NAME snow-shot-selection-aspect-ratio-settings-tests
        COMMAND snow-shot-application-storage-tests --selection-aspect-ratio-only)
    set_tests_properties(snow-shot-selection-aspect-ratio-settings-tests PROPERTIES LABELS "unit"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-selection-transition-animation-storage-tests
        COMMAND snow-shot-application-storage-tests --selection-transition-animation-only)
    set_tests_properties(snow-shot-selection-transition-animation-storage-tests PROPERTIES
        LABELS "unit"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-recording-post-processing-settings-tests
        COMMAND snow-shot-application-storage-tests --recording-post-processing-only)
    set_tests_properties(snow-shot-recording-post-processing-settings-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-scrolling-interval-settings-tests
        COMMAND snow-shot-application-storage-tests --scrolling-interval-only)
    set_tests_properties(snow-shot-scrolling-interval-settings-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-pin-to-screen-storage-tests
        COMMAND snow-shot-application-storage-tests --pin-shortcuts-only)
    set_tests_properties(snow-shot-pin-to-screen-storage-tests PROPERTIES LABELS "unit")
    add_test(NAME snow-shot-translation-confidence-storage-tests
        COMMAND snow-shot-application-storage-tests --translation-settings-only)
    set_tests_properties(snow-shot-translation-confidence-storage-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-shutter-sound-migration-tests
        COMMAND snow-shot-application-storage-tests --shutter-sound-only)
    set_tests_properties(snow-shot-shutter-sound-migration-tests PROPERTIES LABELS unit
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-application-storage-tests
        COMMAND snow-shot-application-storage-tests)
    add_test(NAME snow-shot-configuration-version-tests
        COMMAND snow-shot-application-storage-tests --schema-version-only)
    set_tests_properties(snow-shot-configuration-version-tests PROPERTIES LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-smart-selection-storage-tests
        COMMAND snow-shot-application-storage-tests --smart-selection-only)
    set_tests_properties(snow-shot-smart-selection-storage-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-screenshot-mouse-action-storage-tests
        COMMAND snow-shot-application-storage-tests --screenshot-mouse-actions-only)
    set_tests_properties(snow-shot-screenshot-mouse-action-storage-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-auto-save-execution-storage-tests
        COMMAND snow-shot-application-storage-tests --auto-save-after-execution-only)
    set_tests_properties(snow-shot-auto-save-execution-storage-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-storage-quit-lifetime-tests
        COMMAND snow-shot-application-storage-tests --quit-lifetime-only)
    set_tests_properties(snow-shot-storage-quit-lifetime-tests PROPERTIES
        ENVIRONMENT "QT_FATAL_WARNINGS=1")
    add_test(NAME snow-shot-draw-template-storage-tests
        COMMAND snow-shot-application-storage-tests --draw-template-only)
    add_test(NAME snow-shot-watermark-content-storage-tests
        COMMAND snow-shot-application-storage-tests --watermark-content-only)
    set_tests_properties(snow-shot-watermark-content-storage-tests PROPERTIES LABELS "unit" TIMEOUT 30)
    set_tests_properties(snow-shot-application-storage-tests
        snow-shot-storage-quit-lifetime-tests snow-shot-draw-template-storage-tests
        snow-shot-watermark-content-storage-tests PROPERTIES
        RUN_SERIAL TRUE
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-capture-history-repository-tests
        tests/capture_history_repository_tests.cpp
    )

    add_executable(snow-shot-file-location-repository-tests tests/file_location_repository_tests.cpp)
    target_link_libraries(snow-shot-file-location-repository-tests PRIVATE snapx_storage Qt6::Gui)
    add_test(NAME snow-shot-file-location-repository-tests COMMAND snow-shot-file-location-repository-tests)
    set_tests_properties(snow-shot-file-location-repository-tests PROPERTIES LABELS unit
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    target_link_libraries(snow-shot-capture-history-repository-tests PRIVATE
        snapx_storage
        Qt6::Core
        Qt6::Gui
    )
    add_test(NAME snow-shot-capture-history-repository-tests
             COMMAND snow-shot-capture-history-repository-tests)
    add_test(NAME snow-shot-capture-history-revision-tests
             COMMAND snow-shot-capture-history-repository-tests --revision-only)
    set_tests_properties(snow-shot-capture-history-repository-tests
        snow-shot-capture-history-revision-tests PROPERTIES
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-pinned-window-repository-tests
        tests/pinned_window_repository_tests.cpp
    )
    target_link_libraries(snow-shot-pinned-window-repository-tests PRIVATE
        snapx_storage
        Qt6::Core
        Qt6::Gui
    )
    add_test(NAME snow-shot-pinned-window-repository-tests
             COMMAND snow-shot-pinned-window-repository-tests)
    add_test(NAME snow-shot-editable-pin-storage-tests
             COMMAND snow-shot-pinned-window-repository-tests --editable-pin-only)
    set_tests_properties(snow-shot-editable-pin-storage-tests PROPERTIES LABELS "unit" TIMEOUT 30)
    add_test(NAME snow-shot-pinned-image-path-tests
             COMMAND snow-shot-pinned-window-repository-tests --image-path-only)
    set_tests_properties(snow-shot-pinned-image-path-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-pinned-text-style-storage-tests
        COMMAND snow-shot-pinned-window-repository-tests --text-style-only)
    add_test(NAME snow-shot-pinned-window-visibility-storage-tests
             COMMAND snow-shot-pinned-window-repository-tests --visibility-only)
    add_test(NAME snow-shot-pinned-text-type-storage-tests
        COMMAND snow-shot-pinned-window-repository-tests --text-type-only)
    add_test(NAME snow-shot-pinned-transparent-layer-storage-tests
        COMMAND snow-shot-pinned-window-repository-tests --transparent-layer-only)
    set_tests_properties(snow-shot-pinned-transparent-layer-storage-tests PROPERTIES
        LABELS "unit" SNOW_TEST_CROSS_PLATFORM TRUE TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-pinned-text-type-storage-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-pinned-window-visibility-storage-tests PROPERTIES
        LABELS "unit" TIMEOUT 60)
    set_tests_properties(snow-shot-pinned-window-repository-tests PROPERTIES
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-storage-usage-tracker-tests
        tests/storage_usage_tracker_tests.cpp
    )
    target_link_libraries(snow-shot-storage-usage-tracker-tests PRIVATE
        snapx_storage
        Qt6::Core
    )
    add_test(NAME snow-shot-storage-usage-tracker-tests
             COMMAND snow-shot-storage-usage-tracker-tests)
    set_tests_properties(snow-shot-storage-usage-tracker-tests PROPERTIES
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-form-fields-tests tests/form_fields_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)
    target_link_libraries(snow-shot-form-fields-tests PRIVATE snapx_settings)
    snapx_import_offscreen_platform(snow-shot-form-fields-tests)
    add_test(NAME snow-shot-form-fields-tests COMMAND snow-shot-form-fields-tests)
    set_tests_properties(snow-shot-form-fields-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-text-translation-settings-tests tests/text_translation_settings_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)
    target_link_libraries(snow-shot-text-translation-settings-tests PRIVATE snapx_settings ant_design_qt Qt6::Widgets Qt6::Network)
    snapx_add_translations(snow-shot-text-translation-settings-tests)
    snapx_import_offscreen_platform(snow-shot-text-translation-settings-tests)
    add_test(NAME snow-shot-text-translation-settings-tests COMMAND snow-shot-text-translation-settings-tests -platform offscreen)
    set_tests_properties(snow-shot-text-translation-settings-tests PROPERTIES LABELS "unit" TIMEOUT 60)

    add_executable(snow-shot-text-translation-tests tests/text_translation_tests.cpp)
    target_link_libraries(snow-shot-text-translation-tests PRIVATE snapx_translation)
    add_test(NAME snow-shot-text-translation-tests COMMAND snow-shot-text-translation-tests)
    set_tests_properties(snow-shot-text-translation-tests PROPERTIES LABELS "unit" TIMEOUT 60)

    add_executable(snow-shot-custom-ai-models-tests tests/custom_ai_models_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)
    target_link_libraries(snow-shot-custom-ai-models-tests PRIVATE snapx_settings ant_design_qt Qt6::Widgets Qt6::Network)
    snapx_add_translations(snow-shot-custom-ai-models-tests)
    snapx_import_offscreen_platform(snow-shot-custom-ai-models-tests)
    add_test(NAME snow-shot-custom-ai-models-tests COMMAND snow-shot-custom-ai-models-tests -platform offscreen)
    set_tests_properties(snow-shot-custom-ai-models-tests PROPERTIES TIMEOUT 60)

    add_executable(snow-shot-mcp-settings-widget-tests
        tests/mcp_settings_widget_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp
    )
    target_link_libraries(snow-shot-mcp-settings-widget-tests PRIVATE snapx_settings)
    add_test(NAME snow-shot-mcp-settings-widget-tests COMMAND snow-shot-mcp-settings-widget-tests)
    set_tests_properties(snow-shot-mcp-settings-widget-tests PROPERTIES
        LABELS "unit"
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    snapx_import_offscreen_platform(snow-shot-mcp-settings-widget-tests)

    add_executable(snow-shot-storage-status-widget-tests
        tests/storage_status_widget_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp
    )
    target_include_directories(snow-shot-storage-status-widget-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-storage-status-widget-tests PRIVATE snapx_image_codec
        snapx_settings
        ant_design_qt
        Qt6::Widgets
    )
    add_test(
        NAME snow-shot-storage-status-widget-tests
        COMMAND snow-shot-storage-status-widget-tests
    )
    if(WIN32)
        set_tests_properties(snow-shot-storage-status-widget-tests PROPERTIES
            ENVIRONMENT
                "QT_QPA_PLATFORM=windows;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QWindowsIntegrationPlugin>"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    else()
        set_tests_properties(snow-shot-storage-status-widget-tests PROPERTIES
            ENVIRONMENT
                "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    endif()

    snapx_import_offscreen_platform(snow-shot-storage-status-widget-tests)
    add_test(NAME snow-shot-storage-status-usage-tests
        COMMAND snow-shot-storage-status-widget-tests --storage-status-only -platform offscreen)
    set_tests_properties(snow-shot-storage-status-usage-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-log-export-settings-tests
        COMMAND snow-shot-storage-status-widget-tests --log-export-only -platform offscreen)
    set_tests_properties(snow-shot-log-export-settings-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-annotation-toolbar-editor-tests
        COMMAND snow-shot-storage-status-widget-tests --toolbar-editor-only -platform offscreen)
    set_tests_properties(snow-shot-annotation-toolbar-editor-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-storage-directory-widget-tests
        COMMAND snow-shot-storage-status-widget-tests --storage-directory-only -platform offscreen)
    set_tests_properties(snow-shot-storage-directory-widget-tests PROPERTIES
        LABELS "unit"
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-configuration-transfer-widget-tests
        tests/configuration_transfer_widget_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp
    )
    target_include_directories(snow-shot-configuration-transfer-widget-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-configuration-transfer-widget-tests PRIVATE
        snapx_image_codec
        snapx_settings
        snapx_settings_catalog
        snapx_storage
        ant_design_qt
        Qt6::Widgets
    )
    add_test(
        NAME snow-shot-configuration-transfer-widget-tests
        COMMAND snow-shot-configuration-transfer-widget-tests
    )
    if(WIN32)
        set_tests_properties(snow-shot-configuration-transfer-widget-tests PROPERTIES
            ENVIRONMENT
                "QT_QPA_PLATFORM=windows;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QWindowsIntegrationPlugin>"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    else()
        set_tests_properties(snow-shot-configuration-transfer-widget-tests PROPERTIES
            ENVIRONMENT
                "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    endif()

    add_executable(snow-shot-pinned-window-management-page-tests tests/pinned_window_management_page_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)
    target_link_libraries(snow-shot-pinned-window-management-page-tests PRIVATE snapx_settings Qt6::Widgets)
    snapx_add_translations(snow-shot-pinned-window-management-page-tests)
    snapx_import_offscreen_platform(snow-shot-pinned-window-management-page-tests)
    add_test(NAME snow-shot-pinned-window-management-page-tests COMMAND snow-shot-pinned-window-management-page-tests)
    add_test(NAME snow-shot-pinned-thumbnail-work-tests
        COMMAND snow-shot-pinned-window-management-page-tests --thumbnail-work-only)
    add_test(NAME snow-shot-history-thumbnail-source-tests
        COMMAND snow-shot-pinned-window-repository-tests --thumbnail-only)
    set_tests_properties(snow-shot-pinned-thumbnail-work-tests
        snow-shot-history-thumbnail-source-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-collage-pinned-selection-tests
        COMMAND snow-shot-pinned-window-management-page-tests --collage-only)
    set_tests_properties(snow-shot-collage-pinned-selection-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-pinned-window-management-page-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-screenshot-history-page-tests
        tests/screenshot_history_page_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp
    )
    target_include_directories(snow-shot-screenshot-history-page-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-screenshot-history-page-tests PRIVATE snapx_image_codec
        snapx_settings
        ant_design_qt
        Qt6::Widgets
    )
    add_test(
        NAME snow-shot-screenshot-history-page-tests
        COMMAND snow-shot-screenshot-history-page-tests
    )
    add_test(NAME snow-shot-screenshot-history-page-loading-tests
        COMMAND snow-shot-screenshot-history-page-tests --loading-only)
    add_test(NAME snow-shot-history-sticky-selection-tests
        COMMAND snow-shot-screenshot-history-page-tests --sticky-only)
    add_test(NAME snow-shot-pinned-sticky-selection-tests
        COMMAND snow-shot-pinned-window-management-page-tests --sticky-only)
    add_test(NAME snow-shot-history-page-size-tests
        COMMAND snow-shot-screenshot-history-page-tests --page-size-only -platform offscreen)
    set_tests_properties(snow-shot-history-sticky-selection-tests
        snow-shot-pinned-sticky-selection-tests snow-shot-history-page-size-tests PROPERTIES
        LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-history-entry-layout-tests
        COMMAND snow-shot-screenshot-history-page-tests --entry-layout-only -platform offscreen)
    set_tests_properties(snow-shot-screenshot-history-page-tests
        snow-shot-screenshot-history-page-loading-tests PROPERTIES
        ENVIRONMENT
            "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    set_tests_properties(snow-shot-history-entry-layout-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-screenshot-history-context-menu-tests
        COMMAND snow-shot-screenshot-history-page-tests --context-menu-only -platform offscreen)
    set_tests_properties(snow-shot-screenshot-history-context-menu-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    snapx_add_translations(snow-shot-screenshot-history-page-tests)
    snapx_import_offscreen_platform(snow-shot-screenshot-history-page-tests)

    add_executable(snow-shot-single-instance-coordinator-tests
        tests/single_instance_coordinator_tests.cpp
        include/snapx/app/singleinstancecoordinator.h
        src/app/singleinstancecoordinator.cpp
    )
    target_include_directories(snow-shot-single-instance-coordinator-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-single-instance-coordinator-tests PRIVATE
        snapx_distribution
        Qt6::Core
        Qt6::Network
    )
    add_test(NAME snow-shot-single-instance-coordinator-tests
             COMMAND snow-shot-single-instance-coordinator-tests)
    set_tests_properties(snow-shot-single-instance-coordinator-tests PROPERTIES
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_test(NAME snow-shot-storage-boundary-check
        COMMAND ${CMAKE_COMMAND}
            -DSNAPX_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/scripts/check_storage_boundary.cmake
    )
    add_test(NAME snow-shot-storage-boundary-policy-tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/storage_boundary_tests.py")
    set_tests_properties(snow-shot-storage-boundary-policy-tests PROPERTIES LABELS "unit" TIMEOUT 30)
    add_test(NAME snow-shot-test-runner-policy-tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/test-test-runner-policy.py")
    set_tests_properties(snow-shot-test-runner-policy-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-source-dependency-contract-tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/source_dependency_contract_tests.py")
    set_tests_properties(snow-shot-source-dependency-contract-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-mcp-capability-generation-tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/mcp_capability_generation_tests.py")
    set_tests_properties(snow-shot-mcp-capability-generation-tests PROPERTIES LABELS "unit" TIMEOUT 30)

    add_executable(snow-shot-screenshot-result-compositor-tests
        tests/screenshot_result_compositor_tests.cpp
        include/snapx/presentation/screenshotresultcompositor.h
        include/snapx/presentation/screenshotselectionshadowrenderer.h
        src/presentation/overlay/screenshotselectionshadowrenderer.cpp
    )
    target_include_directories(snow-shot-screenshot-result-compositor-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-screenshot-result-compositor-tests PRIVATE
        ant_design_qt
        snow_draw_engine_qt_canvas
        Qt6::Widgets
    )
    snapx_import_offscreen_platform(snow-shot-screenshot-result-compositor-tests)
    add_test(NAME snow-shot-screenshot-result-compositor-tests
             COMMAND snow-shot-screenshot-result-compositor-tests -platform offscreen)
    set_tests_properties(snow-shot-screenshot-result-compositor-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    add_test(NAME snow-shot-region-coverage-tests
        COMMAND snow-shot-screenshot-result-compositor-tests --region-coverage-only -platform offscreen)
    set_tests_properties(snow-shot-region-coverage-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-screenshot-export-service-tests
        tests/screenshot_export_service_tests.cpp
        include/snapx/presentation/screenshotclipboardservice.h
        include/snapx/presentation/screenshotdisplaysession.h
        include/snapx/presentation/screenshotexportservice.h
        include/snapx/presentation/screenshotgeometry.h
        include/snapx/presentation/screenshotresultcompositor.h
        include/snapx/presentation/screenshotselectionshadowrenderer.h
        include/snapx/presentation/screenshotselectionpin.h
        src/platform/windows/monitorgeometry.cpp
        src/presentation/core/screenshotgeometry.cpp
        src/presentation/overlay/screenshotselectionshadowrenderer.cpp
        src/presentation/services/screenshotclipboardservice.cpp
        src/presentation/services/screenshotexportservice.cpp
        src/presentation/services/screenshotselectionpin.cpp
    )
    target_compile_definitions(snow-shot-screenshot-export-service-tests PRIVATE NOMINMAX)
    target_include_directories(snow-shot-screenshot-export-service-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-screenshot-export-service-tests PRIVATE snapx_image_codec
        snapx_storage
        snapx_diagnostics
        ant_design_qt
        Qt6::Widgets
        snow_draw_engine_qt_canvas
    )
    if(WIN32)
        target_link_libraries(snow-shot-screenshot-export-service-tests PRIVATE user32)
    endif()
    add_test(NAME snow-shot-editable-pin-export-tests
        COMMAND snow-shot-screenshot-export-service-tests --editable-pin-only -platform offscreen)
    set_tests_properties(snow-shot-editable-pin-export-tests PROPERTIES
        LABELS unit SNOW_TEST_CROSS_PLATFORM TRUE TIMEOUT 30)
    add_test(NAME snow-shot-screenshot-export-service-tests
             COMMAND snow-shot-screenshot-export-service-tests)
    add_test(NAME snow-shot-fractional-dpi-export-tests
             COMMAND snow-shot-screenshot-export-service-tests --fractional-dpi)
    set_tests_properties(snow-shot-screenshot-export-service-tests
        snow-shot-fractional-dpi-export-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    snapx_import_offscreen_platform(snow-shot-screenshot-export-service-tests)

    add_executable(snow-shot-screenshot-result-geometry-tests
        tests/screenshot_result_geometry_tests.cpp
        src/platform/windows/monitorgeometry.cpp
        src/presentation/core/screenshotgeometry.cpp
    )
    target_include_directories(snow-shot-screenshot-result-geometry-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-screenshot-result-geometry-tests PRIVATE Qt6::Widgets)
    add_test(NAME snow-shot-screenshot-result-geometry-tests
             COMMAND snow-shot-screenshot-result-geometry-tests)

    add_executable(snow-shot-physical-cursor-tests
        tests/physical_cursor_tests.cpp
        include/snapx/platform/physicalcursor.h
        src/platform/physicalcursor.cpp
    )
    target_include_directories(snow-shot-physical-cursor-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-physical-cursor-tests PRIVATE Qt6::Widgets)
    snapx_import_offscreen_platform(snow-shot-physical-cursor-tests)
    if(APPLE)
        target_link_libraries(snow-shot-physical-cursor-tests PRIVATE "-framework CoreGraphics")
    endif()
    if(WIN32)
        target_compile_definitions(snow-shot-physical-cursor-tests PRIVATE NOMINMAX)
        target_link_libraries(snow-shot-physical-cursor-tests PRIVATE user32)
    endif()
    add_test(NAME snow-shot-physical-cursor-tests
             COMMAND snow-shot-physical-cursor-tests)

    if(WIN32)
        add_executable(snow-shot-window-chrome-tests
            tests/window_chrome_tests.cpp
            include/snapx/platform/windows/windowchrome.h
            src/platform/windows/windowchrome.cpp
        )
        target_compile_definitions(snow-shot-window-chrome-tests PRIVATE NOMINMAX)
        target_include_directories(snow-shot-window-chrome-tests PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
        )
        target_link_libraries(snow-shot-window-chrome-tests PRIVATE
            Qt6::Widgets
            dwmapi
            user32
        )
        add_test(NAME snow-shot-window-chrome-tests
                 COMMAND snow-shot-window-chrome-tests)
        set_tests_properties(snow-shot-window-chrome-tests PROPERTIES
            ENVIRONMENT
                "QT_QPA_PLATFORM=windows;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QWindowsIntegrationPlugin>"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )

        add_executable(snow-shot-window-always-on-top-tests
            tests/window_always_on_top_tests.cpp
            src/platform/windows/windowalwaysontop.cpp)
        target_include_directories(snow-shot-window-always-on-top-tests PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/include")
        target_link_libraries(snow-shot-window-always-on-top-tests PRIVATE Qt6::Widgets user32)
        snapx_import_offscreen_platform(snow-shot-window-always-on-top-tests)
        add_test(NAME snow-shot-window-always-on-top-tests
            COMMAND snow-shot-window-always-on-top-tests -platform offscreen)
        set_tests_properties(snow-shot-window-always-on-top-tests PROPERTIES
            LABELS "unit;windows" TIMEOUT 20
            ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

        add_executable(snow-shot-window-cursor-refresh-tests
            tests/window_cursor_refresh_tests.cpp
            src/platform/windows/windowchrome.cpp
            src/platform/windows/windowcursorrefresh.h
        )
        target_compile_definitions(snow-shot-window-cursor-refresh-tests PRIVATE NOMINMAX)
        target_include_directories(snow-shot-window-cursor-refresh-tests PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
            "${CMAKE_CURRENT_SOURCE_DIR}/src"
        )
        target_link_libraries(snow-shot-window-cursor-refresh-tests PRIVATE
            Qt6::Widgets dwmapi user32
        )
        snapx_import_offscreen_platform(snow-shot-window-cursor-refresh-tests)
        add_test(NAME snow-shot-window-cursor-refresh-tests
                 COMMAND snow-shot-window-cursor-refresh-tests)
        set_tests_properties(snow-shot-window-cursor-refresh-tests PROPERTIES
            ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
            TIMEOUT 20
            LABELS "unit;windows"
        )
    endif()

    add_executable(snow-shot-canvas-color-sampler-tests
        tests/screenshot_canvas_color_sampler_tests.cpp
        include/snapx/presentation/screenshotcanvascolorsampler.h
        src/presentation/services/screenshotcanvascolorsampler.cpp
    )
    target_include_directories(snow-shot-canvas-color-sampler-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-canvas-color-sampler-tests PRIVATE
        Qt6::Widgets snow_canvas_image snow_draw_engine_qt_canvas)
    snapx_import_offscreen_platform(snow-shot-canvas-color-sampler-tests)
    add_test(NAME snow-shot-canvas-color-sampler-tests
             COMMAND snow-shot-canvas-color-sampler-tests -platform offscreen)

    add_executable(snow-shot-language-manager-tests
        tests/language_manager_tests.cpp
        include/snapx/presentation/languagemanager.h
        src/presentation/services/languagemanager.cpp
    )
    target_include_directories(snow-shot-language-manager-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-language-manager-tests PRIVATE
        ant_design_qt
        snapx_storage
        Qt6::Widgets
    )
    if(WIN32)
        target_link_libraries(snow-shot-language-manager-tests PRIVATE ntdll)
    endif()
    snapx_add_translations(snow-shot-language-manager-tests)
    add_test(
        NAME snow-shot-language-manager-tests
        COMMAND snow-shot-language-manager-tests
    )
    set_tests_properties(snow-shot-language-manager-tests PROPERTIES
        ENVIRONMENT
            "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-about-page-tests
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
        src/platform/windows/windowchrome.cpp
    )
    if(APPLE)
        target_sources(snow-shot-about-page-tests PRIVATE
            src/platform/macos/applicationactivation.mm)
        target_link_libraries(snow-shot-about-page-tests PRIVATE "-framework AppKit")
        # Settings link unused export factories; discard those sections in this UI fixture.
        target_link_options(snow-shot-about-page-tests PRIVATE "-Wl,-dead_strip")
    endif()
    target_link_libraries(snow-shot-about-page-tests PRIVATE
        snapx_settings
        snapx_image_codec
    )
    target_compile_definitions(snow-shot-about-page-tests PRIVATE
        SNAPX_TEST_VERSION="${SNAPX_VERSION}"
        SNAPX_TEST_TRANSLATIONS_DIR="${CMAKE_CURRENT_BINARY_DIR}"
        SNAPX_TEST_WEBSITE_URL="${SNAPX_WEBSITE_URL}"
        SNAPX_TEST_PROJECT_URL="${SNAPX_PROJECT_URL}"
        SNAPX_TEST_QQ_GROUP_4_URL="${SNAPX_QQ_GROUP_4_URL}"
    )
    add_dependencies(snow-shot-about-page-tests snapx_release_translations)
    snapx_import_offscreen_platform(snow-shot-about-page-tests)
    add_test(NAME snow-shot-about-page-tests COMMAND snow-shot-about-page-tests)
    target_link_libraries(snow-shot-about-page-tests PRIVATE snapx_updates)
    set_tests_properties(snow-shot-about-page-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    add_test(NAME snow-shot-about-update-tests
        COMMAND snow-shot-about-page-tests --updates-only -platform offscreen)
    set_tests_properties(snow-shot-about-update-tests PROPERTIES LABELS unit TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-tray-click-settings-tests
        COMMAND snow-shot-about-page-tests --tray-click-settings-only -platform offscreen)
    set_tests_properties(snow-shot-tray-click-settings-tests PROPERTIES LABELS "unit" TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    if(APPLE)
        add_test(NAME snow-shot-tray-icon-color-settings-tests
            COMMAND snow-shot-about-page-tests --tray-icon-color-only)
        set_tests_properties(snow-shot-tray-icon-color-settings-tests PROPERTIES
            LABELS "unit" TIMEOUT 30 SNOW_TEST_CROSS_PLATFORM TRUE
            ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()

    get_target_property(_main_window_font_sources snow-shot-about-page-tests SOURCES)
    list(REMOVE_ITEM _main_window_font_sources tests/about_page_tests.cpp)
    add_executable(snow-shot-main-window-font-tests
        tests/main_window_font_tests.cpp
        ${_main_window_font_sources}
    )
    target_link_libraries(snow-shot-main-window-font-tests PRIVATE
        snapx_settings snapx_image_codec snapx_updates)
    if(APPLE)
        target_link_libraries(snow-shot-main-window-font-tests PRIVATE "-framework AppKit")
    endif()
    snapx_import_offscreen_platform(snow-shot-main-window-font-tests)
    add_test(NAME snow-shot-main-window-font-tests COMMAND snow-shot-main-window-font-tests)
    add_test(NAME snow-shot-translation-navigation-tests
        COMMAND snow-shot-main-window-font-tests --translation-navigation-only)
    set_tests_properties(snow-shot-translation-navigation-tests PROPERTIES
        LABELS "unit" TIMEOUT 30 ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    add_test(NAME snow-shot-collage-pinned-navigation-tests
        COMMAND snow-shot-main-window-font-tests --pinned-collage-only)
    set_tests_properties(snow-shot-collage-pinned-navigation-tests PROPERTIES
        LABELS "unit" ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    set_tests_properties(snow-shot-main-window-font-tests PROPERTIES
        LABELS "unit"
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT};QT_SCALE_FACTOR=1.5"
    )

    get_target_property(_window_geometry_memory_sources snow-shot-about-page-tests SOURCES)
    list(REMOVE_ITEM _window_geometry_memory_sources tests/about_page_tests.cpp)
    add_executable(snow-shot-window-geometry-memory-tests
        tests/window_geometry_memory_tests.cpp
        ${_window_geometry_memory_sources}
    )
    target_link_libraries(snow-shot-window-geometry-memory-tests PRIVATE
        snapx_settings snapx_image_codec snapx_updates)
    if(APPLE)
        target_link_libraries(snow-shot-window-geometry-memory-tests PRIVATE "-framework AppKit")
    endif()
    snapx_import_offscreen_platform(snow-shot-window-geometry-memory-tests)
    add_test(NAME snow-shot-window-geometry-memory-tests
             COMMAND snow-shot-window-geometry-memory-tests)
    set_tests_properties(snow-shot-window-geometry-memory-tests PROPERTIES
        LABELS "unit"
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
    )

    add_executable(snow-shot-settings-catalog-tests
        tests/settings_catalog_tests.cpp
    )
    target_include_directories(snow-shot-settings-catalog-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-settings-catalog-tests PRIVATE
        snapx_settings_search
        Qt6::Core
    )
    if(WIN32)
        target_link_libraries(snow-shot-settings-catalog-tests PRIVATE ntdll)
    endif()
    add_test(NAME snow-shot-storage-directory-catalog-tests
        COMMAND snow-shot-settings-catalog-tests --storage-directory-only)
    set_tests_properties(snow-shot-storage-directory-catalog-tests PROPERTIES LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-pinned-batch-shortcut-catalog-tests
        COMMAND snow-shot-settings-catalog-tests --pinned-batch-shortcuts-only)
    set_tests_properties(snow-shot-pinned-batch-shortcut-catalog-tests PROPERTIES LABELS "unit")
    add_test(NAME snow-shot-settings-catalog-tests
             COMMAND snow-shot-settings-catalog-tests)
    add_test(NAME snow-shot-capture-api-catalog-tests
        COMMAND snow-shot-settings-catalog-tests --capture-api-only)
    set_tests_properties(snow-shot-capture-api-catalog-tests PROPERTIES LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-screenshot-interaction-catalog-tests
        COMMAND snow-shot-settings-catalog-tests --screenshot-interaction-only)
    set_tests_properties(snow-shot-screenshot-interaction-catalog-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-tray-icon-settings-catalog-tests
        COMMAND snow-shot-settings-catalog-tests --tray-icons-only)
    set_tests_properties(snow-shot-tray-icon-settings-catalog-tests PROPERTIES
        LABELS "unit" TIMEOUT 30 SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-tray-click-action-settings-catalog-tests
        COMMAND snow-shot-settings-catalog-tests --tray-click-actions-only)
    set_tests_properties(snow-shot-tray-click-action-settings-catalog-tests PROPERTIES
        LABELS "unit" TIMEOUT 30 SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-translation-confidence-catalog-tests
        COMMAND snow-shot-settings-catalog-tests --translation-confidence-only)
    set_tests_properties(snow-shot-translation-confidence-catalog-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-global-hotkeys-catalog-tests
        COMMAND snow-shot-settings-catalog-tests --global-hotkeys-only)
    set_tests_properties(snow-shot-global-hotkeys-catalog-tests PROPERTIES LABELS unit TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-ocr-text-options-catalog-tests
             COMMAND snow-shot-settings-catalog-tests --ocr-text-options-only)
    add_test(NAME snow-shot-ocr-highlighting-settings-catalog-tests
        COMMAND snow-shot-settings-catalog-tests --ocr-highlighting-only)
    set_tests_properties(snow-shot-ocr-highlighting-settings-catalog-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-ocr-text-options-catalog-tests PROPERTIES LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-settings-catalog-tests PROPERTIES
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-main-window-skin-codec-tests tests/main_window_skin_codec_tests.cpp)
    target_link_libraries(snow-shot-main-window-skin-codec-tests PRIVATE snapx_image_codec)
    add_test(NAME snow-shot-main-window-skin-codec-tests COMMAND snow-shot-main-window-skin-codec-tests)
    set_tests_properties(snow-shot-main-window-skin-codec-tests PROPERTIES LABELS unit TIMEOUT 60)
    add_test(NAME snow-shot-managed-image-reader-tests
        COMMAND snow-shot-main-window-skin-codec-tests --managed-reader-only)
    set_tests_properties(snow-shot-managed-image-reader-tests PROPERTIES LABELS unit TIMEOUT 60)

    add_executable(snow-shot-main-window-skin-tests tests/main_window_skin_tests.cpp)
    target_link_libraries(snow-shot-main-window-skin-tests PRIVATE
        snapx_main_window_skin snapx_storage snapx_image_codec)
    snapx_import_offscreen_platform(snow-shot-main-window-skin-tests)
    add_test(NAME snow-shot-main-window-skin-tests COMMAND snow-shot-main-window-skin-tests)
    set_tests_properties(snow-shot-main-window-skin-tests PROPERTIES LABELS unit TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")

    add_executable(snow-shot-skin-settings-tests tests/skin_settings_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)
    target_link_libraries(snow-shot-skin-settings-tests PRIVATE snapx_settings snapx_image_codec)
    snapx_import_offscreen_platform(snow-shot-skin-settings-tests)
    snapx_add_translations(snow-shot-skin-settings-tests)
    add_test(NAME snow-shot-skin-settings-tests COMMAND snow-shot-skin-settings-tests)
    set_tests_properties(snow-shot-skin-settings-tests PROPERTIES LABELS unit TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")

    add_executable(snow-shot-app-font-tests
        tests/app_font_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp
    )
    target_link_libraries(snow-shot-app-font-tests PRIVATE
        snapx_settings
        snapx_image_codec
    )
    add_test(NAME snow-shot-app-font-tests
             COMMAND snow-shot-app-font-tests)
    set_tests_properties(snow-shot-app-font-tests PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    snapx_import_offscreen_platform(snow-shot-app-font-tests)
    snapx_add_translations(snow-shot-app-font-tests)

    add_executable(snow-shot-theme-primary-color-tests
        tests/theme_primary_color_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp
    )
    target_link_libraries(snow-shot-theme-primary-color-tests PRIVATE
        snapx_settings
        snapx_image_codec
    )
    add_test(NAME snow-shot-theme-primary-color-tests
             COMMAND snow-shot-theme-primary-color-tests)
    set_tests_properties(snow-shot-theme-primary-color-tests PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    snapx_import_offscreen_platform(snow-shot-theme-primary-color-tests)
    snapx_add_translations(snow-shot-theme-primary-color-tests)

    add_executable(snow-shot-settings-color-commit-tests
        tests/settings_color_commit_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp
    )
    target_link_libraries(snow-shot-settings-color-commit-tests PRIVATE
        snapx_settings
        snapx_image_codec
    )
    add_test(NAME snow-shot-settings-color-commit-tests
             COMMAND snow-shot-settings-color-commit-tests)
    add_test(NAME snow-shot-custom-color-presets-settings-tests
             COMMAND snow-shot-settings-color-commit-tests --color-presets-only)
    set_tests_properties(snow-shot-settings-color-commit-tests PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    set_tests_properties(snow-shot-custom-color-presets-settings-tests PROPERTIES
        LABELS "unit"
        TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    snapx_import_offscreen_platform(snow-shot-settings-color-commit-tests)

    add_executable(snow-shot-settings-slider-commit-tests
        tests/settings_slider_commit_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)
    target_link_libraries(snow-shot-settings-slider-commit-tests PRIVATE
        snapx_settings snapx_image_codec)
    snapx_import_offscreen_platform(snow-shot-settings-slider-commit-tests)
    add_test(NAME snow-shot-settings-slider-commit-tests
        COMMAND snow-shot-settings-slider-commit-tests)
    set_tests_properties(snow-shot-settings-slider-commit-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    snow_find_qt(COMPONENTS Test)
    add_executable(snow-shot-settings-page-loading-tests
        tests/settings_page_loading_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp
        src/presentation/services/historypinplacement.cpp
        src/presentation/services/screenshotselectionpin.cpp
        src/presentation/overlay/screenshotselectionshadowrenderer.cpp
        src/presentation/core/screenshotgeometry.cpp
        $<$<PLATFORM_ID:Windows>:src/platform/windows/monitorgeometry.cpp>)
    target_link_libraries(snow-shot-settings-page-loading-tests PRIVATE
        snapx_settings snapx_image_codec Qt6::Test)
    if(WIN32)
        target_link_libraries(snow-shot-settings-page-loading-tests PRIVATE ntdll)
    endif()
    snapx_import_offscreen_platform(snow-shot-settings-page-loading-tests)
    snapx_add_translations(snow-shot-settings-page-loading-tests)
    add_test(NAME snow-shot-shutter-sound-settings-tests
        COMMAND snow-shot-settings-page-loading-tests --shutter-sound-only)
    add_test(NAME snow-shot-settings-select-tests
        COMMAND snow-shot-settings-page-loading-tests --selects-only)
    add_test(NAME snow-shot-pinned-text-color-settings-tests
        COMMAND snow-shot-settings-page-loading-tests --pinned-text-colors-only)
    set_tests_properties(snow-shot-pinned-text-color-settings-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-settings-select-tests snow-shot-shutter-sound-settings-tests PROPERTIES
        TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    add_test(NAME snow-shot-settings-page-loading-tests
        COMMAND snow-shot-settings-page-loading-tests)
    add_test(NAME snow-shot-settings-variable-help-tests
        COMMAND snow-shot-settings-page-loading-tests --variable-help-only -platform offscreen)
    set_tests_properties(snow-shot-settings-variable-help-tests PROPERTIES
        LABELS unit RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-stitch-selected-images-settings-tests
        COMMAND snow-shot-settings-page-loading-tests --stitch-selected-images-only)
    set_tests_properties(snow-shot-stitch-selected-images-settings-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-settings-page-loading-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-settings-navigation-tests
        COMMAND snow-shot-settings-page-loading-tests --navigation-only)
    add_test(NAME snow-shot-fullscreen-settings-tests
        COMMAND snow-shot-settings-page-loading-tests --fullscreen-settings-only)
    add_test(NAME snow-shot-action-toolbar-settings-tests
        COMMAND snow-shot-settings-page-loading-tests --action-toolbar-settings-only)
    add_test(NAME snow-shot-settings-layout-stability-tests
        COMMAND snow-shot-settings-page-loading-tests --layout-stability-only)
    add_test(NAME snow-shot-tray-selection-settings-tests
        COMMAND snow-shot-settings-page-loading-tests --tray-selection-only)
    add_test(NAME snow-shot-settings-catalog-reset-tests
        COMMAND snow-shot-settings-page-loading-tests --catalog-resets-only)
    set_tests_properties(snow-shot-settings-navigation-tests snow-shot-action-toolbar-settings-tests
        snow-shot-settings-layout-stability-tests snow-shot-tray-selection-settings-tests
        snow-shot-settings-catalog-reset-tests snow-shot-fullscreen-settings-tests PROPERTIES
        LABELS "unit" TIMEOUT 180
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-annotation-shortcut-settings-tests
        tests/annotation_shortcut_settings_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)
    target_link_libraries(snow-shot-annotation-shortcut-settings-tests PRIVATE
        snapx_settings snapx_image_codec)
    snapx_import_offscreen_platform(snow-shot-annotation-shortcut-settings-tests)
    add_test(NAME snow-shot-annotation-shortcut-settings-tests
             COMMAND snow-shot-annotation-shortcut-settings-tests)
    set_tests_properties(snow-shot-annotation-shortcut-settings-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-screen-recording-shortcut-settings-tests
        tests/screen_recording_shortcut_settings_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp
    )
    target_link_libraries(snow-shot-screen-recording-shortcut-settings-tests PRIVATE
        snapx_settings
        snapx_image_codec
    )
    add_test(NAME snow-shot-screen-recording-shortcut-settings-tests
             COMMAND snow-shot-screen-recording-shortcut-settings-tests)
    set_tests_properties(snow-shot-screen-recording-shortcut-settings-tests PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    snapx_import_offscreen_platform(snow-shot-screen-recording-shortcut-settings-tests)

    add_executable(snow-shot-local-shortcut-reset-tests
        tests/local_shortcut_reset_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp
    )
    target_link_libraries(snow-shot-local-shortcut-reset-tests PRIVATE
        snapx_settings snapx_image_codec)
    add_test(NAME snow-shot-local-shortcut-reset-tests COMMAND snow-shot-local-shortcut-reset-tests)
    set_tests_properties(snow-shot-local-shortcut-reset-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    snapx_import_offscreen_platform(snow-shot-local-shortcut-reset-tests)

    add_executable(snow-shot-pin-to-screen-shortcut-settings-tests
        tests/pin_to_screen_shortcut_settings_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp
        src/presentation/services/screenshotexportartifact.cpp
        include/snapx/presentation/screenshotexportcoordinator.h
        src/presentation/services/screenshotimagefileservice.cpp
        src/presentation/services/screenshotpdfexport.cpp
    )
    target_link_libraries(snow-shot-pin-to-screen-shortcut-settings-tests PRIVATE
        snapx_settings
        snapx_image_codec
    )
    add_test(NAME snow-shot-pin-to-screen-shortcut-settings-tests
             COMMAND snow-shot-pin-to-screen-shortcut-settings-tests)
    set_tests_properties(snow-shot-pin-to-screen-shortcut-settings-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    snapx_import_offscreen_platform(snow-shot-pin-to-screen-shortcut-settings-tests)

    add_executable(snow-shot-translation-settings-tests
        tests/translation_settings_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp
    )
    target_link_libraries(snow-shot-translation-settings-tests PRIVATE
        snapx_settings
        snapx_image_codec
    )
    add_test(NAME snow-shot-translation-settings-tests COMMAND snow-shot-translation-settings-tests)
    if(WIN32)
        add_test(NAME snow-shot-window-always-on-top-settings-tests
            COMMAND snow-shot-translation-settings-tests --window-always-on-top-only -platform offscreen)
        set_tests_properties(snow-shot-window-always-on-top-settings-tests PROPERTIES
            LABELS "unit;windows" TIMEOUT 30
            ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()
    add_test(NAME snow-shot-translation-confidence-settings-tests
        COMMAND snow-shot-translation-settings-tests --translation-confidence-only -platform offscreen)
    set_tests_properties(snow-shot-translation-confidence-settings-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-ocr-highlighting-settings-tests
        COMMAND snow-shot-translation-settings-tests --ocr-highlighting-only -platform offscreen)
    add_test(NAME snow-shot-ocr-highlighting-storage-tests
        COMMAND snow-shot-application-storage-tests --ocr-highlighting-only)
    add_test(NAME snow-shot-ocr-settings-storage-tests
        COMMAND snow-shot-application-storage-tests --ocr-settings-only)
    set_tests_properties(snow-shot-ocr-highlighting-settings-tests
        snow-shot-ocr-highlighting-storage-tests snow-shot-ocr-settings-storage-tests
        PROPERTIES LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-text-detection-processing-settings-tests
        COMMAND snow-shot-translation-settings-tests --text-detection-processing-only -platform offscreen)
    set_tests_properties(snow-shot-text-detection-processing-settings-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-translation-settings-tests PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    snapx_import_offscreen_platform(snow-shot-translation-settings-tests)

    add_executable(snow-shot-settings-runtime-session-tests
        tests/settings_runtime_session_tests.cpp
        include/snapx/presentation/settings/settingsruntimesession.h
        include/snapx/presentation/settings/settingsbackend.h
        src/presentation/settings/settingsruntimesession.cpp
    )
    target_include_directories(snow-shot-settings-runtime-session-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-settings-runtime-session-tests PRIVATE
        snapx_global_mouse
        snapx_settings_catalog
        snapx_storage
        Qt6::Core
        Qt6::Gui
    )
    add_test(NAME snow-shot-settings-runtime-session-tests
             COMMAND snow-shot-settings-runtime-session-tests)
    set_tests_properties(snow-shot-settings-runtime-session-tests PROPERTIES
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-configuration-archive-tests
        tests/configuration_archive_tests.cpp
    )
    target_include_directories(snow-shot-configuration-archive-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-configuration-archive-tests PRIVATE
        snapx_storage
        Qt6::Core
        Qt6::Gui
    )
    add_test(NAME snow-shot-configuration-archive-tests
             COMMAND snow-shot-configuration-archive-tests)
    add_test(NAME snow-shot-auto-save-execution-archive-tests
        COMMAND snow-shot-configuration-archive-tests --auto-save-after-execution-only)
    set_tests_properties(snow-shot-auto-save-execution-archive-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-selection-aspect-ratio-archive-tests
        COMMAND snow-shot-configuration-archive-tests --selection-aspect-ratio-only)
    set_tests_properties(snow-shot-selection-aspect-ratio-archive-tests PROPERTIES LABELS "unit"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-configuration-archive-tests PROPERTIES
        LABELS "unit"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-button-border-tests
        tests/button_border_tests.cpp
        src/presentation/styles/buttonborder.cpp
    )
    target_include_directories(snow-shot-button-border-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-button-border-tests PRIVATE Qt6::Gui)
    add_test(NAME snow-shot-button-border-tests COMMAND snow-shot-button-border-tests)
    set_tests_properties(snow-shot-button-border-tests PROPERTIES
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-global-mouse-page-tests
        tests/global_mouse_page_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp
    )
    target_link_libraries(snow-shot-global-mouse-page-tests PRIVATE
        snapx_settings
        Qt6::Widgets
    )
    add_test(NAME snow-shot-global-mouse-page-tests
             COMMAND snow-shot-global-mouse-page-tests)
    set_tests_properties(snow-shot-global-mouse-page-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    snapx_import_offscreen_platform(snow-shot-global-mouse-page-tests)

    add_executable(snow-shot-permission-guide-tests tests/permission_guide_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)
    target_link_libraries(snow-shot-permission-guide-tests PRIVATE snapx_settings)
    snapx_add_translations(snow-shot-permission-guide-tests)
    add_test(NAME snow-shot-permission-guide-tests COMMAND snow-shot-permission-guide-tests)
    set_tests_properties(snow-shot-permission-guide-tests PROPERTIES
        LABELS "unit" TIMEOUT 60 ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    snapx_import_offscreen_platform(snow-shot-permission-guide-tests)

    add_executable(snow-shot-app-permissions-tests tests/app_permissions_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)
    target_link_libraries(snow-shot-app-permissions-tests PRIVATE snapx_settings)
    add_test(NAME snow-shot-app-permissions-tests COMMAND snow-shot-app-permissions-tests)
    add_test(NAME snow-shot-pinned-visibility-permission-routing-tests
        COMMAND snow-shot-app-permissions-tests --routing-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-visibility-permission-routing-tests PROPERTIES
        LABELS "unit" TIMEOUT 60)
    set_tests_properties(snow-shot-app-permissions-tests PROPERTIES
        LABELS "unit" ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    snapx_import_offscreen_platform(snow-shot-app-permissions-tests)

    if(APPLE)
        add_executable(snow-shot-macos-permission-guide-tests MACOSX_BUNDLE
            tests/macos_permission_guide_tests.mm
            src/presentation/services/screenshotclipboardservice.cpp)
        target_link_libraries(snow-shot-macos-permission-guide-tests PRIVATE
            snapx_settings "-framework AppKit")
        snapx_add_translations(snow-shot-macos-permission-guide-tests)
        set_target_properties(snow-shot-macos-permission-guide-tests PROPERTIES
            MACOSX_BUNDLE_GUI_IDENTIFIER "com.snowshot.tests.permission-guide"
            MACOSX_BUNDLE_BUNDLE_NAME "SnapX Permission Guide")
        add_test(NAME snow-shot-macos-permission-guide-tests
            COMMAND snow-shot-macos-permission-guide-tests)
        set_tests_properties(snow-shot-macos-permission-guide-tests PROPERTIES
            LABELS "interactive;macos" TIMEOUT 30 RUN_SERIAL TRUE)
        add_executable(snow-shot-macos-smart-selection-smoke
            tests/macos_smart_selection_smoke_test.mm
            src/presentation/selector/screenshotselectorserviceclient.cpp
            src/platform/macos/windowcaptureexclusion.mm)
        target_include_directories(snow-shot-macos-smart-selection-smoke PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
            "${SNAPX_CAPTURE_CRATES_DIR}/crates/ui-selector-c/include")
        target_link_libraries(snow-shot-macos-smart-selection-smoke PRIVATE
            snow_ui_selector_c Qt6::Widgets "-framework AppKit")
        add_test(NAME snow-shot-macos-smart-selection-smoke COMMAND snow-shot-macos-smart-selection-smoke)
        set_tests_properties(snow-shot-macos-smart-selection-smoke PROPERTIES
            LABELS "interactive;macos" SKIP_RETURN_CODE 77 TIMEOUT 30 RUN_SERIAL TRUE)
        add_executable(snow-shot-macos-selector-local-elements-tests
            tests/macos_selector_local_elements_tests.mm)
        target_include_directories(snow-shot-macos-selector-local-elements-tests PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/include")
        target_compile_options(snow-shot-macos-selector-local-elements-tests PRIVATE -fobjc-arc)
        target_link_libraries(snow-shot-macos-selector-local-elements-tests PRIVATE
            Qt6::Widgets "-framework AppKit")
        add_test(NAME snow-shot-macos-selector-local-elements-tests
            COMMAND snow-shot-macos-selector-local-elements-tests -platform offscreen)
        set_tests_properties(snow-shot-macos-selector-local-elements-tests PROPERTIES
            LABELS "unit;macos" TIMEOUT 30)
    endif()

    add_executable(snow-shot-selector-policy-tests
        tests/screenshot_selector_policy_tests.cpp
        src/presentation/selector/screenshotselectorpolicy.h
    )
    target_include_directories(snow-shot-selector-policy-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/selector"
        "${SNAPX_CAPTURE_CRATES_DIR}/crates/ui-selector-c/include"
    )
    target_link_libraries(snow-shot-selector-policy-tests PRIVATE
        Qt6::Core
    )
    add_test(NAME snow-shot-selector-policy-tests
             COMMAND snow-shot-selector-policy-tests)
    set_tests_properties(snow-shot-selector-policy-tests PROPERTIES
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-window-element-api-tests
        tests/window_element_api_tests.cpp
        include/snapx/presentation/screenshotselectorcoordinator.h
        src/presentation/selector/screenshotselectorcoordinator.cpp
        src/presentation/selector/screenshotselectorserviceclient.cpp
        src/presentation/services/screenshotclipboardservice.cpp
        src/presentation/services/screenshotexportartifact.cpp
        include/snapx/presentation/screenshotexportcoordinator.h
        src/presentation/services/screenshotimagefileservice.cpp
        src/presentation/services/screenshotpdfexport.cpp
    )
    snapx_alias_test_rust_ffi(snow-shot-window-element-api-tests
        snow_ui_selector_service_create
        snow_ui_selector_service_destroy
        snow_ui_selector_service_invalidate_refinement
        snow_ui_selector_service_query
        snow_ui_selector_service_refine
        snow_ui_selector_service_refresh
        snow_ui_selector_service_refresh_with_displays
        snow_ui_selector_service_release_cache)
    target_include_directories(snow-shot-window-element-api-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/image"
        "${SNAPX_CAPTURE_CRATES_DIR}/crates/ui-selector-c/include"
    )
    target_link_libraries(snow-shot-window-element-api-tests PRIVATE
        snapx_settings
        Qt6::Widgets
    )
    if(APPLE)
        target_link_libraries(snow-shot-window-element-api-tests PRIVATE
            "-framework CoreGraphics" "-framework AppKit")
    endif()
    add_test(NAME snow-shot-window-element-api-tests
             COMMAND snow-shot-window-element-api-tests)
    add_test(NAME snow-shot-recording-api-settings-tests
        COMMAND snow-shot-window-element-api-tests --recording-api-only -platform offscreen)
    set_tests_properties(snow-shot-recording-api-settings-tests PROPERTIES LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-smart-selection-settings-tests
        COMMAND snow-shot-window-element-api-tests --smart-selection-only)
    set_tests_properties(snow-shot-smart-selection-settings-tests PROPERTIES LABELS "unit" TIMEOUT 30)
    add_test(NAME snow-shot-selector-phased-tests
             COMMAND snow-shot-window-element-api-tests --selector-only)
    add_test(NAME snow-shot-selector-lifecycle-tests
             COMMAND snow-shot-window-element-api-tests --selector-lifecycle-only)
    add_test(NAME snow-shot-shortcut-exit-confirmation-settings-tests
             COMMAND snow-shot-window-element-api-tests
                     --shortcut-exit-confirmation-settings-only)
    add_test(NAME snow-shot-auto-qr-settings-tests
             COMMAND snow-shot-window-element-api-tests --auto-qr-settings-only)
    add_test(NAME snow-shot-screenshot-guide-settings-reset-tests
             COMMAND snow-shot-window-element-api-tests --guide-settings-only)
    snapx_import_offscreen_platform(snow-shot-window-element-api-tests)
    set_tests_properties(
        snow-shot-window-element-api-tests
        snow-shot-smart-selection-settings-tests
        snow-shot-selector-phased-tests
        snow-shot-selector-lifecycle-tests
        snow-shot-shortcut-exit-confirmation-settings-tests
        snow-shot-auto-qr-settings-tests
        snow-shot-screenshot-guide-settings-reset-tests
        PROPERTIES
        ENVIRONMENT
            "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-system-tray-controller-tests
        tests/system_tray_controller_tests.cpp
        include/snapx/presentation/languagemanager.h
        include/snapx/presentation/pinnedwindowgroupmanager.h
        include/snapx/presentation/systemtraycontroller.h
        src/presentation/services/languagemanager.cpp
        src/presentation/services/pinnedwindowgroupmanager.cpp
        ${SNOW_PINNED_STACKING_SOURCES}
        src/presentation/services/systemtraycontroller.cpp
    )
    target_include_directories(snow-shot-system-tray-controller-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${SNAPX_DRAW_ENGINE_QT_DIR}/include"
    )
    target_link_libraries(snow-shot-system-tray-controller-tests PRIVATE
        snapx_system_notification_controller
        snapx_image_codec
        ant_design_qt
        snapx_settings_catalog
        Qt6::Widgets
    )
    # Match deployment: ICO decoding must not depend on the optional Qt plugin.
    qt_import_plugins(snow-shot-system-tray-controller-tests EXCLUDE Qt6::QICOPlugin)
    qt_add_resources(snow-shot-system-tray-controller-tests "snapx_tray_test_assets"
        PREFIX "/snapx/app-icons"
        BASE "${CMAKE_CURRENT_SOURCE_DIR}/resources"
        FILES
            "${CMAKE_CURRENT_SOURCE_DIR}/resources/tray-default.png"
            "${CMAKE_CURRENT_SOURCE_DIR}/resources/tray-light.png"
            "${CMAKE_CURRENT_SOURCE_DIR}/resources/tray-dark.png"
            "${CMAKE_CURRENT_SOURCE_DIR}/resources/tray-snapx-default.png"
            "${CMAKE_CURRENT_SOURCE_DIR}/resources/tray-snapx-light.png"
            "${CMAKE_CURRENT_SOURCE_DIR}/resources/tray-snapx-dark.png"
    )
    snapx_add_translations(snow-shot-system-tray-controller-tests)
    add_test(
        NAME snow-shot-system-tray-controller-tests
        COMMAND snow-shot-system-tray-controller-tests
    )
    add_test(NAME snow-shot-tray-click-action-tests
        COMMAND snow-shot-system-tray-controller-tests --click-actions-only -platform offscreen)
    set_tests_properties(snow-shot-tray-click-action-tests PROPERTIES
        LABELS "unit" TIMEOUT 30 SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-pinned-visibility-tray-tests
        COMMAND snow-shot-system-tray-controller-tests --hide-show-tray-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-visibility-tray-tests PROPERTIES
        LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-tray-skin-tests
        COMMAND snow-shot-system-tray-controller-tests --skin-only -platform offscreen)
    add_test(NAME snow-shot-recording-export-tray-tests
        COMMAND snow-shot-system-tray-controller-tests --recording-export-only -platform offscreen)
    set_tests_properties(snow-shot-recording-export-tray-tests PROPERTIES LABELS "unit" TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-tray-group-refresh-tests
        COMMAND snow-shot-system-tray-controller-tests --group-refresh-only -platform offscreen)
    add_test(NAME snow-shot-tray-menu-position-tests
        COMMAND snow-shot-system-tray-controller-tests --menu-position-only -platform offscreen)
    add_test(NAME snow-shot-tray-capture-input-tests
        COMMAND snow-shot-system-tray-controller-tests --capture-input-only -platform offscreen)
    set_tests_properties(snow-shot-tray-capture-input-tests PROPERTIES
        LABELS "unit" TIMEOUT 30 SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-tray-menu-selection-tests
        COMMAND snow-shot-system-tray-controller-tests --configured-menu-only -platform offscreen)
    add_test(NAME snow-shot-tray-fullscreen-suppression-tests
        COMMAND snow-shot-system-tray-controller-tests --fullscreen-suppression-only -platform offscreen)
    add_test(NAME snow-shot-tray-theme-icon-tests
        COMMAND snow-shot-system-tray-controller-tests --theme-icons-only -platform offscreen)
    set_tests_properties(snow-shot-tray-theme-icon-tests PROPERTIES
        LABELS "unit" TIMEOUT 30 SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-tray-fullscreen-suppression-tests PROPERTIES
        LABELS "unit" TIMEOUT 30 SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-tray-menu-selection-tests PROPERTIES
        LABELS "unit" TIMEOUT 30 SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    snapx_import_offscreen_platform(snow-shot-system-tray-controller-tests)
    set_tests_properties(snow-shot-tray-skin-tests PROPERTIES LABELS "unit" TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-tray-group-refresh-tests PROPERTIES LABELS "unit" TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-tray-menu-position-tests PROPERTIES
        LABELS "unit" TIMEOUT 30 SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    if(WIN32)
        set_tests_properties(snow-shot-system-tray-controller-tests PROPERTIES
            ENVIRONMENT
                "QT_QPA_PLATFORM=windows;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QWindowsIntegrationPlugin>"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    else()
        set_tests_properties(snow-shot-system-tray-controller-tests PROPERTIES
            ENVIRONMENT
                "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    endif()

    if(APPLE)
        target_link_libraries(snow-shot-system-tray-controller-tests PRIVATE
            snapx_system_notifications)
        target_sources(snow-shot-system-tray-controller-tests PRIVATE
            src/platform/macos/systemtraymenu.mm
            tests/system_tray_menu_native_tests.mm)
        target_link_libraries(snow-shot-system-tray-controller-tests PRIVATE "-framework AppKit")
        add_test(NAME snow-shot-system-tray-menu-native-tests
            COMMAND snow-shot-system-tray-controller-tests --native-menu -platform cocoa)
        set_tests_properties(snow-shot-system-tray-menu-native-tests PROPERTIES
            LABELS "interactive;macos" RUN_SERIAL TRUE TIMEOUT 30)
    endif()

    add_executable(snow-shot-window-group-switcher-tests
        tests/window_group_switcher_tests.cpp
        ${SNAPX_GLOBAL_SHORTCUT_SOURCES}
        include/snapx/presentation/styles/thememanager.h
        src/presentation/styles/thememanager.cpp
        src/presentation/styles/themecolorscheme.cpp
        include/snapx/presentation/windowgroupswitchercontroller.h
        include/snapx/presentation/windowgroupswitcherpopup.h
        include/snapx/presentation/pinnedwindowgroupmanager.h
        include/snapx/presentation/languagemanager.h
        src/presentation/services/windowgroupswitchercontroller.cpp
        src/presentation/components/windowgroupswitcherpopup.cpp
        src/presentation/services/pinnedwindowgroupmanager.cpp
        ${SNOW_PINNED_STACKING_SOURCES}
        src/presentation/services/languagemanager.cpp)
    target_include_directories(snow-shot-window-group-switcher-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include" "${SNAPX_DRAW_ENGINE_QT_DIR}/include")
    target_link_libraries(snow-shot-window-group-switcher-tests PRIVATE snapx_global_mouse ant_design_qt Qt6::Widgets)
    if(APPLE)
        set_source_files_properties(tests/window_group_switcher_tests.cpp PROPERTIES LANGUAGE OBJCXX)
        target_link_libraries(snow-shot-window-group-switcher-tests PRIVATE
            "${SNAPX_CARBON_FRAMEWORK}" "${SNAPX_APPKIT_FRAMEWORK}" "${SNAPX_CORE_GRAPHICS_FRAMEWORK}")
        add_test(NAME snow-shot-window-group-switcher-native-tests
            COMMAND snow-shot-window-group-switcher-tests -platform cocoa)
        set_tests_properties(snow-shot-window-group-switcher-native-tests PROPERTIES
            LABELS "interactive;macos" RUN_SERIAL TRUE TIMEOUT 60)
    endif()
    if(WIN32)
        add_test(NAME snow-shot-window-group-switcher-native-tests
            COMMAND snow-shot-window-group-switcher-tests --native -platform windows)
        set_tests_properties(snow-shot-window-group-switcher-native-tests PROPERTIES
            LABELS "interactive;windows" RUN_SERIAL TRUE TIMEOUT 60 SKIP_RETURN_CODE 77)
    endif()
    snapx_import_offscreen_platform(snow-shot-window-group-switcher-tests)
    snapx_add_translations(snow-shot-window-group-switcher-tests)
    add_test(NAME snow-shot-window-group-switcher-tests COMMAND snow-shot-window-group-switcher-tests)
    set_tests_properties(snow-shot-window-group-switcher-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        LABELS unit)

    add_executable(snow-shot-pinned-window-group-tests
        tests/pinned_window_group_tests.cpp
        include/snapx/presentation/languagemanager.h
        include/snapx/presentation/pinnedwindowgroupmanager.h
        src/presentation/services/languagemanager.cpp
        src/presentation/services/pinnedwindowgroupmanager.cpp
        ${SNOW_PINNED_STACKING_SOURCES}
    )
    target_include_directories(snow-shot-pinned-window-group-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${SNAPX_DRAW_ENGINE_QT_DIR}/include"
    )
    target_link_libraries(snow-shot-pinned-window-group-tests PRIVATE
        ant_design_qt
        snapx_storage
        Qt6::Widgets
    )
    snapx_add_translations(snow-shot-pinned-window-group-tests)
    add_test(
        NAME snow-shot-pinned-window-group-tests
        COMMAND snow-shot-pinned-window-group-tests
    )
    add_test(NAME snow-shot-pinned-window-visibility-group-tests
        COMMAND snow-shot-pinned-window-group-tests --visibility-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-window-visibility-group-tests PROPERTIES
        LABELS "unit" TIMEOUT 60)
    set_tests_properties(snow-shot-pinned-window-group-tests PROPERTIES
        ENVIRONMENT
            "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-action-popup-menu-tests tests/action_popup_menu_tests.cpp)
    target_include_directories(snow-shot-action-popup-menu-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(snow-shot-action-popup-menu-tests PRIVATE
        ant_design_qt snapx_shortcuts Qt6::Widgets)
    snapx_import_offscreen_platform(snow-shot-action-popup-menu-tests)
    add_test(NAME snow-shot-action-popup-menu-tests
        COMMAND snow-shot-action-popup-menu-tests -platform offscreen)
    set_tests_properties(snow-shot-action-popup-menu-tests PROPERTIES
        LABELS "unit" TIMEOUT 20
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    if(APPLE)
        snow_find_qt(COMPONENTS Test)
        add_executable(snow-shot-action-popup-native-tests tests/action_popup_menu_native_tests.mm)
        target_include_directories(snow-shot-action-popup-native-tests PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/include")
        target_link_libraries(snow-shot-action-popup-native-tests PRIVATE
            ant_design_qt snapx_shortcuts Qt6::Test "-framework AppKit")
        add_test(NAME snow-shot-action-popup-native-tests COMMAND snow-shot-action-popup-native-tests)
        set_tests_properties(snow-shot-action-popup-native-tests PROPERTIES
            LABELS "interactive"
            ENVIRONMENT "QT_QPA_PLATFORM=cocoa"
            TIMEOUT 20)
    endif()

    add_executable(snow-shot-context-menu-rendering-tests
        tests/context_menu_rendering_tests.cpp
    )
    target_link_libraries(snow-shot-context-menu-rendering-tests PRIVATE
        ant_design_qt
        Qt6::Widgets
    )
    snapx_import_offscreen_platform(snow-shot-context-menu-rendering-tests)
    add_test(
        NAME snow-shot-context-menu-rendering-tests
        COMMAND snow-shot-context-menu-rendering-tests
    )
    if(WIN32)
        set_tests_properties(snow-shot-context-menu-rendering-tests PROPERTIES
            ENVIRONMENT
                "QT_QPA_PLATFORM=windows;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QWindowsIntegrationPlugin>"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    else()
        set_tests_properties(snow-shot-context-menu-rendering-tests PROPERTIES
            ENVIRONMENT
                "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    endif()

    add_executable(snow-shot-window-shortcut-manager-tests
        tests/window_shortcut_manager_tests.cpp
    )
    add_executable(snow-shot-mouse-release-action-tests tests/mouse_release_action_tests.cpp)
    target_link_libraries(snow-shot-mouse-release-action-tests PRIVATE snapx_window_shortcuts)
    snapx_import_offscreen_platform(snow-shot-mouse-release-action-tests)
    add_test(NAME snow-shot-mouse-release-action-tests
        COMMAND snow-shot-mouse-release-action-tests -platform offscreen)
    set_tests_properties(snow-shot-mouse-release-action-tests PROPERTIES LABELS "unit")
    target_link_libraries(snow-shot-window-shortcut-manager-tests PRIVATE
        snapx_window_shortcuts
        Qt6::Widgets
    )
    snapx_import_offscreen_platform(snow-shot-window-shortcut-manager-tests)
    add_test(
        NAME snow-shot-window-shortcut-manager-tests
        COMMAND snow-shot-window-shortcut-manager-tests
    )
    set_tests_properties(snow-shot-window-shortcut-manager-tests PROPERTIES
        ENVIRONMENT
            "QT_QPA_PLATFORM=$<IF:$<BOOL:${WIN32}>,windows,offscreen>"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-shortcut-key-row-tests
        tests/shortcut_key_row_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp
    )
    target_include_directories(snow-shot-shortcut-key-row-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-shortcut-key-row-tests PRIVATE
        snapx_settings
        Qt6::Widgets
    )
    snapx_import_offscreen_platform(snow-shot-shortcut-key-row-tests)
    add_test(NAME snow-shot-recording-area-shortcut-editor-tests
        COMMAND snow-shot-shortcut-key-row-tests --recording-area-only -platform offscreen)
    set_tests_properties(snow-shot-recording-area-shortcut-editor-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(
        NAME snow-shot-shortcut-key-row-tests
        COMMAND snow-shot-shortcut-key-row-tests
    )
    set_tests_properties(snow-shot-shortcut-key-row-tests PROPERTIES
        ENVIRONMENT
            "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    if(WIN32)
        add_executable(snow-shot-print-screen-shortcut-recorder-tests
            tests/print_screen_shortcut_recorder_tests.cpp
            src/platform/windows/printscreenshortcutrecorder.cpp)
        target_include_directories(snow-shot-print-screen-shortcut-recorder-tests PRIVATE include)
        target_link_libraries(snow-shot-print-screen-shortcut-recorder-tests PRIVATE Qt6::Widgets)
        snapx_import_offscreen_platform(snow-shot-print-screen-shortcut-recorder-tests)
        add_test(NAME snow-shot-print-screen-shortcut-recorder-tests
            COMMAND snow-shot-print-screen-shortcut-recorder-tests -platform offscreen)
        set_tests_properties(snow-shot-print-screen-shortcut-recorder-tests PROPERTIES
            LABELS "unit;windows" TIMEOUT 30)
        add_test(
            NAME snow-shot-shortcut-key-row-native-tests
            COMMAND snow-shot-shortcut-key-row-tests --native-print-screen-only
        )
        set_tests_properties(snow-shot-shortcut-key-row-native-tests PROPERTIES
            LABELS "interactive;windows"
            RUN_SERIAL TRUE
            ENVIRONMENT "QT_QPA_PLATFORM=windows"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    endif()

    add_executable(snow-shot-screenshot-shortcut-hints-tests
        tests/screenshot_shortcut_hints_tests.cpp
        include/snapx/presentation/screenshotshortcuthints.h
    )
    target_include_directories(snow-shot-screenshot-shortcut-hints-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-screenshot-shortcut-hints-tests PRIVATE
        snow_draw_engine_qt_canvas
        snapx_storage
        Qt6::Core
    )
    add_test(
        NAME snow-shot-screenshot-shortcut-hints-tests
        COMMAND snow-shot-screenshot-shortcut-hints-tests
    )
    set_tests_properties(snow-shot-screenshot-shortcut-hints-tests PROPERTIES
        ENVIRONMENT
            "QT_QPA_PLATFORM=$<IF:$<BOOL:${WIN32}>,windows,offscreen>"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-form-layout-tests
        tests/form_layout_tests.cpp
        include/snapx/presentation/screenshotselectionresizemodalcontent.h
        src/presentation/components/icons/icons.cpp
        src/presentation/selection/screenshotselectionresizemodalcontent.cpp
        src/presentation/selection/screenshotselectionparams.cpp
    )
    target_link_libraries(snow-shot-form-layout-tests PRIVATE
        ant_design_qt
        Qt6::Widgets
    )
    target_include_directories(snow-shot-form-layout-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
    add_test(
        NAME snow-shot-form-layout-tests
        COMMAND snow-shot-form-layout-tests
    )
    set_tests_properties(snow-shot-form-layout-tests PROPERTIES
        ENVIRONMENT
            "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-selection-resize-workflow-tests
        tests/screenshot_selection_resize_workflow_tests.cpp
        include/snapx/presentation/screenshotselectioneditworkflowports.h
        include/snapx/presentation/languagemanager.h
        include/snapx/presentation/screenshotselectionresizemodalcontent.h
        include/snapx/presentation/screenshotselectionresizeworkflow.h
        include/snapx/presentation/screenshotselectionsettingsstore.h
        src/presentation/components/icons/icons.cpp
        src/presentation/services/languagemanager.cpp
        src/presentation/selection/screenshotselectionparams.cpp
        src/presentation/selection/screenshotselectionresizemodalcontent.cpp
        src/presentation/selection/screenshotselectionresizeworkflow.cpp
        src/presentation/selection/screenshotselectionsettingsstore.cpp
    )
    target_include_directories(snow-shot-selection-resize-workflow-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-selection-resize-workflow-tests PRIVATE
        ant_design_qt
        snapx_window_shortcuts
        Qt6::Widgets
    )
    snapx_add_translations(snow-shot-selection-resize-workflow-tests)
    add_test(
        NAME snow-shot-selection-resize-workflow-tests
        COMMAND snow-shot-selection-resize-workflow-tests
    )
    set_tests_properties(snow-shot-selection-resize-workflow-tests PROPERTIES
        ENVIRONMENT
            "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-selection-effects-tests
        tests/screenshot_selection_effects_tests.cpp
        src/platform/windows/monitorgeometry.cpp
        src/presentation/core/screenshotgeometry.cpp
        src/presentation/core/screenshotinteractionstate.cpp
        src/presentation/selection/screenshotselectioneditworkflow.cpp
        src/presentation/selection/screenshotselectiongeometry.cpp
        src/presentation/selection/screenshotselectionmodel.cpp
        src/presentation/selection/screenshotselectionparams.cpp
        src/presentation/selection/screenshotselectionsettingsstore.cpp
    )
    target_link_libraries(snow-shot-selection-effects-tests PRIVATE
        snapx_storage snow_draw_engine_qt_canvas Qt6::Widgets)
    add_test(NAME snow-shot-selection-effects-tests COMMAND snow-shot-selection-effects-tests)
    add_executable(snow-shot-direct-capture-workflow-tests
        tests/direct_capture_workflow_tests.cpp
        src/presentation/capture/directcaptureworkflow.cpp
    )
    target_include_directories(snow-shot-direct-capture-workflow-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(snow-shot-direct-capture-workflow-tests PRIVATE
        snapx_image_codec
        snapx_storage
        Qt6::Gui
    )
    add_test(NAME snow-shot-direct-capture-workflow-tests
        COMMAND snow-shot-direct-capture-workflow-tests)

    if(APPLE)
        add_executable(snow-shot-camera-shutter-sound-tests
            tests/camera_shutter_sound_tests.mm
            src/presentation/capture/camerashuttersound.cpp
            src/platform/macos/camerashuttersound.mm)
        target_include_directories(snow-shot-camera-shutter-sound-tests PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/capture")
        target_link_libraries(snow-shot-camera-shutter-sound-tests PRIVATE
            Qt6::Core "-framework AVFoundation" "-framework Foundation" objc)
        qt_add_resources(snow-shot-camera-shutter-sound-tests "snapx_shutter_audio_tests"
            PREFIX "/snapx"
            BASE "resources"
            FILES "${SNAPX_CAMERA_SHUTTER_AUDIO_SOURCE}")
        add_test(NAME snow-shot-camera-shutter-sound-tests
            COMMAND snow-shot-camera-shutter-sound-tests)
        set_tests_properties(snow-shot-camera-shutter-sound-tests PROPERTIES
            LABELS "unit" TIMEOUT 30)
    endif()

    add_executable(snow-shot-direct-capture-frame-tests tests/direct_capture_frame_tests.cpp)
    target_include_directories(snow-shot-direct-capture-frame-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/capture"
        "${SNAPX_CAPTURE_CRATES_DIR}/crates/capture-c/include"
        "${SNAPX_CAPTURE_CRATES_DIR}/crates/recording-c/include")
    target_link_libraries(snow-shot-direct-capture-frame-tests PRIVATE Qt6::Gui)
    add_test(NAME snow-shot-direct-capture-frame-tests COMMAND snow-shot-direct-capture-frame-tests)

    add_executable(snow-shot-direct-capture-native-tests
        tests/direct_capture_native_tests.cpp
        src/presentation/services/screenshotimagefileservice.cpp
        src/presentation/services/screenshotpdfexport.cpp
        src/presentation/capture/directcapturenative.cpp)
    snapx_alias_test_rust_ffi(snow-shot-direct-capture-native-tests
        snow_capture_target_screenshot
        snow_capture_desktop_session_capture
        snow_capture_desktop_session_create
        snow_capture_desktop_session_destroy
        snow_capture_frame_lease_release
        snow_capture_last_error_message
        snow_capture_screenshot_result_destroy
        snow_capture_screenshot_result_display_count
        snow_capture_screenshot_result_display_geometry
        snow_capture_screenshot_result_display_info
        snow_capture_screenshot_result_display_retain
        snow_capture_screenshot_result_focused_window_geometry
        snow_capture_screenshot_result_focused_window_info
        snow_capture_screenshot_result_focused_window_retain)
    target_include_directories(snow-shot-direct-capture-native-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/capture"
        "${SNAPX_CAPTURE_CRATES_DIR}/crates/capture-c/include"
        "${SNAPX_CAPTURE_CRATES_DIR}/crates/recording-c/include")
    target_link_libraries(snow-shot-direct-capture-native-tests PRIVATE snapx_storage
        snapx_image_codec Qt6::Gui)
    add_test(NAME snow-shot-direct-capture-native-tests COMMAND snow-shot-direct-capture-native-tests)

    if(WIN32)
        # Explicit opt-in: captures a visible fixture and its actual monitor.
        add_executable(snow-shot-direct-capture-native-smoke
            tests/direct_capture_native_smoke.cpp
            src/presentation/capture/directcapturenative.cpp)
        target_compile_definitions(snow-shot-direct-capture-native-smoke PRIVATE NOMINMAX)
        target_include_directories(snow-shot-direct-capture-native-smoke PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/capture"
            "${SNAPX_CAPTURE_CRATES_DIR}/crates/capture-c/include"
        "${SNAPX_CAPTURE_CRATES_DIR}/crates/recording-c/include")
        target_link_libraries(snow-shot-direct-capture-native-smoke PRIVATE
            Qt6::Widgets snapx_image_codec snow_capture_c snow_recording_c
            d3d11 dxgi dxguid dwmapi gdi32 ole32 oleaut32 runtimeobject
            user32 userenv winmm windowsapp ws2_32 advapi32 bcrypt psapi)
    endif()

    add_executable(snow-shot-capture-worker-tests
        tests/screenshot_capture_worker_tests.cpp
        include/snapx/presentation/screenshotcapturecoordinator.h
        src/presentation/capture/screenshotcapturecoordinator.cpp
        src/presentation/capture/screenshotcaptureworker.cpp
        src/presentation/capture/screenshotcapturepolicy.cpp
    )
    snapx_alias_test_rust_ffi(snow-shot-capture-worker-tests
        snow_capture_cancellation_token_cancel
        snow_capture_cancellation_token_create
        snow_capture_cancellation_token_destroy
        snow_capture_cursor_snapshot_create
        snow_capture_cursor_snapshot_destroy
        snow_capture_desktop_layout_count
        snow_capture_desktop_layout_destroy
        snow_capture_desktop_layout_display
        snow_capture_desktop_session_capture
        snow_capture_desktop_session_capture_with_layout
        snow_capture_desktop_session_create
        snow_capture_desktop_session_destroy
        snow_capture_desktop_session_layout_snapshot
        snow_capture_desktop_session_prepare
        snow_capture_desktop_session_refresh_layout
        snow_capture_desktop_session_reset_to_prepared
        snow_capture_desktop_session_state
        snow_capture_frame_lease_release
        snow_capture_last_error_message
        snow_capture_screenshot_result_composite_cursor
        snow_capture_screenshot_result_cursor_patch
        snow_capture_screenshot_result_destroy
        snow_capture_screenshot_result_display_count
        snow_capture_screenshot_result_display_geometry
        snow_capture_screenshot_result_display_info
        snow_capture_screenshot_result_display_retain
        snow_capture_screenshot_result_focused_window_geometry)
    target_include_directories(snow-shot-capture-worker-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/capture"
        "${SNAPX_CAPTURE_CRATES_DIR}/crates/capture-c/include"
        "${SNAPX_CAPTURE_CRATES_DIR}/crates/recording-c/include")
    target_link_libraries(snow-shot-capture-worker-tests PRIVATE snapx_storage Qt6::Gui)
    add_test(NAME snow-shot-capture-worker-tests COMMAND snow-shot-capture-worker-tests)

    if(WIN32)
        add_executable(snow-shot-capture-policy-tests
            tests/screenshot_capture_policy_tests.cpp
            src/presentation/capture/screenshotcapturepolicy.cpp)
        target_include_directories(snow-shot-capture-policy-tests PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/capture"
            "${SNAPX_CAPTURE_CRATES_DIR}/crates/capture-c/include")
        target_link_libraries(snow-shot-capture-policy-tests PRIVATE Qt6::Gui user32)
        add_test(NAME snow-shot-capture-policy-tests COMMAND snow-shot-capture-policy-tests)
        set_tests_properties(snow-shot-capture-policy-tests PROPERTIES
            LABELS "unit;windows" TIMEOUT 30
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

        add_executable(snow-shot-recapture-cursor-native-e2e-test
            tests/recapture_cursor_native_e2e_test.cpp
            include/snapx/presentation/screenshotcapturecoordinator.h
            src/presentation/capture/screenshotcapturecoordinator.cpp
            src/presentation/capture/screenshotcaptureworker.cpp
            src/presentation/capture/screenshotcapturepolicy.cpp
            src/platform/windows/windowchrome.cpp)
        target_compile_definitions(snow-shot-recapture-cursor-native-e2e-test PRIVATE NOMINMAX)
        target_include_directories(snow-shot-recapture-cursor-native-e2e-test PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/capture"
            "${SNAPX_CAPTURE_CRATES_DIR}/crates/capture-c/include")
        target_link_libraries(snow-shot-recapture-cursor-native-e2e-test PRIVATE
            snapx_storage Qt6::Widgets snow_capture_c
            d3d11 dxgi dxguid dwmapi gdi32 ole32 oleaut32 runtimeobject
            user32 userenv winmm windowsapp ws2_32 advapi32 bcrypt psapi)
        add_test(NAME snow-shot-recapture-cursor-native-e2e-test
                 COMMAND snow-shot-recapture-cursor-native-e2e-test --run-native)
        add_test(NAME snow-shot-recapture-cursor-movement-native-e2e-test
                 COMMAND snow-shot-recapture-cursor-native-e2e-test --run-native --move-during-refresh)
        add_test(NAME snow-shot-recapture-cursor-snapshot-native-e2e-test
                 COMMAND snow-shot-recapture-cursor-native-e2e-test --run-native --change-after-ready)
        add_test(NAME snow-shot-recapture-class-cursor-native-e2e-test
                 COMMAND snow-shot-recapture-cursor-native-e2e-test --run-native --native-target)
        add_test(NAME snow-shot-recapture-stock-crosshair-native-e2e-test
                 COMMAND snow-shot-recapture-cursor-native-e2e-test --run-native --native-target --stock-crosshair)
        add_test(NAME snow-shot-recapture-cursor-handover-movement-native-e2e-test
                 COMMAND snow-shot-recapture-cursor-native-e2e-test --run-native --native-target --move-after-handover)
        add_test(NAME snow-shot-recapture-cursor-hidden-native-e2e-test
                 COMMAND snow-shot-recapture-cursor-native-e2e-test --run-native --hide-overlay)
        add_test(NAME snow-shot-recapture-cursor-own-window-native-e2e-test
                 COMMAND snow-shot-recapture-cursor-native-e2e-test --run-native --same-thread)
        add_test(NAME snow-shot-recapture-cursor-unchanged-native-e2e-test
                 COMMAND snow-shot-recapture-cursor-native-e2e-test --run-native --same-thread --same-cursor)
        add_test(NAME snow-shot-recapture-cursor-own-hidden-native-e2e-test
                 COMMAND snow-shot-recapture-cursor-native-e2e-test --run-native --same-thread --hide-overlay)
        add_test(NAME snow-shot-recapture-cursor-own-titlebar-native-e2e-test
                 COMMAND snow-shot-recapture-cursor-native-e2e-test --run-native --same-thread --nonclient)
        set_tests_properties(snow-shot-recapture-cursor-native-e2e-test
            snow-shot-recapture-cursor-movement-native-e2e-test
            snow-shot-recapture-cursor-snapshot-native-e2e-test
            snow-shot-recapture-class-cursor-native-e2e-test
            snow-shot-recapture-stock-crosshair-native-e2e-test
            snow-shot-recapture-cursor-handover-movement-native-e2e-test
            snow-shot-recapture-cursor-hidden-native-e2e-test
            snow-shot-recapture-cursor-own-window-native-e2e-test
            snow-shot-recapture-cursor-unchanged-native-e2e-test
            snow-shot-recapture-cursor-own-hidden-native-e2e-test
            snow-shot-recapture-cursor-own-titlebar-native-e2e-test PROPERTIES
            LABELS "interactive;e2e;windows"
            RUN_SERIAL TRUE
            TIMEOUT 60
            ENVIRONMENT "QT_QPA_PLATFORM=windows")
    endif()

    add_executable(snow-shot-capture-workflow-tests
        tests/screenshot_capture_workflow_tests.cpp
        src/presentation/toolbar/screenshottoolbarpresentationstatefactory.cpp
        src/presentation/selector/screenshotselectorworkflow.cpp
        include/snapx/presentation/screenshotcapturedisplaymodelreconciler.h
        include/snapx/presentation/screenshotcapturestate.h
        include/snapx/presentation/screenshotcaptureworkflow.h
        include/snapx/presentation/screenshotcaptureworkflowports.h
        include/snapx/presentation/screenshotdisplaysession.h
        include/snapx/presentation/screenshotgeometry.h
        include/snapx/presentation/screenshotintelligentselectionmodel.h
        include/snapx/presentation/screenshotinteractionstate.h
        include/snapx/presentation/screenshotselectiongeometry.h
        include/snapx/presentation/screenshotselectionmodel.h
        include/snapx/presentation/screenshotselectionparams.h
        src/presentation/capture/screenshotcapturedisplaymodelreconciler.cpp
        src/presentation/capture/screenshotcaptureworkflow.cpp
        src/platform/windows/monitorgeometry.cpp
        src/presentation/core/screenshotgeometry.cpp
        src/presentation/core/screenshotintelligentselectionmodel.cpp
        src/presentation/core/screenshotinteractionstate.cpp
        src/presentation/selection/screenshotselectiongeometry.cpp
        src/presentation/selection/screenshotselectionmodel.cpp
        src/presentation/selection/screenshotselectionparams.cpp
    )
    target_include_directories(snow-shot-capture-workflow-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-capture-workflow-tests PRIVATE
        Qt6::Gui
        snow_draw_engine_qt_canvas
    )
    add_test(
        NAME snow-shot-capture-workflow-tests
        COMMAND snow-shot-capture-workflow-tests
    )

    add_executable(snow-shot-capture-input-blockers-tests
        tests/screenshot_capture_input_blockers_tests.cpp
        src/presentation/capture/screenshotcaptureinputblockers.h
    )
    target_link_libraries(snow-shot-capture-input-blockers-tests PRIVATE ant_design_qt Qt6::Widgets)
    snapx_import_offscreen_platform(snow-shot-capture-input-blockers-tests)
    add_test(NAME snow-shot-capture-input-blockers-tests
        COMMAND snow-shot-capture-input-blockers-tests)
    set_tests_properties(snow-shot-capture-input-blockers-tests PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-tool-command-workflow-tests
        tests/screenshot_tool_command_workflow_tests.cpp
        include/snapx/presentation/screenshotcapturestate.h
        include/snapx/presentation/screenshotdisplaysession.h
        include/snapx/presentation/screenshotgeometry.h
        include/snapx/presentation/screenshotintelligentselectionmodel.h
        include/snapx/presentation/screenshotinteractionstate.h
        include/snapx/presentation/screenshotselectiongeometry.h
        include/snapx/presentation/screenshotselectionmodel.h
        include/snapx/presentation/screenshotselectionparams.h
        include/snapx/presentation/screenshottoolcommandworkflow.h
        include/snapx/presentation/screenshottoolcommandworkflowports.h
        src/platform/windows/monitorgeometry.cpp
        src/presentation/core/screenshotgeometry.cpp
        src/presentation/core/screenshotintelligentselectionmodel.cpp
        src/presentation/core/screenshotinteractionstate.cpp
        src/presentation/selection/screenshotselectiongeometry.cpp
        src/presentation/selection/screenshotselectionmodel.cpp
        src/presentation/selection/screenshotselectionparams.cpp
        src/presentation/tools/screenshottoolcommandworkflow.cpp
    )
    target_include_directories(snow-shot-tool-command-workflow-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-tool-command-workflow-tests PRIVATE
        Qt6::Widgets
        snow_draw_engine_qt_canvas
    )
    add_test(
        NAME snow-shot-tool-command-workflow-tests
        COMMAND snow-shot-tool-command-workflow-tests
    )

    add_executable(snow-shot-smart-selection-transition-tests
        tests/screenshot_smart_selection_transition_tests.cpp
        include/snapx/presentation/screenshotsmartselectiontransition.h
        src/presentation/core/screenshotsmartselectiontransition.cpp
    )
    target_include_directories(snow-shot-smart-selection-transition-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-smart-selection-transition-tests PRIVATE
        Qt6::Core
    )
    add_test(
        NAME snow-shot-smart-selection-transition-tests
        COMMAND snow-shot-smart-selection-transition-tests
    )

    add_executable(snow-shot-multi-region-tests
        tests/screenshot_multi_region_tests.cpp
        src/presentation/core/screenshotsmartselectiontransition.cpp
        src/presentation/core/screenshotgeometry.cpp
        src/platform/windows/monitorgeometry.cpp
        src/presentation/core/screenshotinteractionstate.cpp
        src/presentation/selection/screenshotselectiongeometry.cpp
        src/presentation/selection/screenshotselectionmodel.cpp
        src/presentation/selection/screenshotselectionparams.cpp
        src/presentation/overlay/screenshotselectionshadowrenderer.cpp
        src/storage/persistedselectioncodec.cpp
    )
    target_include_directories(snow-shot-multi-region-tests PRIVATE include)
    target_compile_definitions(snow-shot-multi-region-tests PRIVATE SNAPX_BENCH_INTERNALS=1)
    target_link_libraries(snow-shot-multi-region-tests PRIVATE
        Qt6::Gui snow_draw_engine_qt_canvas ant_design_qt)
    if(WIN32)
        target_link_libraries(snow-shot-multi-region-tests PRIVATE user32)
    endif()
    snapx_import_offscreen_platform(snow-shot-multi-region-tests)
    add_test(NAME snow-shot-multi-region-tests COMMAND snow-shot-multi-region-tests)
    add_test(NAME snow-shot-region-overlay-input-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --region-input-only -platform offscreen)
    add_test(NAME snow-shot-region-snapping-rendering-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --region-snapping-only -platform offscreen)
    set_tests_properties(snow-shot-region-snapping-rendering-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-screenshot-magnifier-wheel-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --magnifier-wheel-only -platform offscreen)
    set_tests_properties(snow-shot-screenshot-magnifier-wheel-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    add_test(NAME snow-shot-screenshot-angle-wheel-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --angle-wheel-only -platform offscreen)
    set_tests_properties(snow-shot-screenshot-angle-wheel-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    add_test(NAME snow-shot-screenshot-bracket-wheel-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --bracket-wheel-only -platform offscreen)
    set_tests_properties(snow-shot-screenshot-bracket-wheel-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    set_tests_properties(snow-shot-region-overlay-input-tests PROPERTIES LABELS "unit")
    add_test(NAME snow-shot-independent-region-input-tests
        COMMAND snow-shot-screenshot-history-tests --independent-regions-only)
    set_tests_properties(snow-shot-independent-region-input-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "unit")
    add_test(NAME snow-shot-region-shape-input-tests COMMAND snow-shot-screenshot-history-tests --region-shapes-only)
    set_tests_properties(snow-shot-region-shape-input-tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "unit")
    set_tests_properties(snow-shot-multi-region-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}" LABELS "unit")

    add_executable(snow-shot-selection-geometry-tests
        tests/screenshot_selection_geometry_tests.cpp
        include/snapx/presentation/screenshotinteractionstate.h
        src/presentation/core/screenshotinteractionstate.cpp
        include/snapx/platform/windows/monitorgeometry.h
        include/snapx/presentation/historypinplacement.h
        include/snapx/presentation/screenshotgeometry.h
        include/snapx/presentation/screenshotresultcompositor.h
        include/snapx/presentation/screenshotselectionpin.h
        include/snapx/presentation/screenshotselectiongeometry.h
        include/snapx/presentation/screenshotselectionmodel.h
        include/snapx/presentation/screenshotselectionparams.h
        include/snapx/presentation/screenshotselectionshadowrenderer.h
        src/platform/windows/monitorgeometry.cpp
        src/presentation/core/screenshotgeometry.cpp
        src/presentation/overlay/screenshotselectionshadowrenderer.cpp
        src/presentation/selection/screenshotselectiongeometry.cpp
        src/presentation/selection/screenshotselectionmodel.cpp
        src/presentation/selection/screenshotselectionparams.cpp
        src/presentation/services/historypinplacement.cpp
        src/presentation/services/screenshotselectionpin.cpp
    )
    target_include_directories(snow-shot-selection-geometry-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-selection-geometry-tests PRIVATE
        snapx_storage
        snow_draw_engine_qt_canvas
        ant_design_qt
        Qt6::Gui
    )
    if(WIN32)
        target_link_libraries(snow-shot-selection-geometry-tests PRIVATE user32)
    endif()
    snapx_import_offscreen_platform(snow-shot-selection-geometry-tests)
    add_test(
        NAME snow-shot-selection-geometry-tests
        COMMAND snow-shot-selection-geometry-tests
    )
    set_tests_properties(snow-shot-selection-geometry-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    if(WIN32)
        # Re-runs the binary on the real Windows platform, where the native monitor query
        # inside historyPinDesktopUsesNativeMonitorRects executes; the offscreen pass
        # skips that query by design.
        add_test(
            NAME snow-shot-selection-geometry-windows-desktop-tests
            COMMAND snow-shot-selection-geometry-tests
        )
        set_tests_properties(snow-shot-selection-geometry-windows-desktop-tests PROPERTIES
            ENVIRONMENT
                "QT_QPA_PLATFORM=windows;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QWindowsIntegrationPlugin>"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
            LABELS "unit;windows"
        )
        add_test(NAME snow-shot-selection-geometry-windows-fractional-tests
            COMMAND snow-shot-selection-geometry-tests)
        set_tests_properties(snow-shot-selection-geometry-windows-fractional-tests PROPERTIES
            ENVIRONMENT
                "QT_QPA_PLATFORM=windows;QT_SCALE_FACTOR=1.5;QT_ENABLE_HIGHDPI_SCALING=1;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QWindowsIntegrationPlugin>"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
            LABELS "unit;windows"
        )
    endif()

    add_executable(snow-shot-selection-export-workflow-tests
        tests/screenshot_selection_export_workflow_tests.cpp
        include/snapx/presentation/screenshotclipboardservice.h
        include/snapx/presentation/screenshotselectionexportworkflow.h
        include/snapx/presentation/screenshotselectionexportworkflowports.h
        src/platform/windows/monitorgeometry.cpp
        src/presentation/core/screenshotgeometry.cpp
        src/presentation/selection/screenshotselectionexportworkflow.cpp
        src/presentation/selection/screenshotselectiongeometry.cpp
        src/presentation/selection/screenshotselectionmodel.cpp
        src/presentation/selection/screenshotselectionparams.cpp
        src/presentation/services/screenshotclipboardservice.cpp
    )
    target_include_directories(snow-shot-selection-export-workflow-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-selection-export-workflow-tests PRIVATE
        snapx_diagnostics
        snapx_image_codec
        snow_draw_engine_qt_canvas
        Qt6::Gui
    )
    if(WIN32)
        target_link_libraries(snow-shot-selection-export-workflow-tests PRIVATE user32)
    endif()
    add_test(NAME snow-shot-selection-export-workflow-tests
             COMMAND snow-shot-selection-export-workflow-tests)
    set_tests_properties(snow-shot-selection-export-workflow-tests PROPERTIES
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-screenshot-color-picker-tests
        tests/screenshot_color_picker_tests.cpp
        include/snapx/presentation/styles/thememanager.h
        src/presentation/services/screenshotcolorpickerwindow.cpp
        src/platform/windows/monitorgeometry.cpp
        src/presentation/core/screenshotgeometry.cpp
        src/presentation/styles/thememanager.cpp
        src/presentation/styles/themecolorscheme.cpp
    )
    snapx_link_macos_window_platform(snow-shot-screenshot-color-picker-tests)
    target_include_directories(snow-shot-screenshot-color-picker-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-screenshot-color-picker-tests PRIVATE
        snapx_storage snow_draw_engine_qt_canvas ant_design_qt Qt6::Widgets
    )
    snapx_import_offscreen_platform(snow-shot-screenshot-color-picker-tests)
    if(APPLE)
        set_source_files_properties(tests/screenshot_color_picker_tests.cpp
            PROPERTIES LANGUAGE OBJCXX)
        target_link_libraries(snow-shot-screenshot-color-picker-tests PRIVATE "-framework AppKit")
        add_test(NAME snow-shot-macos-color-picker-animation-native-tests
            COMMAND snow-shot-screenshot-color-picker-tests --magnifier-animation-only -platform cocoa)
        set_tests_properties(snow-shot-macos-color-picker-animation-native-tests PROPERTIES
            LABELS "interactive;macos" RUN_SERIAL TRUE TIMEOUT 30)
    endif()
    add_test(NAME snow-shot-screenshot-color-picker-tests
        COMMAND snow-shot-screenshot-color-picker-tests)
    set_tests_properties(snow-shot-screenshot-color-picker-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-screenshot-history-tests
        tests/screenshot_history_tests.cpp
        src/presentation/overlay/screenshotoverlayinteractionadapter.cpp
        src/presentation/selector/screenshotselectorworkflow.cpp
        src/presentation/capture/directcapturehistory.cpp
        include/snapx/presentation/screenshothistoryservice.h
        include/snapx/presentation/screenshotdisplaysession.h
        include/snapx/presentation/screenshotgeometry.h
        include/snapx/presentation/screenshotintelligentselectionmodel.h
        include/snapx/presentation/screenshotinteractionstate.h
        include/snapx/presentation/screenshotoverlayinputhandler.h
        include/snapx/presentation/screenshotoverlayshortcutcontroller.h
        include/snapx/presentation/screenshotshortcutexitconfirmation.h
        include/snapx/presentation/screenshotselectiongeometry.h
        include/snapx/presentation/screenshotselectionmodel.h
        include/snapx/presentation/screenshotselectionparams.h
        src/presentation/services/screenshothistoryservice.cpp
        src/presentation/services/screenshotimagefileservice.cpp
        src/presentation/services/screenshotpdfexport.cpp
        src/presentation/services/screenshotshortcutexitconfirmation.cpp
        src/platform/windows/monitorgeometry.cpp
        src/presentation/core/screenshotgeometry.cpp
        src/presentation/core/screenshotintelligentselectionmodel.cpp
        src/presentation/core/screenshotinteractionstate.cpp
        src/presentation/overlay/screenshotoverlayinputhandler.cpp
        src/presentation/overlay/screenshotoverlayshortcutcontroller.cpp
        src/presentation/selection/screenshotselectiongeometry.cpp
        src/presentation/selection/screenshotselectionmodel.cpp
        src/presentation/selection/screenshotselectionparams.cpp
    )
    target_include_directories(snow-shot-screenshot-history-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/image"
    )
    target_link_libraries(snow-shot-screenshot-history-tests PRIVATE
        snow_draw_engine_qt_canvas
        snapx_image_codec
        snapx_window_shortcuts
        ant_design_qt
        Qt6::Widgets
    )
    add_test(
        NAME snow-shot-screenshot-history-tests
        COMMAND snow-shot-screenshot-history-tests
    )
    add_test(
        NAME snow-shot-direct-capture-history-tests
        COMMAND snow-shot-screenshot-history-tests --direct-capture-only
    )
    add_test(
        NAME snow-shot-history-metadata-lifecycle-tests
        COMMAND snow-shot-screenshot-history-tests --history-metadata-lifecycle-only
    )
    add_test(
        NAME snow-shot-selection-border-resize-tests
        COMMAND snow-shot-screenshot-history-tests --selection-border-resize-only
    )
    add_test(NAME snow-shot-selection-aspect-ratio-confirmation-tests
        COMMAND snow-shot-screenshot-history-tests --selection-aspect-ratio-only)
    add_test(NAME snow-shot-screenshot-eraser-wheel-tests
        COMMAND snow-shot-screenshot-history-tests --eraser-wheel-only -platform offscreen)
    set_tests_properties(snow-shot-screenshot-eraser-wheel-tests PROPERTIES LABELS "unit" TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-smart-selection-wheel-tests
        COMMAND snow-shot-screenshot-history-tests --smart-selection-wheel-only -platform offscreen)
    set_tests_properties(snow-shot-smart-selection-wheel-tests PROPERTIES LABELS "unit" TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    snapx_import_offscreen_platform(snow-shot-screenshot-history-tests)
    add_test(NAME snow-shot-select-all-screens-shortcut-tests
        COMMAND snow-shot-screenshot-history-tests --select-all-screens-only -platform offscreen)
    set_tests_properties(snow-shot-select-all-screens-shortcut-tests PROPERTIES
        LABELS "unit" TIMEOUT 60 SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-previous-selection-shortcut-tests
        COMMAND snow-shot-screenshot-history-tests --previous-selection-only -platform offscreen)
    set_tests_properties(snow-shot-previous-selection-shortcut-tests PROPERTIES
        LABELS "unit" TIMEOUT 60 SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(
        NAME snow-shot-screenshot-completion-gesture-tests
        COMMAND snow-shot-screenshot-history-tests --completion-gestures-only
    )
    add_test(NAME snow-shot-smart-selection-shortcut-tests
        COMMAND snow-shot-screenshot-history-tests --intelligent-selection-target-shortcut-only)
    set_tests_properties(snow-shot-smart-selection-shortcut-tests PROPERTIES LABELS "unit" TIMEOUT 30)
    set_tests_properties(
        snow-shot-direct-capture-history-tests
        snow-shot-history-metadata-lifecycle-tests
        snow-shot-selection-border-resize-tests
        snow-shot-selection-aspect-ratio-confirmation-tests
        snow-shot-screenshot-completion-gesture-tests
        snow-shot-smart-selection-shortcut-tests
        PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    add_test(
        NAME snow-shot-screenshot-shortcut-priority-tests
        COMMAND snow-shot-screenshot-history-tests --shortcut-input-only
    )
    add_test(NAME snow-shot-global-screenshot-shortcut-tests
        COMMAND snow-shot-screenshot-history-tests --global-screenshot-shortcuts-only -platform offscreen)
    set_tests_properties(snow-shot-global-screenshot-shortcut-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-screenshot-exit-confirmation-tests
        COMMAND snow-shot-screenshot-history-tests --shortcut-exit-confirmation-only -platform offscreen)
    set_tests_properties(snow-shot-screenshot-exit-confirmation-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-right-click-reselection-tests
        COMMAND snow-shot-screenshot-history-tests --right-click-reselection-only -platform offscreen)
    set_tests_properties(snow-shot-right-click-reselection-tests PROPERTIES
        LABELS "unit" TIMEOUT 60 SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(
        NAME snow-shot-intelligent-selection-cursor-shortcut-tests
        COMMAND snow-shot-screenshot-history-tests
                --intelligent-selection-cursor-shortcut-only
    )
    add_test(NAME snow-shot-screenshot-cursor-shortcut-tests
        COMMAND snow-shot-screenshot-history-tests --cursor-shortcuts-only -platform offscreen)
    set_tests_properties(snow-shot-screenshot-cursor-shortcut-tests PROPERTIES
        LABELS "unit"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    add_test(
        NAME snow-shot-canvas-color-sampling-tests
        COMMAND snow-shot-screenshot-history-tests --canvas-color-sampling-only
    )
    set_tests_properties(
        snow-shot-screenshot-history-tests
        snow-shot-screenshot-shortcut-priority-tests
        snow-shot-intelligent-selection-cursor-shortcut-tests
        snow-shot-canvas-color-sampling-tests
        PROPERTIES
        ENVIRONMENT
            "QT_QPA_PLATFORM=$<IF:$<BOOL:${WIN32}>,windows,offscreen>"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    if(SNAPX_WORKSPACE_BUILD_BENCHMARKS)
        add_executable(snow-shot-scrolling-preview-benchmark
            tests/scrolling_preview_benchmark.cpp
            include/snapx/presentation/screenshotscrollingtypes.h
            include/snapx/presentation/screenshotscrollingthumbnailwidget.h
            src/presentation/capture/screenshotscrollingthumbnailwidget.cpp
        )
        target_compile_definitions(snow-shot-scrolling-preview-benchmark PRIVATE
            SNAPX_BENCH_INTERNALS=1
        )
        target_include_directories(snow-shot-scrolling-preview-benchmark PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
        )
        target_link_libraries(snow-shot-scrolling-preview-benchmark PRIVATE
            snow_canvas_image
            ant_design_qt
            Qt6::Widgets
        )
        snapx_import_offscreen_platform(snow-shot-scrolling-preview-benchmark)

        add_executable(snow-shot-scrolling-result-async-benchmark
            tests/scrolling_result_async_benchmark.cpp
        )
        target_include_directories(snow-shot-scrolling-result-async-benchmark PRIVATE
            "${SNAPX_CAPTURE_CRATES_DIR}/crates/stitch-images-c/include"
        )
        target_link_libraries(snow-shot-scrolling-result-async-benchmark PRIVATE
            snow_stitch_images_c
            snapx_image_codec
            Qt6::Widgets
        )
        if(WIN32)
            target_link_libraries(snow-shot-scrolling-result-async-benchmark PRIVATE
                Ntdll
                Ws2_32
            )
        endif()
    endif()

    # This test is intentionally Qt-free; swap in the Qt-free dialog guard so
    # linking the guard does not add a Qt runtime dependency.
    set_property(DIRECTORY PROPERTY LINK_LIBRARIES snow_test_cli_guard_native)
    add_executable(snow-shot-latest-frame-mailbox-tests
        tests/latest_frame_mailbox_tests.cpp
        src/presentation/capture/latestframemailbox.h
    )
    set_property(DIRECTORY PROPERTY LINK_LIBRARIES snow_test_cli_guard_qt)
    target_include_directories(snow-shot-latest-frame-mailbox-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    add_test(
        NAME snow-shot-latest-frame-mailbox-tests
        COMMAND snow-shot-latest-frame-mailbox-tests
    )

    add_executable(snow-shot-scrolling-capture-cadence-tests
        tests/scrolling_capture_cadence_tests.cpp
        src/presentation/capture/adaptivescrollingcapturecadence.h
    )
    add_executable(snow-shot-scrolling-selection-movement-tests
        tests/scrolling_selection_movement_tests.cpp)
    target_include_directories(snow-shot-scrolling-selection-movement-tests PRIVATE include src)
    target_link_libraries(snow-shot-scrolling-selection-movement-tests PRIVATE Qt6::Core Qt6::Gui)
    add_test(NAME snow-shot-scrolling-selection-movement-tests
        COMMAND snow-shot-scrolling-selection-movement-tests)

    add_executable(snow-shot-scrolling-auto-scroll-tests
        tests/scrolling_auto_scroll_tests.cpp
        src/platform/windows/scrollinput.cpp
    )
    target_include_directories(snow-shot-scrolling-auto-scroll-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-scrolling-auto-scroll-tests PRIVATE Qt6::Core Qt6::Gui)
    add_test(NAME snow-shot-scrolling-auto-scroll-tests
        COMMAND snow-shot-scrolling-auto-scroll-tests)
    target_include_directories(snow-shot-scrolling-capture-cadence-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    add_test(
        NAME snow-shot-scrolling-capture-cadence-tests
        COMMAND snow-shot-scrolling-capture-cadence-tests
    )

    add_executable(snow-shot-screenshot-canvas-renderer-tests
        tests/screenshot_canvas_renderer_tests.cpp
        tests/screenshot_session_input_cleanup_tests.cpp
        tests/screenshot_overlay_input_tests.cpp
        tests/screenshot_selection_effect_editor_tests.cpp
        src/presentation/overlay/screenshotoverlayinputhandler.cpp
        src/presentation/overlay/screenshotoverlayinteractionadapter.cpp
        src/presentation/overlay/screenshotoverlayshortcutcontroller.cpp
        include/snapx/presentation/screenshotoverlayshortcutcontroller.h
        src/presentation/selection/screenshotselectioneditworkflow.cpp
        src/presentation/selection/screenshotselectionsettingsstore.cpp
        tests/screenshot_cursor_tests.cpp
        src/presentation/services/screenshotsourceimagecomposer.cpp
        src/presentation/services/screenshotimagefileservice.cpp
        src/presentation/services/screenshotpdfexport.cpp
        include/snapx/presentation/screenshothistoryservice.h
        src/presentation/capture/directcapturehistory.cpp
        src/presentation/services/screenshothistoryservice.cpp
        src/presentation/core/screenshotintelligentselectionmodel.cpp
        src/presentation/core/screenshotinteractionstate.cpp
        include/snapx/presentation/screenshotocrtextlayer.h
        include/snapx/presentation/screenshotmessageservice.h
        include/snapx/presentation/screenshotoverlaywindow.h
        include/snapx/presentation/screenshotoverlaypool.h
        include/snapx/presentation/screenshotscrollingtypes.h
        include/snapx/presentation/screenshotscrollingthumbnailwidget.h
        src/presentation/capture/screenshotscrollingthumbnailwidget.cpp
        src/presentation/capture/screenshotcapturedisplaymodelreconciler.cpp
        src/presentation/core/screenshotcanvastoolstyles.cpp
        src/platform/windows/monitorgeometry.cpp
        src/presentation/core/screenshotgeometry.cpp
        src/presentation/selection/screenshotselectiongeometry.cpp
        src/presentation/selection/screenshotselectionmodel.cpp
        src/presentation/selection/screenshotselectionparams.cpp
        src/presentation/ocr/screenshotocrtextlayout.cpp
        src/presentation/overlay/screenshotcanvasrenderer.cpp
        src/presentation/overlay/screenshotselectionshadowrenderer.cpp
        src/presentation/overlay/screenshotoverlaycanvaspresenter.cpp
        src/presentation/overlay/screenshotoverlayframepresenter.cpp
        src/presentation/overlay/screenshotoverlayframepresenter.h
        src/presentation/overlay/screenshotoverlaycanvaswidget.cpp
        src/presentation/overlay/screenshotoverlaypool.cpp
        src/presentation/overlay/screenshotoverlaywindow.cpp
        src/presentation/services/screenshotmessageservice.cpp
        include/snapx/presentation/styles/thememanager.h
        src/presentation/styles/thememanager.cpp
        src/presentation/styles/themecolorscheme.cpp
        src/presentation/ocr/screenshotocrpresentation.cpp
        src/presentation/ocr/screenshotocrvisuals.cpp
        src/presentation/ocr/screenshottabledocument.cpp
    )
    if(SNAPX_WORKSPACE_BUILD_BENCHMARKS)
        target_sources(snow-shot-screenshot-canvas-renderer-tests PRIVATE
            tests/screenshot_cursor_performance_benchmark.cpp)
        target_compile_definitions(snow-shot-screenshot-canvas-renderer-tests PRIVATE
            SNAPX_CURSOR_BENCHMARK=1)
        target_sources(snow-shot-screenshot-canvas-renderer-tests PRIVATE
            tests/screenshot_ocr_highlighting_performance_benchmark.cpp)
        target_compile_definitions(snow-shot-screenshot-canvas-renderer-tests PRIVATE
            SNAPX_OCR_HIGHLIGHTING_BENCHMARK=1)
        add_test(NAME snow-shot-ocr-highlighting-performance-benchmark
            COMMAND snow-shot-screenshot-canvas-renderer-tests --ocr-highlighting-benchmark -platform offscreen)
        set_tests_properties(snow-shot-ocr-highlighting-performance-benchmark PROPERTIES
            LABELS "benchmark" TIMEOUT 120
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
        if(WIN32)
            target_link_libraries(snow-shot-screenshot-canvas-renderer-tests PRIVATE Psapi)
        endif()
        add_test(NAME snow-shot-screenshot-cursor-benchmark
            COMMAND snow-shot-screenshot-canvas-renderer-tests --cursor-benchmark -platform offscreen)
        set_tests_properties(snow-shot-screenshot-cursor-benchmark PROPERTIES LABELS "benchmark")
    endif()
    add_test(NAME snow-shot-screenshot-cursor-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --cursor-only -platform offscreen)
    add_test(NAME snow-shot-magnifier-image-source-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --magnifier-only -platform offscreen)
    set_tests_properties(snow-shot-magnifier-image-source-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    set_tests_properties(snow-shot-screenshot-cursor-tests PROPERTIES LABELS "unit")
    add_test(NAME snow-shot-selection-shortcut-hint-stages-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --shortcut-hints-only -platform offscreen)
    set_tests_properties(snow-shot-selection-shortcut-hint-stages-tests PROPERTIES LABELS "unit")
    add_test(NAME snow-shot-selection-effect-editor-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --selection-effect-editors-only -platform offscreen)
    set_tests_properties(snow-shot-selection-effect-editor-tests PROPERTIES LABELS "unit")
    add_test(NAME snow-shot-selection-effect-preview-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --selection-effect-preview-only -platform offscreen)
    set_tests_properties(snow-shot-selection-effect-preview-tests PROPERTIES LABELS "unit")
    snapx_link_macos_window_platform(snow-shot-screenshot-canvas-renderer-tests)
    target_include_directories(snow-shot-screenshot-canvas-renderer-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_compile_definitions(snow-shot-screenshot-canvas-renderer-tests PRIVATE
        SNAPX_BENCH_INTERNALS=1
    )
    target_link_libraries(snow-shot-screenshot-canvas-renderer-tests PRIVATE
        snapx_diagnostics
        ant_design_qt
        Qt6::Widgets
        Qt6::GuiPrivate
        snapx_storage
        snapx_window_shortcuts
        snow_draw_engine_qt_canvas
    )
    add_test(
        NAME snow-shot-screenshot-canvas-renderer-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests
    )
    add_test(NAME snow-shot-screenshot-guide-preferences-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --screenshot-ui-preferences)
    add_test(NAME snow-shot-screenshot-guide-rendering-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --guide-rendering-only -platform offscreen)
    set_tests_properties(snow-shot-screenshot-guide-rendering-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-overlay-text-wrap-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --text-wrap-only -platform offscreen)
    set_tests_properties(snow-shot-overlay-text-wrap-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-direct-capture-history-rendering-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --direct-capture-history-rendering)
    add_test(NAME snow-shot-pinned-filter-reference-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --pinned-filter-reference-only -platform offscreen)
    add_test(NAME snow-shot-fractional-dpi-rendering-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --fractional-dpi)
    add_test(NAME snow-shot-pinned-result-scaling-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --pinned-result-scaling -platform offscreen)
    set_tests_properties(snow-shot-pinned-result-scaling-tests PROPERTIES
        LABELS "unit"
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    set_tests_properties(snow-shot-fractional-dpi-rendering-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    add_test(NAME snow-shot-scrolling-overlay-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --scrolling-overlay -platform offscreen)
    if(WIN32)
        add_test(NAME snow-shot-scrolling-overlay-native-tests
            COMMAND snow-shot-screenshot-canvas-renderer-tests --scrolling-overlay -platform windows)
        set_tests_properties(snow-shot-scrolling-overlay-native-tests PROPERTIES
            LABELS "interactive;windows" RUN_SERIAL TRUE TIMEOUT 60
            ENVIRONMENT "QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QWindowsIntegrationPlugin>"
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()
    add_test(NAME snow-shot-overlay-safe-area-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --overlay-safe-area -platform offscreen)
    add_test(NAME snow-shot-overlay-window-shadow-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --window-shadow-only -platform offscreen)
    set_tests_properties(snow-shot-overlay-window-shadow-tests PROPERTIES LABELS "unit")
    add_test(NAME snow-shot-overlay-boundary-input-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --overlay-boundary-input -platform offscreen)
    set_tests_properties(snow-shot-overlay-boundary-input-tests PROPERTIES
        LABELS "unit" SNOW_TEST_CROSS_PLATFORM TRUE TIMEOUT 60)
    foreach(_overlay_boundary_dpr IN ITEMS 1.25 1.5 1.75 2)
        set(_overlay_boundary_test "snow-shot-overlay-boundary-input-dpr${_overlay_boundary_dpr}-tests")
        add_test(NAME ${_overlay_boundary_test}
            COMMAND snow-shot-screenshot-canvas-renderer-tests --overlay-boundary-input -platform offscreen)
        set_tests_properties(${_overlay_boundary_test} PROPERTIES
            LABELS "unit" SNOW_TEST_CROSS_PLATFORM TRUE TIMEOUT 60
            ENVIRONMENT "QT_SCALE_FACTOR=${_overlay_boundary_dpr};${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endforeach()
    add_test(NAME snow-shot-overlay-backing-store-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --overlay-backing-store-only -platform offscreen)
    add_test(NAME snow-shot-overlay-backing-store-dpr2-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --overlay-backing-store-only -platform offscreen)
    set_tests_properties(snow-shot-overlay-backing-store-tests
        snow-shot-overlay-backing-store-dpr2-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    set_tests_properties(snow-shot-overlay-backing-store-dpr2-tests PROPERTIES
        ENVIRONMENT "QT_SCALE_FACTOR=2")
    if(APPLE)
        target_sources(snow-shot-screenshot-canvas-renderer-tests PRIVATE
            ../cmake/test-support/macos_native_input.mm)
        target_include_directories(snow-shot-screenshot-canvas-renderer-tests PRIVATE
            ../cmake/test-support)
        add_test(NAME snow-shot-macos-overlay-window-shadow-native-tests
            COMMAND snow-shot-screenshot-canvas-renderer-tests --window-shadow-only -platform cocoa)
        set_tests_properties(snow-shot-macos-overlay-window-shadow-native-tests PROPERTIES
            LABELS "interactive;macos" RUN_SERIAL TRUE TIMEOUT 30)
        add_test(NAME snow-shot-macos-overlay-boundary-input-native-tests
            COMMAND snow-shot-screenshot-canvas-renderer-tests --overlay-boundary-input -platform cocoa)
        set_tests_properties(snow-shot-macos-overlay-boundary-input-native-tests PROPERTIES
            LABELS "interactive;macos" RUN_SERIAL TRUE SKIP_RETURN_CODE 77 TIMEOUT 30)
    endif()
    set_tests_properties(snow-shot-scrolling-overlay-tests PROPERTIES LABELS "unit")
    add_test(NAME snow-shot-overlay-close-release-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --close-release-only -platform offscreen)
    set_tests_properties(snow-shot-direct-capture-history-rendering-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    add_test(
        NAME snow-shot-ocr-canvas-renderer-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --ocr-presentation
    )
    add_test(NAME snow-shot-ocr-line-box-rendering-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --ocr-line-box-rendering-only
            -platform offscreen)
    add_test(NAME snow-shot-ocr-renderer-reset-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --ocr-reset-only -platform offscreen)
    add_test(NAME snow-shot-session-input-cleanup-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --session-input-cleanup-only -platform offscreen)
    set_tests_properties(snow-shot-session-input-cleanup-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-ocr-renderer-reset-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-ocr-line-box-rendering-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 90
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(
        NAME snow-shot-overlay-pool-prewarm-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --overlay-pool-prewarm
    )
    set_tests_properties(
        snow-shot-screenshot-canvas-renderer-tests
        snow-shot-screenshot-guide-preferences-tests
        snow-shot-screenshot-guide-rendering-tests
        snow-shot-overlay-text-wrap-tests
        snow-shot-overlay-pool-prewarm-tests
        PROPERTIES
        ENVIRONMENT
            "QT_QPA_PLATFORM=offscreen"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    set_tests_properties(snow-shot-ocr-canvas-renderer-tests PROPERTIES
        ENVIRONMENT
            "QT_QPA_PLATFORM=offscreen"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    if(WIN32)
        add_test(
            NAME snow-shot-overlay-native-surface-retirement-test
            COMMAND snow-shot-screenshot-canvas-renderer-tests
                --overlay-native-surface-retirement
        )
        set_tests_properties(snow-shot-overlay-native-surface-retirement-test PROPERTIES
            LABELS "e2e;interactive;windows"
            RUN_SERIAL TRUE
            ENVIRONMENT
                "QT_QPA_PLATFORM=windows;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QWindowsIntegrationPlugin>"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    endif()

    add_executable(snow-shot-overlay-frame-presenter-tests
        tests/screenshot_overlay_frame_presenter_tests.cpp
        src/presentation/overlay/screenshotoverlayframepresenter.cpp
        src/presentation/overlay/screenshotoverlayframepresenter.h
    )
    target_include_directories(snow-shot-overlay-frame-presenter-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/overlay"
    )
    target_compile_definitions(snow-shot-overlay-frame-presenter-tests PRIVATE
        SNAPX_BENCH_INTERNALS=1
    )
    target_link_libraries(snow-shot-overlay-frame-presenter-tests PRIVATE
        Qt6::Widgets
    )
    snapx_import_offscreen_platform(snow-shot-overlay-frame-presenter-tests)
    add_test(
        NAME snow-shot-overlay-frame-presenter-tests
        COMMAND snow-shot-overlay-frame-presenter-tests
    )
    set_tests_properties(snow-shot-overlay-frame-presenter-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    if(WIN32)
        target_link_libraries(snow-shot-overlay-frame-presenter-tests PRIVATE dwmapi)
        add_test(
            NAME snow-shot-overlay-frame-presenter-native-reveal-test
            COMMAND snow-shot-overlay-frame-presenter-tests --native-reveal
        )
        set_tests_properties(snow-shot-overlay-frame-presenter-native-reveal-test PROPERTIES
            LABELS "e2e;interactive;windows"
            RUN_SERIAL TRUE
            ENVIRONMENT
                "QT_QPA_PLATFORM=windows;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QWindowsIntegrationPlugin>"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    endif()

    add_executable(snow-shot-pinned-geometry-mapping-tests
        tests/screenshot_pinned_geometry_mapping_tests.cpp)
    target_include_directories(snow-shot-pinned-geometry-mapping-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/pinned")
    target_link_libraries(snow-shot-pinned-geometry-mapping-tests PRIVATE Qt6::Core)
    add_test(NAME snow-shot-pinned-geometry-mapping-tests COMMAND snow-shot-pinned-geometry-mapping-tests)
    set_tests_properties(snow-shot-pinned-geometry-mapping-tests PROPERTIES
        LABELS "unit" SNOW_TEST_CROSS_PLATFORM TRUE)

    add_executable(snow-shot-pinned-shake-detector-tests
        tests/screenshot_pinned_shake_detector_tests.cpp)
    target_include_directories(snow-shot-pinned-shake-detector-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/pinned")
    target_link_libraries(snow-shot-pinned-shake-detector-tests PRIVATE Qt6::Core)
    add_test(NAME snow-shot-pinned-shake-detector-tests COMMAND snow-shot-pinned-shake-detector-tests)
    set_tests_properties(snow-shot-pinned-shake-detector-tests PROPERTIES
        LABELS "unit" SNOW_TEST_CROSS_PLATFORM TRUE)

    add_executable(snow-shot-pinned-resize-geometry-tests
        tests/screenshot_pinned_resize_geometry_tests.cpp
        src/presentation/pinned/screenshotpinnedresizegeometry.cpp
    )
    target_include_directories(snow-shot-pinned-resize-geometry-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/pinned"
    )
    target_link_libraries(snow-shot-pinned-resize-geometry-tests PRIVATE
        Qt6::Core
    )
    add_test(
        NAME snow-shot-pinned-resize-geometry-tests
        COMMAND snow-shot-pinned-resize-geometry-tests
    )

    add_executable(snow-shot-pinned-native-geometry-controller-tests
        tests/screenshot_pinned_native_geometry_controller_tests.cpp
        src/presentation/pinned/screenshotpinnednativegeometrycontroller.cpp
        src/presentation/pinned/screenshotpinnedresizegeometry.cpp
    )
    target_include_directories(snow-shot-pinned-native-geometry-controller-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/pinned"
    )
    target_link_libraries(snow-shot-pinned-native-geometry-controller-tests PRIVATE
        Qt6::Core
    )
    add_test(
        NAME snow-shot-pinned-native-geometry-controller-tests
        COMMAND snow-shot-pinned-native-geometry-controller-tests
    )

    add_executable(snow-shot-pinned-restore-geometry-tests
        tests/screenshot_pinned_restore_geometry_tests.cpp
        src/presentation/pinned/screenshotpinnedrestoregeometry.cpp
    )
    target_include_directories(snow-shot-pinned-restore-geometry-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/pinned"
    )
    target_link_libraries(snow-shot-pinned-restore-geometry-tests PRIVATE
        Qt6::Core
    )
    add_test(
        NAME snow-shot-pinned-restore-geometry-tests
        COMMAND snow-shot-pinned-restore-geometry-tests
    )

    add_executable(snow-shot-pinned-window-tests
        tests/spreadsheet_open_test_support.h
        ${SNAPX_IMAGE_EDITING_SOURCES}
        tests/imageediting_tests.cpp
        tests/imageediting_import_tests.cpp
        tests/imageediting_canvas_tests.cpp
        tests/imageediting_document_tests.cpp
        tests/imageediting_translation_tests.cpp
        tests/imageediting_branch_tests.cpp
        tests/imageediting_lifetime_tests.cpp
        tests/imageediting_close_tests.cpp
        tests/imageediting_source_tests.cpp
        tests/imageediting_smart_erase_tests.cpp
        tests/imageediting_save_tests.cpp
        tests/imageediting_pin_tests.cpp
        src/presentation/capture/screenshotscrollingpipeline.cpp
        src/presentation/services/screenshotexportscrollingsource.cpp
        src/presentation/services/screenshotmanualsave.cpp
        src/presentation/services/pinnedtextstylecapture.cpp
        src/app/mcp/mcppinnedstate.cpp
        tests/screenshot_pinned_hide_to_top_tests.cpp
        src/presentation/services/screenshotfilepinbatch.cpp
        tests/screenshot_pinned_window_tests.cpp
        tests/original_image_translation_tests.cpp
        include/snapx/presentation/components/pathinput.h
        src/presentation/components/pathinput.cpp
        include/snapx/presentation/screenshotsavepreviewcanvas.h
        src/presentation/services/imageexporteditor.cpp
        src/presentation/services/screenshotsaveasfiledialog.cpp
        src/presentation/services/screenshotsavefooter.h
        src/presentation/services/screenshotsavefooter.cpp
        src/presentation/services/screenshotsaveresult.h
        src/presentation/services/screenshotsaveresult.cpp
        src/presentation/services/screenshotsaveexportpipeline.cpp
        src/presentation/services/screenshotsavepreviewcanvas.cpp
        src/platform/physicalcursor.cpp
        include/snapx/presentation/screenshotfloatingtoolpalettewindow.h
        include/snapx/presentation/screenshotcanvascolorsampler.h
        include/snapx/presentation/screenshotcanvascolorsamplerwindow.h
        include/snapx/presentation/languagemanager.h
        include/snapx/presentation/screenshotpinnededitcontroller.h
        include/snapx/presentation/screenshotpinnedwindow.h
        include/snapx/presentation/pinnedwindowgroupmanager.h
        include/snapx/presentation/screenshotrecognitionsessioncontroller.h
        include/snapx/presentation/screenshotrecognitionwindow.h
        include/snapx/presentation/screenshottableeditor.h
        include/snapx/presentation/screenshotmessageservice.h
        include/snapx/presentation/screenshotselectiongeometry.h
        include/snapx/presentation/screenshotselectionmodel.h
        include/snapx/presentation/screenshotselectionparams.h
        include/snapx/presentation/screenshottoolpalette.h
        include/snapx/presentation/screenshottoolpalettehost.h
        include/snapx/presentation/styles/thememanager.h
        src/presentation/components/icons/icons.cpp
        src/platform/windows/monitorgeometry.cpp
        src/presentation/core/screenshotgeometry.cpp
        src/presentation/core/screenshotcanvastoolstyles.cpp
        src/presentation/core/screenshotstylebinding.cpp
        src/presentation/ocr/screenshotocrpresentation.cpp
        src/presentation/ocr/screenshotocrvisuals.cpp
        src/presentation/ocr/screenshotocrtexteditingsession.cpp
        src/presentation/ocr/screenshotocrtexttransform.cpp
        src/presentation/ocr/screenshottableconversioncontroller.cpp
        include/snapx/presentation/screenshottableconversioncontroller.h
        src/presentation/ocr/screenshotrecognitionsessioncontroller.cpp
        src/presentation/ocr/screenshotocrlayout.cpp
        src/presentation/ocr/screenshotrecognitionwindow.cpp
        src/presentation/ocr/screenshottabledocument.cpp
        src/presentation/ocr/screenshottableeditor.cpp
        src/presentation/ocr/screenshotocrtextlayout.cpp
        src/presentation/overlay/screenshotcanvasrenderer.cpp
        src/presentation/overlay/screenshotselectionshadowrenderer.cpp
        src/presentation/services/screenshotcanvascolorsampler.cpp
        src/presentation/services/screenshotcanvascolorsamplerwindow.cpp
        src/presentation/services/screenshotclipboardcontent.cpp
    src/presentation/services/screenshotclipboardplacement.cpp
    src/presentation/services/screenshotclipboardappearance.cpp
        src/presentation/services/pinnedcolorswatch.cpp
        src/presentation/services/screenshotclipboarddibdecoder_avx2.cpp
        src/presentation/services/screenshotclipboardservice.cpp
        src/presentation/services/screenshotimagefileservice.cpp
        src/presentation/services/screenshotdocumentexport.cpp
    src/presentation/ocr/screenshotrecognizeddocument.cpp
    src/presentation/services/screenshotrecognitionfileexport.cpp
        src/presentation/services/screenshotpdfexport.cpp
        src/presentation/services/screenshotmessageservice.cpp
        src/presentation/selection/screenshotselectiongeometry.cpp
        src/presentation/selection/screenshotselectionmodel.cpp
        src/presentation/selection/screenshotselectionparams.cpp
        src/presentation/pinned/screenshotpinnededitcontroller.cpp
        include/snapx/presentation/screenshotexportcoordinator.h
        src/presentation/services/screenshotexportartifact.cpp
        src/presentation/services/screenshotexportpinnedsource.cpp
        src/presentation/ocr/screenshotrecognitionimage.cpp
        src/presentation/selection/screenshotselectionexportuiservices.cpp
        src/presentation/pinned/screenshotpinnednativegeometrycontroller.cpp
        src/presentation/pinned/screenshotpinnedclickthroughgeometry.cpp
        src/presentation/pinned/screenshotpinnedresizegeometry.cpp
        src/presentation/pinned/screenshotpinnedrestoregeometry.cpp
        src/presentation/pinned/screenshotpinnedhidetotopcontroller.cpp
        src/presentation/pinned/screenshotpinnedlive.cpp
        src/presentation/pinned/screenshotpinnedwindow.cpp
        src/presentation/pinned/screenshotpinnedbatchsave.cpp
        src/presentation/services/pinnedwindowgroupmanager.cpp
        ${SNOW_PINNED_STACKING_SOURCES}
        src/presentation/pinned/screenshotpinnedcrop.cpp
        src/presentation/pinned/screenshotpinnedinteraction.cpp
        include/snapx/presentation/pinnedwindowselectioncontroller.h
        src/presentation/pinned/pinnedwindowselectioncontroller.cpp
        src/presentation/pinned/pinnedwindowselectioninteraction.cpp
        src/presentation/pinned/pinnedwindowselectiongeometry.cpp
        src/presentation/pinned/screenshotpinneddragexport.cpp
        ${SNOW_PINNED_PLATFORM_SOURCES}
        src/presentation/services/languagemanager.cpp
        src/presentation/styles/buttonborder.cpp
        src/presentation/styles/themecolorscheme.cpp
        src/presentation/styles/thememanager.cpp
        src/presentation/tools/screenshotfloatingtoolpalettenative.cpp
        src/presentation/tools/screenshotfloatingtoolpalettewindow.cpp
        src/presentation/tools/screenshottoolbarmainpanel.cpp
        src/presentation/tools/screenshottoolpalette.cpp
        src/presentation/recording/recordingaudiogainpopover.cpp
        src/presentation/recording/recordingaudiogainpopover.h
        src/presentation/tools/screenshottoolpalettebuttons.cpp
        src/presentation/tools/screenshottoolpalettehost.cpp
        src/presentation/tools/screenshottoolpalettestylecontrols.cpp
        src/presentation/tools/screenshottoolpalettestylecomponents.cpp
        src/presentation/tools/screenshottoolpalettestylemodel.cpp
        src/presentation/tools/screenshottoolpalettestylepresets.cpp
    )
    if(MSVC)
        set_property(SOURCE tests/screenshot_pinned_window_tests.cpp APPEND PROPERTY
            COMPILE_OPTIONS /bigobj)
    endif()
    snapx_link_macos_window_platform(snow-shot-pinned-window-tests)
    target_include_directories(snow-shot-pinned-window-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${SNAPX_CAPTURE_CRATES_DIR}/crates/stitch-images-c/include"
    )
    target_compile_definitions(snow-shot-pinned-window-tests PRIVATE
        SNAPX_TEST_HOOKS=1
        SNAPX_TEST_PINNED_TRANSLATION=1
    )
    if(MSVC)
        target_compile_options(snow-shot-pinned-window-tests PRIVATE /bigobj)
    endif()
    target_link_libraries(snow-shot-pinned-window-tests PRIVATE
        snapx_collage_core
        snapx_file_manager
        snow_stitch_images_c
        snapx_diagnostics
        MINIZIP::minizip-ng
        snapx_animation_playback
        snapx_translation
        adqt_icon_core
        ant_design_icons_qt
        ant_design_qt
        Qt6::Network
        Qt6::Widgets
        Qt6::GuiPrivate
        snow_draw_engine_qt_canvas
        snapx_image_codec
        snapx_storage
        snapx_window_shortcuts
    )
    if(WIN32)
        target_sources(snow-shot-pinned-window-tests PRIVATE
            src/platform/windows/windowalwaysontop.cpp)
        target_link_libraries(snow-shot-pinned-window-tests PRIVATE
            comctl32
            dwmapi
            user32
            psapi
        )
    endif()
    add_test(
        NAME snow-shot-pinned-window-tests
        COMMAND snow-shot-pinned-window-tests
    )
    set_tests_properties(snow-shot-pinned-window-tests PROPERTIES
        LABELS "interactive;e2e;windows" RUN_SERIAL TRUE
        ENVIRONMENT "QT_QPA_PLATFORM=windows")
    snapx_import_offscreen_platform(snow-shot-pinned-window-tests)
    snapx_add_translations(snow-shot-pinned-window-tests)
    foreach(_scale IN ITEMS 1 1.25 2)
        add_test(NAME snow-shot-pinned-accessibility-${_scale}-tests
            COMMAND snow-shot-pinned-window-tests --accessibility-only -platform offscreen)
        set_tests_properties(snow-shot-pinned-accessibility-${_scale}-tests PROPERTIES
            LABELS unit RUN_SERIAL TRUE TIMEOUT 60
            ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT};QT_SCALE_FACTOR=${_scale}")
    endforeach()
    if(WIN32)
        target_link_libraries(snow-shot-pinned-window-tests PRIVATE snow_ui_selector_c)
        target_include_directories(snow-shot-pinned-window-tests PRIVATE
            "${SNAPX_CAPTURE_CRATES_DIR}/crates/ui-selector-c/include")
        add_test(NAME snow-shot-pinned-accessibility-native-tests
            COMMAND snow-shot-pinned-window-tests --accessibility-native-only -platform windows)
        set_tests_properties(snow-shot-pinned-accessibility-native-tests PROPERTIES
            LABELS "interactive;windows" RUN_SERIAL TRUE TIMEOUT 60)
    elseif(APPLE)
        target_sources(snow-shot-pinned-window-tests PRIVATE tests/macos_pinned_accessibility_tests.mm)
        set_property(SOURCE tests/macos_pinned_accessibility_tests.mm APPEND PROPERTY
            COMPILE_OPTIONS -fobjc-arc)
        add_test(NAME snow-shot-pinned-accessibility-native-tests
            COMMAND snow-shot-pinned-window-tests --accessibility-native-only -platform cocoa)
        set_tests_properties(snow-shot-pinned-accessibility-native-tests PROPERTIES
            LABELS "interactive;macos" RUN_SERIAL TRUE TIMEOUT 60)
    endif()
    add_test(NAME snow-shot-image-editing-tests
        COMMAND snow-shot-pinned-window-tests --image-editing-only -platform offscreen)
    add_test(NAME snow-shot-image-editing-spreadsheet-open-tests
        COMMAND snow-shot-pinned-window-tests --image-editing-only --spreadsheet-open-only
            -platform offscreen)
    set_tests_properties(snow-shot-image-editing-spreadsheet-open-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    foreach(_snow_editor_regression IN ITEMS
        close source smart-erase save pin canvas document translation branch history conversion-availability import
        automatic-selection)
        set(_snow_editor_regression_test
            "snow-shot-image-editing-${_snow_editor_regression}-tests")
        add_test(NAME ${_snow_editor_regression_test}
            COMMAND snow-shot-pinned-window-tests --image-editing-only
                "--image-editing-${_snow_editor_regression}-only" -platform offscreen)
        set_tests_properties(${_snow_editor_regression_test} PROPERTIES
            LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
            ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    endforeach()
    add_test(NAME snow-shot-image-editing-lifetime-tests
        COMMAND snow-shot-pinned-window-tests --image-editing-only
            --image-editing-lifetime-only -platform offscreen)
    set_tests_properties(snow-shot-image-editing-lifetime-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    add_test(NAME snow-shot-image-editing-recognition-feedback-tests
        COMMAND snow-shot-pinned-window-tests --image-editing-only
            --image-editing-recognition-feedback-only -platform offscreen)
    set_tests_properties(snow-shot-image-editing-recognition-feedback-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    add_test(NAME snow-shot-image-editing-entry-points-tests
        COMMAND snow-shot-pinned-window-tests --image-editing-entry-points-only -platform offscreen)
    set_tests_properties(snow-shot-image-editing-entry-points-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    set_tests_properties(snow-shot-image-editing-tests PROPERTIES LABELS "unit" RUN_SERIAL TRUE TIMEOUT 120
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    foreach(_snow_editor_toolbar_dpr IN ITEMS 1 1.25 2)
        set(_snow_editor_toolbar_test
            "snow-shot-image-editing-toolbar-placement-${_snow_editor_toolbar_dpr}-tests")
        add_test(NAME ${_snow_editor_toolbar_test}
            COMMAND snow-shot-pinned-window-tests --image-editing-only --image-editing-toolbar-only
                -platform offscreen)
        set_tests_properties(${_snow_editor_toolbar_test} PROPERTIES
            LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
            ENVIRONMENT "QT_SCALE_FACTOR=${_snow_editor_toolbar_dpr};${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    endforeach()
    if(WIN32)
        add_test(NAME snow-shot-image-editing-toolbar-native-tests
            COMMAND snow-shot-pinned-window-tests --image-editing-only
                --image-editing-toolbar-native-only -platform windows)
        set_tests_properties(snow-shot-image-editing-toolbar-native-tests PROPERTIES
            LABELS "interactive;windows" RUN_SERIAL TRUE TIMEOUT 60
            ENVIRONMENT "QT_QPA_PLATFORM=windows")
    elseif(APPLE)
        target_sources(snow-shot-pinned-window-tests PRIVATE
            tests/macos_image_editing_toolbar_tests.mm)
        add_test(NAME snow-shot-image-editing-toolbar-stacking-tests
            COMMAND snow-shot-pinned-window-tests --image-editing-toolbar-stacking-only
                -platform offscreen)
        set_tests_properties(snow-shot-image-editing-toolbar-stacking-tests PROPERTIES
            LABELS "unit;macos" SNOW_TEST_CROSS_PLATFORM TRUE RUN_SERIAL TRUE TIMEOUT 60
            ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
        add_test(NAME snow-shot-image-editing-toolbar-stacking-native-tests
            COMMAND snow-shot-pinned-window-tests --image-editing-toolbar-stacking-only
                -platform cocoa)
        set_tests_properties(snow-shot-image-editing-toolbar-stacking-native-tests PROPERTIES
            LABELS "interactive;macos" SNOW_TEST_CROSS_PLATFORM TRUE RUN_SERIAL TRUE TIMEOUT 60
            ENVIRONMENT "QT_QPA_PLATFORM=cocoa")
    endif()
    add_test(NAME snow-shot-pinned-wheel-step-tests
        COMMAND snow-shot-pinned-window-tests --wheel-step-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-wheel-step-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    if(WIN32)
        add_test(NAME snow-shot-pinned-native-capture-release-tests
            COMMAND snow-shot-pinned-window-tests --native-capture-release-only -platform offscreen)
        set_tests_properties(snow-shot-pinned-native-capture-release-tests PROPERTIES
            LABELS "unit;windows" RUN_SERIAL TRUE TIMEOUT 60
            ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
        add_test(NAME snow-shot-pinned-click-wheel-native-tests
            COMMAND snow-shot-pinned-window-tests --click-wheel-native-only -platform windows)
        set_tests_properties(snow-shot-pinned-click-wheel-native-tests PROPERTIES
            LABELS "interactive;windows" RUN_SERIAL TRUE TIMEOUT 60)
    endif()
    add_test(NAME snow-shot-pinned-angle-wheel-tests
        COMMAND snow-shot-pinned-window-tests --angle-wheel-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-angle-wheel-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    add_test(NAME snow-shot-pinned-restored-text-theme-tests
        COMMAND snow-shot-pinned-window-tests --restored-text-theme-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-restored-text-theme-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60)
    add_test(NAME snow-shot-file-pin-presentation-tests
        COMMAND snow-shot-pinned-window-tests --file-pin-batch-only)
    set_tests_properties(snow-shot-file-pin-presentation-tests PROPERTIES
        LABELS "interactive;windows" RUN_SERIAL TRUE TIMEOUT 60)
    add_test(NAME snow-shot-pinned-management-lifecycle-tests
        COMMAND snow-shot-pinned-window-tests --management-only -platform offscreen)
    add_test(NAME snow-shot-pinned-batch-restore-tests
        COMMAND snow-shot-pinned-window-tests --batch-restore-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-batch-restore-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 30)
    add_test(NAME snow-shot-pinned-close-persistence-tests
        COMMAND snow-shot-pinned-window-tests --deferred-user-close-only -platform offscreen)
    add_test(NAME snow-shot-pinned-hidden-window-lifecycle-tests
        COMMAND snow-shot-pinned-window-tests --hidden-window-lifecycle-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-hidden-window-lifecycle-tests PROPERTIES
        LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-mcp-pinned-workflow-lifetime-tests
        COMMAND snow-shot-pinned-window-tests --mcp-workflow-lifetime-only -platform offscreen)
    set_tests_properties(snow-shot-mcp-pinned-workflow-lifetime-tests PROPERTIES
        LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-pinned-window-confirmation-tests
        COMMAND snow-shot-pinned-window-tests --window-confirmation-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-window-confirmation-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-pinned-drawing-close-tests
        COMMAND snow-shot-pinned-window-tests --drawing-close-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-drawing-close-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 30)
    set_tests_properties(snow-shot-pinned-close-persistence-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-pinned-transaction-lifetime-tests
        COMMAND snow-shot-pinned-window-tests --pin-lifetime-only -platform offscreen)
    add_test(NAME snow-shot-pinned-pixel-lifetime-tests
        COMMAND snow-shot-pinned-window-tests --pixel-lifetime-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-pixel-lifetime-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-pinned-transaction-lifetime-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-duplicate-pin-tests
        COMMAND snow-shot-pinned-window-tests --duplicate-pin-only -platform offscreen)
    set_tests_properties(snow-shot-duplicate-pin-tests PROPERTIES LABELS "unit"
        RUN_SERIAL TRUE TIMEOUT 60)
    set_tests_properties(snow-shot-pinned-management-lifecycle-tests PROPERTIES LABELS "unit"
        RUN_SERIAL TRUE TIMEOUT 60)
    add_test(NAME snow-shot-pinned-batch-actions-tests
        COMMAND snow-shot-pinned-window-tests --batch-actions-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-batch-actions-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 90)
    add_test(NAME snow-shot-pinned-copy-ordering-tests
        COMMAND snow-shot-pinned-window-tests --copy-ordering-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-copy-ordering-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 90)
    add_test(NAME snow-shot-pinned-hide-to-top-tests
        COMMAND snow-shot-pinned-window-tests --hide-to-top-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-hide-to-top-tests PROPERTIES LABELS "unit"
        RUN_SERIAL TRUE TIMEOUT 60)
    add_test(NAME snow-shot-pinned-hide-to-top-native-tests
        COMMAND snow-shot-pinned-window-tests --hide-to-top-native-only -platform windows)
    set_tests_properties(snow-shot-pinned-hide-to-top-native-tests PROPERTIES LABELS "unit;windows"
        RUN_SERIAL TRUE TIMEOUT 60)
    add_test(NAME snow-shot-pinned-lock-tests
        COMMAND snow-shot-pinned-window-tests --lock-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-lock-tests PROPERTIES LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60)
    if(WIN32)
        add_test(NAME snow-shot-pinned-lock-native-tests
            COMMAND snow-shot-pinned-window-tests --lock-native-only -platform windows)
        set_tests_properties(snow-shot-pinned-lock-native-tests PROPERTIES
            LABELS "unit;windows" RUN_SERIAL TRUE TIMEOUT 60)
    endif()
    add_test(NAME snow-shot-pinned-click-through-tests
        COMMAND snow-shot-pinned-window-tests --click-through-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-click-through-tests PROPERTIES LABELS "unit"
        RUN_SERIAL TRUE TIMEOUT 60)
    add_test(NAME snow-shot-pinned-always-on-top-tests
        COMMAND snow-shot-pinned-window-tests --always-on-top-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-always-on-top-tests PROPERTIES LABELS "unit"
        RUN_SERIAL TRUE TIMEOUT 60)
    add_test(NAME snow-shot-pinned-show-border-tests
        COMMAND snow-shot-pinned-window-tests --show-border-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-show-border-tests PROPERTIES LABELS "unit"
        RUN_SERIAL TRUE TIMEOUT 60)
    add_test(NAME snow-shot-pinned-transparent-edges-tests
        COMMAND snow-shot-pinned-window-tests --transparent-edges-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-transparent-edges-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60)
    add_test(NAME snow-shot-pinned-checkerboard-tests
        COMMAND snow-shot-pinned-window-tests --checkerboard-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-checkerboard-tests PROPERTIES LABELS "unit"
        RUN_SERIAL TRUE TIMEOUT 60)
    add_test(NAME snow-shot-pinned-transparent-layer-tests
        COMMAND snow-shot-pinned-window-tests --transparent-layer-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-transparent-layer-tests PROPERTIES
        LABELS "unit" SNOW_TEST_CROSS_PLATFORM TRUE RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    if(APPLE)
        target_sources(snow-shot-pinned-window-tests PRIVATE tests/macos_pinned_transparent_layer_tests.mm)
        add_test(NAME snow-shot-pinned-transparent-layer-native-tests
            COMMAND snow-shot-pinned-window-tests --transparent-layer-native-only -platform cocoa)
        set_tests_properties(snow-shot-pinned-transparent-layer-native-tests PROPERTIES
            LABELS "interactive;macos" RUN_SERIAL TRUE TIMEOUT 60)
    elseif(WIN32)
        add_test(NAME snow-shot-pinned-transparent-layer-native-tests
            COMMAND snow-shot-pinned-window-tests --transparent-layer-native-only -platform windows)
        set_tests_properties(snow-shot-pinned-transparent-layer-native-tests PROPERTIES
            LABELS "interactive;windows" RUN_SERIAL TRUE TIMEOUT 60)
    endif()
    add_test(NAME snow-shot-pinned-selection-annotations-tests
        COMMAND snow-shot-pinned-window-tests --selection-annotations-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-selection-annotations-tests PROPERTIES LABELS "unit"
        RUN_SERIAL TRUE TIMEOUT 60)
    add_test(NAME snow-shot-pinned-eraser-tests
        COMMAND snow-shot-pinned-window-tests --eraser-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-eraser-tests PROPERTIES LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-pinned-remembered-drawing-tool-tests
        COMMAND snow-shot-pinned-window-tests --remembered-drawing-tool-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-remembered-drawing-tool-tests PROPERTIES LABELS "unit"
        RUN_SERIAL TRUE TIMEOUT 60)
    add_test(NAME snow-shot-pinned-click-through-native-tests
        COMMAND snow-shot-pinned-window-tests --click-through-native-only -platform windows)
    set_tests_properties(snow-shot-pinned-click-through-native-tests PROPERTIES
        LABELS "interactive;e2e;windows" RUN_SERIAL TRUE TIMEOUT 60)
    add_test(NAME snow-shot-pinned-image-processing-shortcut-tests
        COMMAND snow-shot-pinned-window-tests --image-processing-shortcuts-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-image-processing-shortcut-tests PROPERTIES LABELS "unit")
    add_test(NAME snow-shot-pinned-shortcut-display-tests
        COMMAND snow-shot-pinned-window-tests --shortcut-display-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-shortcut-display-tests PROPERTIES LABELS "unit")
    add_test(NAME snow-shot-pinned-menu-language-tests
        COMMAND snow-shot-pinned-window-tests --menu-language-only -platform offscreen)
    add_test(NAME snow-shot-pinned-menu-lifetime-tests
        COMMAND snow-shot-pinned-window-tests --menu-lifetime-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-menu-lifetime-tests PROPERTIES
        LABELS "unit" TIMEOUT 30 SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-pinned-menu-language-tests PROPERTIES
        LABELS "unit" TIMEOUT 30 SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-pinned-text-type-tests
        COMMAND snow-shot-pinned-window-tests --text-type-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-text-type-tests PROPERTIES
        LABELS "unit" TIMEOUT 60 SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-pinned-destroy-shortcut-tests
        COMMAND snow-shot-pinned-window-tests --pinned-destroy-shortcut-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-destroy-shortcut-tests PROPERTIES LABELS "unit")
    add_test(NAME snow-shot-pinned-resize-window-tool-tests
        COMMAND snow-shot-pinned-window-tests --resize-window-tool-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-resize-window-tool-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 90)
    if(WIN32)
        add_test(NAME snow-shot-pinned-resize-window-native-tests
            COMMAND snow-shot-pinned-window-tests --resize-window-native-only -platform windows)
        set_tests_properties(snow-shot-pinned-resize-window-native-tests PROPERTIES
            LABELS "unit;windows" RUN_SERIAL TRUE TIMEOUT 120)
    endif()
    foreach(_thumbnail_scenario IN ITEMS appearance dpi snapshot copy)
        add_test(NAME snow-shot-pinned-thumbnail-${_thumbnail_scenario}-tests
            COMMAND snow-shot-pinned-window-tests --thumbnail-${_thumbnail_scenario}-only -platform offscreen)
        set_tests_properties(snow-shot-pinned-thumbnail-${_thumbnail_scenario}-tests PROPERTIES
            TIMEOUT 30 RUN_SERIAL TRUE
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endforeach()
    set_tests_properties(snow-shot-pinned-thumbnail-copy-tests PROPERTIES
        ENVIRONMENT "QT_SCALE_FACTOR=2")
    add_test(NAME snow-shot-pinned-thumbnail-copy-fractional-tests
        COMMAND snow-shot-pinned-window-tests --thumbnail-copy-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-thumbnail-copy-fractional-tests PROPERTIES
        TIMEOUT 30 RUN_SERIAL TRUE ENVIRONMENT "QT_SCALE_FACTOR=1.25"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-pinned-thumbnail-background-tests
        COMMAND snow-shot-pinned-window-tests --thumbnail-background-only)
    add_test(NAME snow-shot-pinned-thumbnail-recreation-tests
        COMMAND snow-shot-pinned-window-tests --thumbnail-recreation-only)
    add_test(NAME snow-shot-pinned-thumbnail-reentry-tests
        COMMAND snow-shot-pinned-window-tests --thumbnail-reentry-only -platform offscreen)
    add_test(NAME snow-shot-pinned-middle-click-tests
        COMMAND snow-shot-pinned-window-tests --middle-click-only)
    add_test(NAME snow-shot-pinned-middle-click-offscreen-tests
        COMMAND snow-shot-pinned-window-tests --middle-click-only)
    set_tests_properties(snow-shot-pinned-middle-click-offscreen-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    add_test(NAME snow-shot-pinned-double-click-tests
        COMMAND snow-shot-pinned-window-tests --double-click-only)
    add_test(NAME snow-shot-pinned-double-click-offscreen-tests
        COMMAND snow-shot-pinned-window-tests --double-click-only)
    set_tests_properties(snow-shot-pinned-double-click-offscreen-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    add_test(NAME snow-shot-pinned-text-double-click-tests
        COMMAND snow-shot-pinned-window-tests --text-double-click-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-text-double-click-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-pinned-text-wrap-tests
        COMMAND snow-shot-pinned-window-tests --text-wrap-only -platform offscreen)
    add_test(NAME snow-shot-pinned-text-wrap-fractional-tests
        COMMAND snow-shot-pinned-window-tests --text-wrap-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-text-wrap-tests snow-shot-pinned-text-wrap-fractional-tests
        PROPERTIES LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-pinned-text-wrap-fractional-tests PROPERTIES
        ENVIRONMENT "QT_SCALE_FACTOR=1.5;SNOW_PIN_TEST_DPR=1.5")
    add_test(NAME snow-shot-pinned-save-dialog-tests
        COMMAND snow-shot-pinned-window-tests --save-dialog-only)
    set_tests_properties(snow-shot-pinned-save-dialog-tests PROPERTIES TIMEOUT 90)
    add_test(NAME snow-shot-pinned-style-wheel-tests
        COMMAND snow-shot-pinned-window-tests --arrow-label-wheel-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-style-wheel-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(
        NAME snow-shot-pinned-toolbar-parity-tests
        COMMAND snow-shot-pinned-window-tests --toolbar-parity-only -platform offscreen
    )
    add_test(NAME snow-shot-pinned-translation-tests
        COMMAND snow-shot-pinned-window-tests --translation-only)
    add_test(
        NAME snow-shot-pinned-movement-shortcut-tests
        COMMAND snow-shot-pinned-window-tests --movement-shortcut-only -platform offscreen
    )
    add_test(
        NAME snow-shot-pinned-drawing-shortcut-toggle-tests
        COMMAND snow-shot-pinned-window-tests --drawing-shortcut-toggle-only
    )
    add_test(NAME snow-shot-pinned-history-shortcut-tests
        COMMAND snow-shot-pinned-window-tests --history-shortcuts-only -platform offscreen)
    add_test(NAME snow-shot-pinned-recognition-history-tests
        COMMAND snow-shot-pinned-window-tests --recognition-history-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-recognition-history-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    if(WIN32)
        add_test(
            NAME snow-shot-pinned-native-drag-shortcut-tests
            COMMAND snow-shot-pinned-window-tests --native-drag-shortcut-only
        )
        add_test(
            NAME snow-shot-pinned-system-move-shortcut-real-mouse-tests
            COMMAND snow-shot-pinned-window-tests --system-move-loop-only
        )
        set_tests_properties(snow-shot-pinned-system-move-shortcut-real-mouse-tests PROPERTIES
            LABELS "interactive;windows"
        )
        add_test(
            NAME snow-shot-pinned-native-drag-dpi-tests
            COMMAND snow-shot-pinned-window-tests --native-drag-dpi-only
        )
    endif()

    add_executable(snow-shot-pdf-export-tests
        tests/screenshot_pdf_export_tests.cpp
        src/presentation/services/screenshotpdfexport.cpp
        src/presentation/services/screenshotimagefileservice.cpp
    )
    target_include_directories(snow-shot-pdf-export-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include" "${CMAKE_CURRENT_SOURCE_DIR}/src/image")
    target_link_libraries(snow-shot-pdf-export-tests PRIVATE snapx_storage snapx_image_codec Qt6::Gui)
    add_test(NAME snow-shot-pdf-export-tests COMMAND snow-shot-pdf-export-tests)
    set_tests_properties(snow-shot-pdf-export-tests PROPERTIES
        LABELS "unit" ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    if(APPLE OR WIN32)
        add_executable(snow-shot-window-names-native-tests tests/screenshot_window_names_tests.cpp)
        target_link_libraries(snow-shot-window-names-native-tests PRIVATE snapx_export_naming Qt6::Widgets)
        if(APPLE)
            set_source_files_properties(tests/screenshot_window_names_tests.cpp PROPERTIES LANGUAGE OBJCXX)
            target_link_libraries(snow-shot-window-names-native-tests PRIVATE "-framework AppKit")
        endif()
        add_test(NAME snow-shot-window-names-native-tests COMMAND snow-shot-window-names-native-tests)
        set_tests_properties(snow-shot-window-names-native-tests PROPERTIES
            LABELS "interactive;e2e" RUN_SERIAL TRUE SKIP_RETURN_CODE 77 TIMEOUT 15)
    endif()

    add_executable(snow-shot-save-directory-time-variables-tests
        tests/save_directory_time_variables_tests.cpp
        src/presentation/services/screenshotimagefileservice.cpp
        src/presentation/services/screenshotpdfexport.cpp
        src/presentation/recording/screenrecordingfolder.cpp)
    target_include_directories(snow-shot-save-directory-time-variables-tests PRIVATE
        include src/image)
    target_link_libraries(snow-shot-save-directory-time-variables-tests PRIVATE
        snapx_storage snapx_image_codec snapx_file_manager Qt6::Gui)
    add_test(NAME snow-shot-save-directory-time-variables-tests
        COMMAND snow-shot-save-directory-time-variables-tests -platform offscreen)
    snapx_import_offscreen_platform(snow-shot-save-directory-time-variables-tests)
    set_tests_properties(snow-shot-save-directory-time-variables-tests PROPERTIES
        LABELS unit RUN_SERIAL TRUE
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-screenshot-image-file-service-tests
        tests/screenshot_image_file_service_tests.cpp
        include/snapx/presentation/screenshotimagefileservice.h
        src/presentation/services/screenshotimagefileservice.cpp
        src/presentation/services/screenshotpdfexport.cpp
    )
    target_include_directories(snow-shot-screenshot-image-file-service-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/image"
    )
    target_link_libraries(snow-shot-screenshot-image-file-service-tests PRIVATE snapx_storage
        snapx_image_codec
        Qt6::Gui
    )
    add_test(
        NAME snow-shot-screenshot-image-file-service-tests
        COMMAND snow-shot-screenshot-image-file-service-tests
    )
    set_tests_properties(snow-shot-screenshot-image-file-service-tests PROPERTIES
        RUN_SERIAL TRUE
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-recognition-file-export-tests
        tests/screenshot_recognition_file_export_tests.cpp
        src/presentation/services/screenshotdocumentexport.cpp
    src/presentation/ocr/screenshotrecognizeddocument.cpp
    src/presentation/services/screenshotrecognitionfileexport.cpp
        src/storage/exportfilename.cpp
        src/presentation/ocr/screenshottabledocument.cpp
    )
    target_include_directories(snow-shot-recognition-file-export-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(snow-shot-recognition-file-export-tests PRIVATE Qt6::Widgets MINIZIP::minizip-ng)
    snapx_add_translations(snow-shot-recognition-file-export-tests)
    snapx_import_offscreen_platform(snow-shot-recognition-file-export-tests)
    add_test(NAME snow-shot-recognition-file-export-tests
             COMMAND snow-shot-recognition-file-export-tests)
    set_tests_properties(snow-shot-recognition-file-export-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-file-pin-settings-tests tests/file_pin_settings_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)
    target_link_libraries(snow-shot-file-pin-settings-tests PRIVATE snapx_settings snapx_image_codec)
    snapx_import_offscreen_platform(snow-shot-file-pin-settings-tests)
    add_test(NAME snow-shot-file-pin-settings-tests COMMAND snow-shot-file-pin-settings-tests)
    set_tests_properties(snow-shot-file-pin-settings-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-custom-server-settings-tests
        tests/custom_server_settings_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)
    target_link_libraries(snow-shot-custom-server-settings-tests PRIVATE
        snapx_settings snapx_image_codec)
    snapx_import_offscreen_platform(snow-shot-custom-server-settings-tests)
    add_test(NAME snow-shot-custom-server-settings-tests COMMAND snow-shot-custom-server-settings-tests)
    set_tests_properties(snow-shot-custom-server-settings-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-proxy-settings-tests
        tests/proxy_settings_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)
    target_link_libraries(snow-shot-proxy-settings-tests PRIVATE
        snapx_settings snapx_image_codec)
    snapx_import_offscreen_platform(snow-shot-proxy-settings-tests)
    add_test(NAME snow-shot-proxy-settings-tests COMMAND snow-shot-proxy-settings-tests)
    set_tests_properties(snow-shot-proxy-settings-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-selection-snap-shortcut-settings-tests
        tests/selection_snap_shortcut_settings_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)
    target_link_libraries(snow-shot-selection-snap-shortcut-settings-tests PRIVATE
        snapx_settings snapx_image_codec)
    snapx_import_offscreen_platform(snow-shot-selection-snap-shortcut-settings-tests)
    add_test(NAME snow-shot-selection-snap-shortcut-settings-tests
             COMMAND snow-shot-selection-snap-shortcut-settings-tests)
    set_tests_properties(snow-shot-selection-snap-shortcut-settings-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-selection-resize-mode-settings-tests
        tests/selection_resize_mode_settings_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)

    target_link_libraries(snow-shot-selection-resize-mode-settings-tests PRIVATE
        snapx_settings snapx_image_codec)
    snapx_import_offscreen_platform(snow-shot-selection-resize-mode-settings-tests)
    add_test(NAME snow-shot-selection-resize-mode-settings-tests
             COMMAND snow-shot-selection-resize-mode-settings-tests)
    set_tests_properties(snow-shot-selection-resize-mode-settings-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-hidpi-image-scaling-settings-tests
        tests/hidpi_image_scaling_settings_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)
    target_link_libraries(snow-shot-hidpi-image-scaling-settings-tests PRIVATE
        snapx_settings snapx_image_codec)
    snapx_import_offscreen_platform(snow-shot-hidpi-image-scaling-settings-tests)
    add_test(NAME snow-shot-hidpi-image-scaling-settings-tests
        COMMAND snow-shot-hidpi-image-scaling-settings-tests -platform offscreen)
    set_tests_properties(snow-shot-hidpi-image-scaling-settings-tests PROPERTIES
        LABELS unit TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_executable(snow-shot-selection-transition-animation-settings-tests
        tests/selection_transition_animation_settings_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)
    target_link_libraries(snow-shot-selection-transition-animation-settings-tests PRIVATE
        snapx_settings snapx_image_codec)
    snapx_import_offscreen_platform(snow-shot-selection-transition-animation-settings-tests)
    add_test(NAME snow-shot-selection-transition-animation-settings-tests
        COMMAND snow-shot-selection-transition-animation-settings-tests)
    set_tests_properties(snow-shot-selection-transition-animation-settings-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-sync-tool-color-settings-tests
        tests/sync_tool_color_settings_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)
    target_link_libraries(snow-shot-sync-tool-color-settings-tests PRIVATE
        snapx_settings snapx_image_codec)
    snapx_import_offscreen_platform(snow-shot-sync-tool-color-settings-tests)
    add_test(NAME snow-shot-sync-tool-color-settings-tests
        COMMAND snow-shot-sync-tool-color-settings-tests)
    set_tests_properties(snow-shot-sync-tool-color-settings-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-remember-last-used-tool-settings-tests
        tests/remember_last_used_tool_settings_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)
    target_link_libraries(snow-shot-remember-last-used-tool-settings-tests PRIVATE
        snapx_settings snapx_image_codec)
    snapx_import_offscreen_platform(snow-shot-remember-last-used-tool-settings-tests)
    add_test(NAME snow-shot-remember-last-used-tool-settings-tests
             COMMAND snow-shot-remember-last-used-tool-settings-tests)
    set_tests_properties(snow-shot-remember-last-used-tool-settings-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-screen-recording-interaction-settings-tests
        tests/screen_recording_interaction_settings_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)
    target_link_libraries(snow-shot-screen-recording-interaction-settings-tests PRIVATE
        snapx_settings snapx_image_codec)
    snapx_import_offscreen_platform(snow-shot-screen-recording-interaction-settings-tests)
    add_test(NAME snow-shot-screen-recording-interaction-settings-tests
        COMMAND snow-shot-screen-recording-interaction-settings-tests)
    set_tests_properties(snow-shot-screen-recording-interaction-settings-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-edit-selection-toolbar-settings-tests
        tests/edit_selection_toolbar_settings_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)
    target_link_libraries(snow-shot-edit-selection-toolbar-settings-tests PRIVATE
        snapx_settings snapx_image_codec)
    snapx_import_offscreen_platform(snow-shot-edit-selection-toolbar-settings-tests)
    add_test(NAME snow-shot-edit-selection-toolbar-settings-tests
             COMMAND snow-shot-edit-selection-toolbar-settings-tests)
    set_tests_properties(snow-shot-edit-selection-toolbar-settings-tests PROPERTIES
        LABELS "unit"
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-file-pin-batch-tests
        tests/screenshot_file_pin_batch_tests.cpp
        src/presentation/services/pinnedtextstylecapture.cpp
        ${SNOW_SELECTED_FILES_SOURCES}
        src/presentation/services/screenshotfilepinbatch.cpp
        include/snapx/presentation/screenshotexportcoordinator.h
        src/presentation/services/screenshotclipboardcontent.cpp
    src/presentation/services/screenshotclipboardplacement.cpp
    src/presentation/services/screenshotclipboardappearance.cpp
        src/presentation/services/pinnedcolorswatch.cpp
        src/presentation/services/screenshotclipboarddibdecoder_avx2.cpp
    )
    target_include_directories(snow-shot-file-pin-batch-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(snow-shot-file-pin-batch-tests PRIVATE snapx_storage snapx_image_codec ant_design_qt Qt6::Widgets
        ${SNOW_SELECTED_FILES_LIBRARIES})
    if(APPLE)
        target_link_libraries(snow-shot-file-pin-batch-tests PRIVATE snapx_rust_ffi_selector)
    endif()
    if(WIN32)
        target_link_libraries(snow-shot-file-pin-batch-tests PRIVATE ole32 oleaut32 shell32 uuid)
        add_executable(snow-shot-selected-files-native-smoke-tests
            tests/selected_files_native_smoke_tests.cpp ${SNOW_SELECTED_FILES_SOURCES})
        target_include_directories(snow-shot-selected-files-native-smoke-tests PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/include")
        target_link_libraries(snow-shot-selected-files-native-smoke-tests PRIVATE
            Qt6::Core ole32 oleaut32 shell32 uuid user32)
        add_test(NAME snow-shot-selected-files-native-smoke-tests
            COMMAND snow-shot-selected-files-native-smoke-tests)
        set_tests_properties(snow-shot-selected-files-native-smoke-tests PROPERTIES
            LABELS "interactive;windows" RUN_SERIAL TRUE TIMEOUT 60)
        add_test(NAME snow-shot-selected-files-basic-native-smoke-tests
            COMMAND snow-shot-selected-files-native-smoke-tests --basic-only)
        set_tests_properties(snow-shot-selected-files-basic-native-smoke-tests PROPERTIES
            LABELS "interactive;windows" RUN_SERIAL TRUE TIMEOUT 60)
    endif()
    if(APPLE)
        add_executable(snow-shot-macos-selected-files-tests
            tests/macos_selected_files_tests.mm ${SNOW_SELECTED_FILES_SOURCES})
        target_include_directories(snow-shot-macos-selected-files-tests PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/include")
        target_link_libraries(snow-shot-macos-selected-files-tests PRIVATE
            Qt6::Core ${SNOW_SELECTED_FILES_LIBRARIES})
        add_test(NAME snow-shot-macos-selected-files-tests COMMAND snow-shot-macos-selected-files-tests)
        add_executable(snow-shot-macos-selected-files-native-smoke MACOSX_BUNDLE
            tests/macos_selected_files_native_smoke.mm ${SNOW_SELECTED_FILES_SOURCES})
        target_include_directories(snow-shot-macos-selected-files-native-smoke PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/include")
        target_link_libraries(snow-shot-macos-selected-files-native-smoke PRIVATE
            Qt6::Gui ${SNOW_SELECTED_FILES_LIBRARIES})
        set_target_properties(snow-shot-macos-selected-files-native-smoke PROPERTIES
            MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/tests/macos_selected_files_smoke.plist.in")
        add_test(NAME snow-shot-macos-selected-files-native-smoke
            COMMAND snow-shot-macos-selected-files-native-smoke)
        set_tests_properties(snow-shot-macos-selected-files-native-smoke PROPERTIES
            LABELS "interactive" RUN_SERIAL TRUE TIMEOUT 120 SKIP_RETURN_CODE 77)
    endif()
    snapx_import_offscreen_platform(snow-shot-file-pin-batch-tests)
    add_test(NAME snow-shot-file-pin-batch-tests COMMAND snow-shot-file-pin-batch-tests)
    set_tests_properties(snow-shot-file-pin-batch-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../test-support/clipboard-dib"
        "${CMAKE_CURRENT_BINARY_DIR}/clipboard-dib-tests")
    add_executable(snow-shot-clipboard-content-tests
        tests/screenshot_clipboard_content_tests.cpp
        include/snapx/presentation/screenshotclipboardcontent.h
        src/presentation/services/screenshotclipboardcontent.cpp
    src/presentation/services/screenshotclipboardplacement.cpp
    src/presentation/services/screenshotclipboardappearance.cpp
        src/presentation/services/pinnedcolorswatch.cpp
        src/presentation/services/screenshotclipboarddibdecoder_avx2.cpp
    )
    target_include_directories(snow-shot-clipboard-content-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/image"
    )
    target_link_libraries(snow-shot-clipboard-content-tests PRIVATE
        snapx_image_codec
        Qt6::Widgets
    )
    add_test(NAME snow-shot-clipboard-content-tests
             COMMAND snow-shot-clipboard-content-tests)
    snapx_import_offscreen_platform(snow-shot-clipboard-content-tests)
    add_test(NAME snow-shot-clipboard-mime-data-tests
             COMMAND snow-shot-clipboard-content-tests --mime-data-only)
    add_test(NAME snow-shot-clipboard-text-layout-tests
             COMMAND snow-shot-clipboard-content-tests --text-layout-only)
    add_test(NAME snow-shot-history-thumbnail-text-tests
        COMMAND snow-shot-clipboard-content-tests --thumbnail-only)
    set_tests_properties(snow-shot-history-thumbnail-text-tests PROPERTIES LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-clipboard-text-layout-tests PROPERTIES
        LABELS unit SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-clipboard-import-routing-tests
             COMMAND snow-shot-clipboard-content-tests --import-routing-only)
    add_test(NAME snow-shot-clipboard-tiff-tests
             COMMAND snow-shot-clipboard-content-tests --tiff-only)
    set_tests_properties(snow-shot-clipboard-tiff-tests PROPERTIES
        LABELS unit SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-clipboard-import-routing-tests PROPERTIES
        LABELS unit SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-clipboard-embedded-images-tests
             COMMAND snow-shot-clipboard-content-tests --embedded-images-only)
    set_tests_properties(snow-shot-clipboard-embedded-images-tests PROPERTIES
        LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-clipboard-mime-data-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-clipboard-content-tests PROPERTIES
        RUN_SERIAL TRUE
        # The live snapshot exercises an in-process mime provider that hides
        # the Qt image format; only the offscreen clipboard keeps that
        # in-process semantics, the native OS clipboard drops the payload.
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    if(WIN32)
        add_executable(snow-shot-clipboard-roundtrip-tests
            tests/screenshot_clipboard_roundtrip_tests.cpp
            src/presentation/services/screenshotclipboardservice.cpp
            src/presentation/services/screenshotclipboardcontent.cpp
    src/presentation/services/screenshotclipboardplacement.cpp
    src/presentation/services/screenshotclipboardappearance.cpp
            src/presentation/services/pinnedcolorswatch.cpp
            src/presentation/services/screenshotclipboarddibdecoder_avx2.cpp
        )
        target_include_directories(snow-shot-clipboard-roundtrip-tests PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/image"
        )
        target_link_libraries(snow-shot-clipboard-roundtrip-tests PRIVATE
            snapx_image_codec snapx_diagnostics Qt6::Widgets user32
        )
        add_test(NAME snow-shot-clipboard-roundtrip-tests
                 COMMAND snow-shot-clipboard-roundtrip-tests)
        # This exercises the real Windows clipboard without showing any windows.
        set_tests_properties(snow-shot-clipboard-roundtrip-tests PROPERTIES
            LABELS "unit;windows"
            RUN_SERIAL TRUE
            TIMEOUT 30
            ENVIRONMENT "QT_QPA_PLATFORM=windows"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    endif()
    add_test(
        NAME snow-shot-pinned-async-presentation-tests
        COMMAND snow-shot-pinned-window-tests --async-presentation-only
    )
    add_test(NAME snow-shot-pinned-content-replacement-tests
        COMMAND snow-shot-pinned-window-tests --content-replacement-only -platform offscreen)
    add_test(NAME snow-shot-pinned-clipboard-paste-tests
        COMMAND snow-shot-pinned-window-tests --clipboard-paste-only -platform offscreen)
    add_test(NAME snow-shot-pinned-file-drop-tests
        COMMAND snow-shot-pinned-window-tests --file-drop-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-file-drop-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        LABELS "unit" TIMEOUT 90)
    set_tests_properties(snow-shot-pinned-content-replacement-tests
        snow-shot-pinned-clipboard-paste-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        LABELS "unit" TIMEOUT 90 RUN_SERIAL TRUE)
    add_test(
        NAME snow-shot-pinned-window-pool-tests
        COMMAND snow-shot-pinned-window-tests --pooling-only
    )
    add_test(
        NAME snow-shot-pinned-group-menu-tests
        COMMAND snow-shot-pinned-window-tests --group-menu-only
    )
    add_test(
        NAME snow-shot-pinned-cached-ocr-tests
        COMMAND snow-shot-pinned-window-tests --cached-ocr-only
    )
    add_test(
        NAME snow-shot-pinned-restored-ocr-tests
        COMMAND snow-shot-pinned-window-tests --restored-ocr-only
    )
    add_test(NAME snow-shot-pinned-initial-ocr-tests
        COMMAND snow-shot-pinned-window-tests --initial-ocr-only)
    add_test(NAME snow-shot-pinned-early-ocr-snapshot-tests
        COMMAND snow-shot-pinned-window-tests --early-ocr-snapshot-only)
    add_test(NAME snow-shot-pinned-invalid-ocr-restore-tests
        COMMAND snow-shot-pinned-window-tests --invalid-ocr-restore-only)
    add_test(NAME snow-shot-pinned-cached-ocr-provider-tests
        COMMAND snow-shot-pinned-window-tests --cached-ocr-provider-only)
    add_test(NAME snow-shot-pinned-cloud-upload-tests COMMAND snow-shot-pinned-window-tests --cloud-upload-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-cloud-upload-tests PROPERTIES LABELS "unit" TIMEOUT 45
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-pinned-toolbar-layout-tests
        COMMAND snow-shot-pinned-window-tests --pinned-toolbar-layout-only)
    set_tests_properties(snow-shot-pinned-toolbar-layout-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-pinned-recognition-shortcut-tests
        COMMAND snow-shot-pinned-window-tests --recognition-shortcut-only)
    # QR shortcut/payload semantics use the isolated Qt clipboard. Native clipboard
    # publication and recognition surfaces have their own dedicated registrations.
    add_test(NAME snow-shot-pinned-qr-copy-tests
        COMMAND snow-shot-pinned-window-tests --qr-copy-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-qr-copy-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-pinned-recognition-shortcut-offscreen-tests
        COMMAND snow-shot-pinned-window-tests --recognition-shortcut-only -platform offscreen)
    add_test(NAME snow-shot-pinned-translation-modal-shortcut-tests
        COMMAND snow-shot-pinned-window-tests --translation-modal-shortcuts-only -platform offscreen)
    add_test(NAME snow-shot-pinned-mouse-recognition-tests
        COMMAND snow-shot-pinned-window-tests --mouse-recognition-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-mouse-recognition-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-pinned-recognition-context-menu-tests
        COMMAND snow-shot-pinned-window-tests --recognition-context-menu-only -platform offscreen)
    add_test(NAME snow-shot-pinned-recognition-selection-copy-tests
        COMMAND snow-shot-pinned-window-tests --recognition-selection-copy-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-recognition-selection-copy-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-pinned-ocr-box-selection-tests
        COMMAND snow-shot-pinned-window-tests --ocr-box-selection-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-ocr-box-selection-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 90
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    if(WIN32)
        add_test(NAME snow-shot-pinned-ocr-box-selection-native-routing-tests
            COMMAND snow-shot-pinned-window-tests --ocr-box-selection-native-only -platform windows)
        set_tests_properties(snow-shot-pinned-ocr-box-selection-native-routing-tests PROPERTIES
            LABELS "unit;windows" RUN_SERIAL TRUE TIMEOUT 90
            ENVIRONMENT "QT_QPA_PLATFORM=windows"
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()
    set_tests_properties(snow-shot-pinned-recognition-context-menu-tests PROPERTIES
        LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-pinned-transformed-ocr-tests
        COMMAND snow-shot-pinned-window-tests --transformed-ocr-only)
    add_test(NAME snow-shot-pinned-transform-geometry-tests
        COMMAND snow-shot-pinned-window-tests --transform-geometry-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-transform-geometry-tests PROPERTIES
        LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-pinned-selection-restore-tests
        COMMAND snow-shot-pinned-window-tests --selection-restore-only -platform offscreen)
    add_test(NAME snow-shot-pinned-restored-state-persistence-tests
        COMMAND snow-shot-pinned-window-tests --restored-state-persistence-only -platform offscreen)
    foreach(setting IN ITEMS zoom recognition)
        add_test(NAME snow-shot-pinned-restore-runtime-${setting}-tests
            COMMAND snow-shot-pinned-window-tests --restore-runtime-${setting}-only -platform offscreen)
        set_tests_properties(snow-shot-pinned-restore-runtime-${setting}-tests PROPERTIES
            LABELS "unit" TIMEOUT 90 RUN_SERIAL TRUE SNOW_TEST_CROSS_PLATFORM TRUE
            ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endforeach()
    foreach(scale IN ITEMS 1 1.5 2)
        add_test(NAME snow-shot-pinned-partial-placement-restore-${scale}-tests
            COMMAND snow-shot-pinned-window-tests --partial-placement-restore-only -platform offscreen)
        set_tests_properties(snow-shot-pinned-partial-placement-restore-${scale}-tests PROPERTIES
            LABELS "unit" TIMEOUT 60 RUN_SERIAL TRUE SNOW_TEST_CROSS_PLATFORM TRUE
            ENVIRONMENT "QT_SCALE_FACTOR=${scale};${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    endforeach()
    set_tests_properties(snow-shot-pinned-restored-state-persistence-tests PROPERTIES
        LABELS "unit" TIMEOUT 60)
    if(WIN32)
        add_test(NAME snow-shot-pinned-resize-style-tests
            COMMAND snow-shot-pinned-window-tests --resize-style-only -platform offscreen)
        set_tests_properties(snow-shot-pinned-resize-style-tests PROPERTIES
            LABELS "unit;windows" TIMEOUT 60)
    endif()
    add_test(
        NAME snow-shot-pinned-restore-wiring-tests
        COMMAND snow-shot-pinned-window-tests --restore-wiring-only
    )
    if(WIN32)
        add_test(NAME snow-shot-pinned-escape-activation-tests
            COMMAND snow-shot-pinned-window-tests --escape-activation-only)
        set_tests_properties(snow-shot-pinned-escape-activation-tests PROPERTIES
            LABELS "interactive;windows"
            RUN_SERIAL TRUE
            TIMEOUT 90
            ENVIRONMENT "QT_QPA_PLATFORM=windows"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()
    add_test(NAME snow-shot-pinned-escape-burst-tests
        COMMAND snow-shot-pinned-window-tests --escape-burst-only)
    add_test(NAME snow-shot-pinned-tool-rotation-tests
        COMMAND snow-shot-pinned-window-tests --tool-rotation-only)
    add_test(NAME snow-shot-pinned-scale-readout-tests
        COMMAND snow-shot-pinned-window-tests --scale-readout-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-scale-readout-tests PROPERTIES
        LABELS "unit" TIMEOUT 90
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-pinned-passive-geometry-tests
        COMMAND snow-shot-pinned-window-tests --passive-geometry-only)
    add_test(NAME snow-shot-pinned-pointer-presence-offscreen-tests
        COMMAND snow-shot-pinned-window-tests --pointer-presence-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-pointer-presence-offscreen-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-pinned-passive-geometry-tests PROPERTIES
        LABELS "unit"
        RUN_SERIAL TRUE
        TIMEOUT 30
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    if(WIN32)
        add_test(NAME snow-shot-pinned-passive-native-geometry-tests
            COMMAND snow-shot-pinned-window-tests --passive-geometry-only)
        set_tests_properties(snow-shot-pinned-passive-native-geometry-tests PROPERTIES
            LABELS "unit;windows"
            RUN_SERIAL TRUE
            TIMEOUT 30
            ENVIRONMENT "QT_QPA_PLATFORM=windows"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
        add_test(NAME snow-shot-pinned-pointer-presence-tests
            COMMAND snow-shot-pinned-window-tests --pointer-presence-only)
        set_tests_properties(snow-shot-pinned-pointer-presence-tests PROPERTIES
            LABELS "unit;windows"
            RUN_SERIAL TRUE
            TIMEOUT 30
            ENVIRONMENT "QT_QPA_PLATFORM=windows"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()
    set(_snow_shot_pinned_window_test_names
        snow-shot-pinned-escape-burst-tests
        snow-shot-pinned-tool-rotation-tests
        snow-shot-pinned-middle-click-tests
        snow-shot-pinned-middle-click-offscreen-tests
        snow-shot-pinned-double-click-tests
        snow-shot-pinned-double-click-offscreen-tests
        snow-shot-pinned-window-tests
        snow-shot-pinned-translation-tests
        snow-shot-pinned-async-presentation-tests
        snow-shot-pinned-window-pool-tests
        snow-shot-pinned-group-menu-tests
        snow-shot-pinned-cached-ocr-tests
        snow-shot-pinned-restored-ocr-tests
        snow-shot-pinned-initial-ocr-tests
        snow-shot-pinned-early-ocr-snapshot-tests
        snow-shot-pinned-invalid-ocr-restore-tests
        snow-shot-pinned-cached-ocr-provider-tests
        snow-shot-pinned-recognition-shortcut-tests
        snow-shot-pinned-recognition-shortcut-offscreen-tests
        snow-shot-pinned-translation-modal-shortcut-tests
        snow-shot-pinned-transformed-ocr-tests
        snow-shot-pinned-restore-wiring-tests
        snow-shot-pinned-selection-restore-tests
        snow-shot-pinned-thumbnail-recreation-tests
        snow-shot-pinned-thumbnail-reentry-tests
        snow-shot-pinned-thumbnail-background-tests
        snow-shot-pinned-toolbar-parity-tests
        snow-shot-pinned-movement-shortcut-tests
        snow-shot-pinned-drawing-shortcut-toggle-tests
        snow-shot-pinned-history-shortcut-tests
    )
    if(WIN32)
        list(APPEND _snow_shot_pinned_window_test_names
            snow-shot-pinned-native-drag-shortcut-tests
            snow-shot-pinned-system-move-shortcut-real-mouse-tests
            snow-shot-pinned-native-drag-dpi-tests
        )
    endif()
    set_tests_properties(
        ${_snow_shot_pinned_window_test_names}
        PROPERTIES
        RUN_SERIAL TRUE
        TIMEOUT 90
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    # The aggregate executes every legacy scenario; the focused aliases above
    # retain their shorter deadline. Do not overwrite the aggregate in that group.
    set_tests_properties(snow-shot-pinned-window-tests PROPERTIES TIMEOUT 180)

    add_executable(snow-shot-clipboard-preparation-tests
        tests/screenshot_clipboard_preparation_tests.cpp
        src/presentation/services/screenshotclipboardservice.cpp)
    target_include_directories(snow-shot-clipboard-preparation-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/image")
    target_link_libraries(snow-shot-clipboard-preparation-tests PRIVATE
        snapx_image_codec snapx_diagnostics Qt6::Gui)
    if(WIN32)
        target_link_libraries(snow-shot-clipboard-preparation-tests PRIVATE user32)
    endif()
    add_test(NAME snow-shot-clipboard-preparation-tests
        COMMAND snow-shot-clipboard-preparation-tests)
    set_tests_properties(snow-shot-clipboard-preparation-tests PROPERTIES
        LABELS unit TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-export-coordinator-tests
        tests/screenshot_export_coordinator_tests.cpp
        include/snapx/presentation/screenshotclipboardservice.h
        include/snapx/presentation/screenshotexportcoordinator.h
        src/presentation/services/screenshotclipboardservice.cpp
    )
    target_include_directories(snow-shot-export-coordinator-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-export-coordinator-tests PRIVATE snapx_image_codec snapx_diagnostics Qt6::Widgets)
    if(WIN32)
        target_link_libraries(snow-shot-export-coordinator-tests PRIVATE user32)
    endif()
    add_test(NAME snow-shot-export-coordinator-tests
             COMMAND snow-shot-export-coordinator-tests)
    add_test(NAME snow-shot-export-scheduling-tests
             COMMAND snow-shot-export-coordinator-tests --scheduling-only)
    add_test(NAME snow-shot-export-queue-tests
        COMMAND snow-shot-export-coordinator-tests --queue-only)
    set_tests_properties(snow-shot-export-queue-tests PROPERTIES
        LABELS unit TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-export-scheduling-tests PROPERTIES
        LABELS unit TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-export-coordinator-tests PROPERTIES
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-export-dialog-workflow-tests
        src/presentation/ocr/screenshotocrpresentation.cpp
        src/presentation/ocr/screenshotocrtextlayout.cpp
        tests/screenshot_export_dialog_workflow_tests.cpp
        tests/screenshot_save_result_tests.cpp
        tests/imagecompression_tests.cpp
        src/presentation/services/imagecompressionwindow.cpp
        include/snapx/presentation/screenshotsavepreviewcanvas.h
        src/presentation/services/imageexporteditor.cpp
        src/presentation/services/screenshotsaveasfiledialog.cpp
        src/presentation/services/screenshotsavefooter.h
        src/presentation/services/screenshotsavefooter.cpp
        src/presentation/services/screenshotsaveresult.h
        src/presentation/services/screenshotsaveresult.cpp
        src/presentation/services/screenshotsaveexportpipeline.cpp
        src/presentation/services/screenshotsavepreviewcanvas.cpp
        src/presentation/overlay/screenshotselectionshadowrenderer.cpp
        src/presentation/services/screenshotclipboardservice.cpp
        src/presentation/services/screenshotexportartifact.cpp
        src/presentation/services/screenshotimagefileservice.cpp
        src/presentation/services/screenshotpdfexport.cpp
        include/snapx/presentation/screenshotexportcoordinator.h
        src/presentation/services/screenshotexportpinnedsource.cpp
        src/presentation/ocr/screenshotrecognitionimage.cpp
    )
    target_include_directories(snow-shot-export-dialog-workflow-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/image"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/services"
    )
    target_link_libraries(snow-shot-export-dialog-workflow-tests PRIVATE
        snapx_collage_core snapx_image_codec snapx_settings snow_draw_engine_qt_canvas Qt6::Widgets
    )
    if(APPLE)
        target_sources(snow-shot-export-dialog-workflow-tests PRIVATE
            ../cmake/test-support/macos_native_input.mm)
        target_include_directories(snow-shot-export-dialog-workflow-tests PRIVATE ../cmake/test-support)
        target_link_libraries(snow-shot-export-dialog-workflow-tests PRIVATE "-framework AppKit")
    endif()
    snapx_add_translations(snow-shot-export-dialog-workflow-tests)
    snapx_import_offscreen_platform(snow-shot-export-dialog-workflow-tests)
    foreach(_snow_save_preview_dpr IN ITEMS 1 1.25 1.5 2)
        set(_snow_save_preview_detail_test
            "snow-shot-export-preview-detail-${_snow_save_preview_dpr}-tests")
        add_test(NAME ${_snow_save_preview_detail_test}
            COMMAND snow-shot-export-dialog-workflow-tests --canvas -platform offscreen)
        set_tests_properties(${_snow_save_preview_detail_test} PROPERTIES
            LABELS unit TIMEOUT 30
            ENVIRONMENT "QT_SCALE_FACTOR=${_snow_save_preview_dpr};${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endforeach()
    add_test(NAME snow-shot-pdf-dialog-tests COMMAND snow-shot-export-dialog-workflow-tests --pdf)
    set_tests_properties(snow-shot-pdf-dialog-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-image-compression-tests
        COMMAND snow-shot-export-dialog-workflow-tests --image-compression -platform offscreen)
    set_tests_properties(snow-shot-image-compression-tests PROPERTIES
        LABELS unit RUN_SERIAL TRUE TIMEOUT 120
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    if(WIN32)
        set_property(TEST snow-shot-image-compression-tests APPEND PROPERTY
            ENVIRONMENT "QT_QPA_FONTDIR=$ENV{SystemRoot}/Fonts")
    endif()
    add_test(NAME snow-shot-export-dialog-workflow-tests
        COMMAND snow-shot-export-dialog-workflow-tests)
    # Keep a realistic desktop resolution when scaling the offscreen screen to 200%.
    file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/save-result-screen.json"
        CONTENT "{\"screens\":[{\"name\":\"Save result desktop\",\"width\":1920,\"height\":1080,\"logicalDpi\":96,\"logicalBaseDpi\":96,\"dpr\":1}]}\n")
    foreach(_snow_save_result_dpr IN ITEMS 1 2)
        set(_snow_save_result_test "snow-shot-save-result-${_snow_save_result_dpr}-tests")
        add_test(NAME ${_snow_save_result_test}
            COMMAND snow-shot-export-dialog-workflow-tests --save-result-only
                -platform offscreen:configfile=save-result-screen.json)
        set_tests_properties(${_snow_save_result_test} PROPERTIES
            LABELS unit RUN_SERIAL TRUE TIMEOUT 90
            WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
            ENVIRONMENT "QT_SCALE_FACTOR=${_snow_save_result_dpr};${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
        if(WIN32)
            set_property(TEST ${_snow_save_result_test} APPEND PROPERTY
                ENVIRONMENT "QT_QPA_FONTDIR=$ENV{SystemRoot}/Fonts")
        endif()
    endforeach()
    add_test(NAME snow-shot-export-dialog-shortcut-tests
        COMMAND snow-shot-export-dialog-workflow-tests --shortcuts)
    add_test(NAME snow-shot-export-dialog-time-variables-tests
        COMMAND snow-shot-export-dialog-workflow-tests --time-variables -platform offscreen)
    set_tests_properties(snow-shot-export-dialog-time-variables-tests PROPERTIES
        LABELS unit RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-collage-export-dialog-tests
        COMMAND snow-shot-export-dialog-workflow-tests --collage-modality -platform offscreen)
    set_tests_properties(snow-shot-collage-export-dialog-tests PROPERTIES
        TIMEOUT 60 LABELS unit
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-export-filename-warning-tests
        COMMAND snow-shot-export-dialog-workflow-tests --filename-warning -platform offscreen)
    set_tests_properties(snow-shot-export-filename-warning-tests PROPERTIES
        TIMEOUT 30 LABELS unit
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-export-preview-wheel-tests
        COMMAND snow-shot-export-dialog-workflow-tests --wheel-zoom -platform offscreen)
    add_test(NAME snow-shot-export-preview-hint-tests
        COMMAND snow-shot-export-dialog-workflow-tests --zoom-hint -platform offscreen)
    set_tests_properties(snow-shot-export-preview-hint-tests PROPERTIES
        TIMEOUT 30 LABELS unit
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-export-preview-wheel-tests PROPERTIES
        TIMEOUT 30 LABELS unit SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    # These tests drive QWidget events synchronously. Cocoa menu tracking has its
    # own event loop and is exercised by snow-shot-action-popup-native-tests.
    set_tests_properties(
        snow-shot-export-dialog-workflow-tests snow-shot-export-dialog-shortcut-tests
        PROPERTIES ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    set_tests_properties(snow-shot-export-dialog-shortcut-tests PROPERTIES
        TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-save-format-tests
        COMMAND snow-shot-export-dialog-workflow-tests --remember-format)
    set_tests_properties(snow-shot-save-format-tests PROPERTIES
        TIMEOUT 90
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        LABELS "unit")
    add_test(NAME snow-shot-export-dialog-pipeline-tests
        COMMAND snow-shot-export-dialog-workflow-tests --optimized-pipeline)
    add_test(NAME snow-shot-export-dialog-placement-tests
        COMMAND snow-shot-export-dialog-workflow-tests --placement)
    set_tests_properties(snow-shot-export-dialog-placement-tests PROPERTIES
        TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    set_tests_properties(snow-shot-export-dialog-workflow-tests PROPERTIES
        TIMEOUT 180 RUN_SERIAL TRUE
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    set_tests_properties(snow-shot-export-dialog-pipeline-tests PROPERTIES
        TIMEOUT 90
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-export-artifact-tests
        src/presentation/ocr/screenshotocrpresentation.cpp
        src/presentation/ocr/screenshotocrtextlayout.cpp
        tests/screenshot_export_artifact_tests.cpp
        tests/screenshot_export_row_performance_benchmark.cpp
        include/snapx/presentation/screenshotclipboardservice.h
        include/snapx/presentation/screenshotexportartifact.h
        include/snapx/presentation/screenshotexportcoordinator.h
        include/snapx/presentation/screenshotresultcompositor.h
        src/presentation/overlay/screenshotselectionshadowrenderer.cpp
        src/presentation/services/screenshotclipboardservice.cpp
        src/presentation/services/screenshotexportartifact.cpp
        src/presentation/services/screenshotimagefileservice.cpp
        src/presentation/services/screenshotpdfexport.cpp
        include/snapx/presentation/screenshotexportcoordinator.h
        src/presentation/services/screenshotexportpinnedsource.cpp
        src/presentation/ocr/screenshotrecognitionimage.cpp
    )
    target_include_directories(snow-shot-export-artifact-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/image"
        "${CMAKE_CURRENT_SOURCE_DIR}/../draw_engine_qt/crates/draw-engine-c/include"
    )
    target_link_libraries(snow-shot-export-artifact-tests PRIVATE
        snapx_diagnostics
        snapx_image_codec
        snapx_storage
        snow_draw_engine_qt_canvas
        adqt::widgets
        Qt6::Widgets
    )
    if(WIN32)
        target_link_libraries(snow-shot-export-artifact-tests PRIVATE user32)
    endif()
    add_test(NAME snow-shot-export-artifact-tests COMMAND snow-shot-export-artifact-tests)
    add_test(NAME snow-shot-hidpi-image-scaling-export-tests
        COMMAND snow-shot-export-artifact-tests --hidpi-scaling-only)
    set_tests_properties(snow-shot-hidpi-image-scaling-export-tests PROPERTIES
        LABELS unit TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-export-file-encoding-tests
        COMMAND snow-shot-export-artifact-tests --file-encodings-only -platform offscreen)
    set_tests_properties(snow-shot-export-file-encoding-tests PROPERTIES LABELS unit TIMEOUT 120)
    add_test(NAME snow-shot-export-compositor-cache-tests
        COMMAND snow-shot-export-artifact-tests --compositor-cache-only -platform offscreen)
    add_test(NAME snow-shot-export-subscriber-lifecycle-tests
        COMMAND snow-shot-export-artifact-tests --subscriber-lifecycle-only -platform offscreen)
    set_tests_properties(snow-shot-export-compositor-cache-tests snow-shot-export-subscriber-lifecycle-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-export-window-variables-tests
        COMMAND snow-shot-export-artifact-tests --window-variables-only)
    set_tests_properties(snow-shot-export-window-variables-tests PROPERTIES LABELS unit RUN_SERIAL TRUE)

    add_test(NAME snow-shot-clipboard-file-export-tests
        COMMAND snow-shot-export-artifact-tests --clipboard-files-only)
    set_tests_properties(snow-shot-clipboard-file-export-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-configured-save-directory-tests
        COMMAND snow-shot-export-artifact-tests --configured-directory-only)
    set_tests_properties(snow-shot-configured-save-directory-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-pinned-export-lifetime-tests
        COMMAND snow-shot-export-artifact-tests --pinned-lifetime-only)
    set_tests_properties(snow-shot-pinned-export-lifetime-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    get_target_property(_snow_mcp_test_sources snow-shot-export-artifact-tests SOURCES)
    list(REMOVE_ITEM _snow_mcp_test_sources tests/screenshot_export_artifact_tests.cpp
        tests/screenshot_export_row_performance_benchmark.cpp)
    add_executable(snow-shot-cloud-upload-tests ${_snow_mcp_test_sources} tests/cloud_upload_tests.cpp)
    target_include_directories(snow-shot-cloud-upload-tests PRIVATE include src/image)
    target_link_libraries(snow-shot-cloud-upload-tests PRIVATE snapx_cloud_upload snapx_settings
        snapx_diagnostics snapx_image_codec snapx_storage snow_draw_engine_qt_canvas ant_design_qt Qt6::Widgets)
    if(WIN32)
        target_link_libraries(snow-shot-cloud-upload-tests PRIVATE user32)
    endif()
    snapx_add_translations(snow-shot-cloud-upload-tests)
    snapx_import_offscreen_platform(snow-shot-cloud-upload-tests)
    add_test(NAME snow-shot-cloud-upload-tests COMMAND snow-shot-cloud-upload-tests -platform offscreen)
    add_test(NAME snow-shot-cloud-upload-settings-tests
        COMMAND snow-shot-cloud-upload-tests --settings-only -platform offscreen)
    set_tests_properties(snow-shot-cloud-upload-tests snow-shot-cloud-upload-settings-tests
        PROPERTIES LABELS "unit" TIMEOUT 90
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_executable(snow-shot-mcp-tests ${_snow_mcp_test_sources}
        tests/screenshot_mcp_tests.cpp
        include/snapx/app/mcp/screenshotmcpserver.h
        include/snapx/app/mcp/screenshotmcpsession.h
        src/app/mcp/screenshotmcpserver.cpp
        src/app/mcp/screenshotmcpsession.cpp
        src/presentation/selection/screenshotselectionmodel.cpp
        src/presentation/selection/screenshotselectiongeometry.cpp
        src/presentation/selection/screenshotselectionparams.cpp
        src/presentation/core/screenshotgeometry.cpp
        src/platform/windows/monitorgeometry.cpp)
    target_include_directories(snow-shot-mcp-tests PRIVATE include src/image)
    target_link_libraries(snow-shot-mcp-tests PRIVATE snapx_diagnostics
        snapx_image_codec snapx_storage snow_draw_engine_qt_canvas ant_design_qt Qt6::Widgets Qt6::Network)
    if(WIN32)
        target_link_libraries(snow-shot-mcp-tests PRIVATE user32 advapi32)
    endif()
    snapx_import_offscreen_platform(snow-shot-mcp-tests)
    add_test(NAME snow-shot-mcp-tests COMMAND snow-shot-mcp-tests -platform offscreen)
    add_test(NAME snow-shot-mcp-save-formats-tests
        COMMAND snow-shot-mcp-tests --save-formats-only -platform offscreen)
    set_tests_properties(snow-shot-mcp-save-formats-tests PROPERTIES LABELS unit TIMEOUT 120)
    add_test(NAME snow-shot-mcp-selection-style-tests
        COMMAND snow-shot-mcp-tests --selection-style-only -platform offscreen)
    set_tests_properties(snow-shot-mcp-selection-style-tests PROPERTIES LABELS "unit" TIMEOUT 30)
    add_test(NAME snow-shot-mcp-replay-lifecycle-tests
        COMMAND snow-shot-mcp-tests --replay-lifecycle-only -platform offscreen)
    set_tests_properties(snow-shot-mcp-replay-lifecycle-tests PROPERTIES LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-mcp-transport-tests
        COMMAND snow-shot-mcp-tests --transport-only -platform offscreen)
    set_tests_properties(snow-shot-mcp-transport-tests PROPERTIES LABELS "unit" TIMEOUT 30
        SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-mcp-workflow-operations-tests
        COMMAND snow-shot-mcp-tests --workflow-operations-only -platform offscreen)
    set_tests_properties(snow-shot-mcp-workflow-operations-tests PROPERTIES LABELS "unit" TIMEOUT 30
        SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-stroke-rendering-mcp-tests
        COMMAND snow-shot-mcp-tests --stroke-rendering-only -platform offscreen)
    set_tests_properties(snow-shot-stroke-rendering-mcp-tests PROPERTIES
        LABELS "unit" TIMEOUT 60 SNOW_TEST_CROSS_PLATFORM TRUE)
    add_test(NAME snow-shot-speech-bubble-mcp-capabilities-tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_mcp_capabilities.py"
            --speech-bubble-only)
    set_tests_properties(snow-shot-speech-bubble-mcp-capabilities-tests PROPERTIES TIMEOUT 30 LABELS unit)
    add_test(NAME snow-shot-border-fill-mcp-tests
        COMMAND snow-shot-mcp-tests --border-fill-only -platform offscreen)
    set_tests_properties(snow-shot-border-fill-mcp-tests PROPERTIES TIMEOUT 30 LABELS unit)
    add_test(NAME snow-shot-magnifier-mcp-style-tests
        COMMAND snow-shot-mcp-tests --magnifier-only -platform offscreen)
    set_tests_properties(snow-shot-magnifier-mcp-style-tests PROPERTIES TIMEOUT 30 LABELS unit)
    if(Python3_Interpreter_FOUND)
        add_test(NAME snow-shot-magnifier-mcp-capabilities-tests
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_mcp_capabilities.py"
                --magnifier-only)
        set_tests_properties(snow-shot-magnifier-mcp-capabilities-tests PROPERTIES TIMEOUT 30 LABELS unit)
    endif()
    if(SNAPX_ENABLE_MCP)
        add_test(NAME snow-shot-mcp-stdio-tests
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/mcp_stdio_tests.py"
                "$<TARGET_FILE_DIR:snapx>/$<TARGET_FILE_NAME:snapx_mcp>")
        set_tests_properties(snow-shot-mcp-stdio-tests PROPERTIES TIMEOUT 45 LABELS unit)
        add_test(NAME snow-shot-mcp-capabilities-tests
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_mcp_capabilities.py")
        set_tests_properties(snow-shot-mcp-capabilities-tests PROPERTIES TIMEOUT 30 LABELS unit)
        add_test(NAME snow-shot-angle-mcp-capabilities-tests
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_mcp_capabilities.py"
                --angle-only)
        set_tests_properties(snow-shot-angle-mcp-capabilities-tests PROPERTIES TIMEOUT 30 LABELS unit)
    endif()

    set_tests_properties(snow-shot-mcp-tests PROPERTIES TIMEOUT 90 LABELS unit
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_test(NAME snow-shot-quick-save-command-tests
        COMMAND snow-shot-floating-toolbar-drag-tests --quick-save-only -platform offscreen)
    add_test(NAME snow-shot-quick-save-layout-storage-tests
        COMMAND snow-shot-application-storage-tests --toolbar-layout-only)
    add_test(NAME snow-shot-quick-save-export-tests
        COMMAND snow-shot-export-artifact-tests --quick-save-only)
    add_test(NAME snow-shot-pinned-hidden-text-selection-restore-tests
        COMMAND snow-shot-pinned-window-tests --hidden-text-selection-restore-only)
    add_test(NAME snow-shot-pinned-hidden-text-selection-tests
        COMMAND snow-shot-pinned-window-tests --hidden-text-selection-only -platform offscreen)
    add_test(NAME snow-shot-pinned-recognition-save-tests
        COMMAND snow-shot-pinned-window-tests --recognition-save-only -platform offscreen)
    add_test(NAME snow-shot-pinned-ocr-highlighting-tests
        COMMAND snow-shot-pinned-window-tests --ocr-highlighting-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-ocr-highlighting-tests PROPERTIES LABELS "unit" TIMEOUT 90
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-pinned-recognition-save-tests PROPERTIES LABELS "unit" TIMEOUT 90)
    add_test(NAME snow-shot-pinned-shared-image-export-tests
        COMMAND snow-shot-pinned-window-tests --shared-image-export-only -platform offscreen)
    add_test(NAME snow-shot-pin-execution-autosave-tests
        COMMAND snow-shot-pinned-window-tests --pin-execution-autosave-only -platform offscreen)
    set_tests_properties(snow-shot-pin-execution-autosave-tests PROPERTIES
        LABELS "unit" TIMEOUT 90
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-pinned-shared-image-export-tests PROPERTIES
        LABELS "unit" TIMEOUT 90
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-pinned-opacity-export-tests
        COMMAND snow-shot-pinned-window-tests --opacity-export-only -platform offscreen)
    set_tests_properties(snow-shot-pinned-opacity-export-tests PROPERTIES
        LABELS "unit" TIMEOUT 90)
    add_test(NAME snow-shot-pinned-quick-save-tests
        COMMAND snow-shot-pinned-window-tests --quick-save-only -platform $<IF:$<PLATFORM_ID:Darwin>,offscreen,windows>)
    set_tests_properties(snow-shot-pinned-quick-save-tests PROPERTIES LABELS "unit;windows")
    add_test(NAME snow-shot-quick-save-toolbar-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --quick-save-only -platform offscreen)
    set_tests_properties(snow-shot-quick-save-export-tests snow-shot-pinned-quick-save-tests
        snow-shot-quick-save-toolbar-tests snow-shot-quick-save-command-tests
        snow-shot-quick-save-layout-storage-tests PROPERTIES TIMEOUT 90
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    set_tests_properties(snow-shot-export-artifact-tests PROPERTIES
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-angle-annotation-integration-tests
        tests/angle_annotation_integration_tests.cpp
        src/presentation/core/screenshotcanvastoolstyles.cpp)
    target_include_directories(snow-shot-angle-annotation-integration-tests PRIVATE include)
    target_link_libraries(snow-shot-angle-annotation-integration-tests PRIVATE
        snapx_storage snapx_window_shortcuts snow_draw_engine_qt_canvas
        ant_design_qt adqt_icon_core ant_design_icons_qt Qt6::Widgets)
    snapx_import_offscreen_platform(snow-shot-angle-annotation-integration-tests)
    add_test(NAME snow-shot-angle-annotation-integration-tests
        COMMAND snow-shot-angle-annotation-integration-tests -platform offscreen)
    set_tests_properties(snow-shot-angle-annotation-integration-tests PROPERTIES
        LABELS "unit" TIMEOUT 60 SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-bracket-annotation-integration-tests
        tests/bracket_annotation_integration_tests.cpp
        src/presentation/core/screenshotcanvastoolstyles.cpp)
    target_include_directories(snow-shot-bracket-annotation-integration-tests PRIVATE include)
    target_link_libraries(snow-shot-bracket-annotation-integration-tests PRIVATE
        snapx_storage snapx_window_shortcuts snow_draw_engine_qt_canvas
        ant_design_qt adqt_icon_core ant_design_icons_qt Qt6::Widgets)
    snapx_import_offscreen_platform(snow-shot-bracket-annotation-integration-tests)
    add_test(NAME snow-shot-bracket-annotation-integration-tests
        COMMAND snow-shot-bracket-annotation-integration-tests -platform offscreen)
    set_tests_properties(snow-shot-bracket-annotation-integration-tests PROPERTIES
        LABELS "unit" TIMEOUT 60 SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-distance-annotation-integration-tests
        tests/distance_annotation_integration_tests.cpp
        src/presentation/core/screenshotcanvastoolstyles.cpp)
    target_include_directories(snow-shot-distance-annotation-integration-tests PRIVATE include)
    target_link_libraries(snow-shot-distance-annotation-integration-tests PRIVATE
        snapx_storage snapx_window_shortcuts snow_draw_engine_qt_canvas
        ant_design_qt adqt_icon_core ant_design_icons_qt Qt6::Widgets)
    snapx_import_offscreen_platform(snow-shot-distance-annotation-integration-tests)
    add_test(NAME snow-shot-distance-annotation-integration-tests
        COMMAND snow-shot-distance-annotation-integration-tests -platform offscreen)
    set_tests_properties(snow-shot-distance-annotation-integration-tests PROPERTIES
        LABELS "unit" TIMEOUT 60 SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-speech-bubble-integration-tests
        tests/speech_bubble_integration_tests.cpp
        src/presentation/core/screenshotcanvastoolstyles.cpp)
    target_include_directories(snow-shot-speech-bubble-integration-tests PRIVATE include)
    target_link_libraries(snow-shot-speech-bubble-integration-tests PRIVATE
        snapx_storage snapx_window_shortcuts snow_draw_engine_qt_canvas
        ant_design_qt adqt_icon_core ant_design_icons_qt Qt6::Widgets)
    snapx_import_offscreen_platform(snow-shot-speech-bubble-integration-tests)
    add_test(NAME snow-shot-speech-bubble-integration-tests
        COMMAND snow-shot-speech-bubble-integration-tests -platform offscreen)
    set_tests_properties(snow-shot-speech-bubble-integration-tests PROPERTIES
        LABELS "unit" TIMEOUT 60 SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    add_executable(snow-shot-screenshot-tool-palette-tests
        tests/screenshot_tool_palette_tests.cpp
        tests/screenshot_style_binding_tests.cpp
        tests/sync_tool_colors_tests.cpp
        tests/screenshot_selected_filter_style_tests.cpp
        include/snapx/presentation/languagemanager.h
        include/snapx/presentation/screenshottoolpalette.h
        include/snapx/presentation/styles/thememanager.h
        src/presentation/components/icons/icons.cpp
        src/presentation/core/screenshotcanvastoolstyles.cpp
        src/presentation/core/screenshotstylebinding.cpp
        src/presentation/services/languagemanager.cpp
        src/presentation/tools/screenshottoolbarmainpanel.cpp
        src/presentation/tools/screenshottoolpalettebuttons.cpp
        src/presentation/tools/screenshottoolpalettestylecontrols.cpp
        src/presentation/tools/screenshottoolpalettestylecomponents.cpp
        src/presentation/tools/screenshottoolpalettestylemodel.cpp
        src/presentation/tools/screenshottoolpalettestylepresets.cpp
        src/presentation/tools/screenshottoolpalette.cpp
        src/presentation/recording/recordingaudiogainpopover.cpp
        src/presentation/recording/recordingaudiogainpopover.h
        src/presentation/styles/thememanager.cpp
        src/presentation/styles/themecolorscheme.cpp
    )
    target_include_directories(snow-shot-screenshot-tool-palette-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_compile_definitions(snow-shot-screenshot-tool-palette-tests PRIVATE
        SNAPX_TEST_HOOKS=1
    )
    target_link_libraries(snow-shot-screenshot-tool-palette-tests PRIVATE
        adqt_icon_core
        ant_design_icons_qt
        ant_design_qt
        Qt6::Widgets
        snow_draw_engine_qt_canvas
    )
    target_sources(snow-shot-screenshot-tool-palette-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../test-support/fonts/recording_test_fonts.qrc")
    snapx_add_translations(snow-shot-screenshot-tool-palette-tests)
    add_test(NAME snow-shot-annotation-option-cycle-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --annotation-option-cycle-only -platform offscreen)
    set_tests_properties(snow-shot-annotation-option-cycle-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    add_test(NAME snow-shot-custom-color-presets-toolbar-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --custom-color-presets-only -platform offscreen)
    set_tests_properties(snow-shot-custom-color-presets-toolbar-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-ocr-text-options-toolbar-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --ocr-translation-only -platform offscreen)
    set_tests_properties(snow-shot-ocr-text-options-toolbar-tests PROPERTIES LABELS "unit" TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-selection-display-unit-toolbar-tests
        COMMAND snow-shot-floating-toolbar-drag-tests --selection-unit-only -platform offscreen)
    set_tests_properties(snow-shot-selection-display-unit-toolbar-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-move-region-toolbar-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --move-options-only -platform offscreen)
    set_tests_properties(snow-shot-move-region-toolbar-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-region-switcher-style-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --region-switcher-only -platform offscreen)
    set_tests_properties(snow-shot-region-switcher-style-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-screenshot-serial-number-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --serial-number-only -platform offscreen)
    set_tests_properties(snow-shot-screenshot-serial-number-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(
        NAME snow-shot-screenshot-tool-palette-tests
        COMMAND snow-shot-screenshot-tool-palette-tests
    )
    add_test(NAME snow-shot-border-fill-controls-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --border-fill-only -platform offscreen)
    set_tests_properties(snow-shot-border-fill-controls-tests PROPERTIES TIMEOUT 60 LABELS unit)
    add_test(NAME snow-shot-screenshot-tool-palette-distance-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --distance-only -platform offscreen)
    set_tests_properties(snow-shot-screenshot-tool-palette-distance-tests
        PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-screenshot-tool-palette-magnifier-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --magnifier-only -platform offscreen)
    set_tests_properties(snow-shot-screenshot-tool-palette-magnifier-tests
        PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-screenshot-tool-palette-bracket-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --bracket-only -platform offscreen)
    set_tests_properties(snow-shot-screenshot-tool-palette-bracket-tests
        PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-screenshot-tool-palette-angle-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --angle-only -platform offscreen)
    set_tests_properties(snow-shot-screenshot-tool-palette-angle-tests
        PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-scrolling-toolbar-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --scrolling-only -platform offscreen)
    add_test(NAME snow-shot-arrow-outline-toolbar-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --arrow-outline-only -platform offscreen)
    set_tests_properties(snow-shot-arrow-outline-toolbar-tests PROPERTIES LABELS "unit" TIMEOUT 60 SNOW_TEST_CROSS_PLATFORM TRUE)
    add_test(NAME snow-shot-text-style-toolbar-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --text-style-only -platform offscreen)
    set_tests_properties(snow-shot-text-style-toolbar-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-text-alignment-editing-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --text-alignment-only -platform offscreen)
    set_tests_properties(snow-shot-text-alignment-editing-tests PROPERTIES
        LABELS "unit" TIMEOUT 60 SNOW_TEST_CROSS_PLATFORM TRUE)
    set_tests_properties(snow-shot-scrolling-toolbar-tests PROPERTIES LABELS "unit"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-screenshot-tool-palette-remembered-drawing-tool-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --remembered-drawing-tool-only
            -platform offscreen)
    set_tests_properties(snow-shot-screenshot-tool-palette-remembered-drawing-tool-tests
        PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-eraser-toolbar-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --eraser-only -platform offscreen)
    set_tests_properties(snow-shot-eraser-toolbar-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-eraser-source-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --eraser-source-only -platform offscreen)
    set_tests_properties(snow-shot-eraser-source-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-style-commit-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --style-commit-only -platform offscreen)
    set_tests_properties(snow-shot-style-commit-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-sync-tool-colors-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --sync-tool-colors-only -platform offscreen)
    set_tests_properties(snow-shot-sync-tool-colors-tests PROPERTIES LABELS "unit" TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-canvas-tool-bindings-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --canvas-tool-bindings-only
            -platform offscreen)
    set_tests_properties(snow-shot-canvas-tool-bindings-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-watermark-persistence-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --watermark-persistence-only
            -platform offscreen)
    add_test(NAME snow-shot-watermark-template-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --watermark-template-only
            -platform offscreen)
    set_tests_properties(snow-shot-watermark-persistence-tests snow-shot-watermark-template-tests
        PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-spotlight-wheel-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --spotlight-wheel-only -platform offscreen)
    set_tests_properties(snow-shot-spotlight-wheel-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-spotlight-shape-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --spotlight-shape-only -platform offscreen)
    set_tests_properties(snow-shot-spotlight-shape-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-watermark-template-width-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --watermark-template-width-only
            -platform offscreen)
    set_tests_properties(snow-shot-watermark-template-width-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-draw-template-toolbar-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --draw-template-only -platform offscreen)
    set_tests_properties(snow-shot-draw-template-toolbar-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-toolbar-popup-recovery-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --popup-recovery-only -platform offscreen)
    set_tests_properties(snow-shot-toolbar-popup-recovery-tests PROPERTIES LABELS "unit" TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-toolbar-popover-lifecycle-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --popover-lifecycle-only
            -platform offscreen)
    set_tests_properties(snow-shot-toolbar-popover-lifecycle-tests PROPERTIES LABELS "unit"
        TIMEOUT 90
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-retired-style-editor-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --retired-style-editors-only -platform offscreen)
    set_tests_properties(snow-shot-retired-style-editor-tests PROPERTIES LABELS "unit" TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-toolbar-popover-hover-switching-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --popover-hover-switching-only
            -platform offscreen)
    set_tests_properties(snow-shot-toolbar-popover-hover-switching-tests PROPERTIES LABELS "unit"
        TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-cloud-upload-toolbar-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --cloud-upload-only -platform offscreen)
    set_tests_properties(snow-shot-cloud-upload-toolbar-tests PROPERTIES LABELS "unit" TIMEOUT 45
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(
        NAME snow-shot-screenshot-action-toolbar-layout-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --action-toolbar-layout-only
    )
    add_test(NAME snow-shot-screenshot-result-toolbar-layout-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --screenshot-result-layout-only
                -platform offscreen)
    set_tests_properties(snow-shot-screenshot-result-toolbar-layout-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(
        NAME snow-shot-toolbar-color-input-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --color-input-only -platform offscreen
    )
    add_test(
        NAME snow-shot-screenshot-tool-shortcut-toggle-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --tool-shortcuts-only
    )
    add_test(NAME snow-shot-hidden-toolbar-shortcut-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --hidden-tools-only -platform offscreen)
    add_test(NAME snow-shot-annotation-toolbar-layout-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --toolbar-layout-only -platform offscreen)
    add_test(NAME snow-shot-toolbar-group-button-settings-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --first-group-button-only -platform offscreen)
    set_tests_properties(snow-shot-toolbar-group-button-settings-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-annotation-toolbar-layout-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-hidden-toolbar-shortcut-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-screenshot-action-shortcut-display-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --screenshot-actions-tooltips-only
            -platform offscreen)
    set_tests_properties(snow-shot-screenshot-action-shortcut-display-tests PROPERTIES LABELS "unit")
    add_test(
        NAME snow-shot-screenshot-shortcut-tooltip-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --shortcut-tooltips-only
    )
    add_test(
        NAME snow-shot-screenshot-selection-reset-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --selection-reset-only
    )
    add_test(
        NAME snow-shot-screen-recording-toolbar-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --recording-controls-only
    )
    add_test(
        NAME snow-shot-toolbar-shared-controls-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --color-control-styles-only
    )
    add_test(NAME snow-shot-pressure-brush-toolbar-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --pressure-brush-only -platform offscreen)
    set_tests_properties(snow-shot-pressure-brush-toolbar-tests PROPERTIES
        LABELS "unit" TIMEOUT 60 SNOW_TEST_CROSS_PLATFORM TRUE)
    add_test(NAME snow-shot-stroke-rendering-toolbar-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --stroke-rendering-only -platform offscreen)
    set_tests_properties(snow-shot-stroke-rendering-toolbar-tests PROPERTIES
        LABELS "unit" TIMEOUT 60 SNOW_TEST_CROSS_PLATFORM TRUE)
    add_test(NAME snow-shot-styled-template-storage-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --styled-template-storage-only -platform offscreen)
    set_tests_properties(snow-shot-styled-template-storage-tests PROPERTIES
        LABELS "unit" TIMEOUT 60 SNOW_TEST_CROSS_PLATFORM TRUE)
    set_tests_properties(snow-shot-toolbar-shared-controls-tests PROPERTIES TIMEOUT 180)
    add_test(
        NAME snow-shot-screenshot-toolbar-i18n-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --dynamic-i18n-only
    )
    set_tests_properties(
        snow-shot-screenshot-tool-palette-tests
        snow-shot-screenshot-tool-palette-remembered-drawing-tool-tests
        snow-shot-screenshot-action-toolbar-layout-tests
        snow-shot-screenshot-tool-shortcut-toggle-tests
        snow-shot-hidden-toolbar-shortcut-tests
        snow-shot-screenshot-shortcut-tooltip-tests
        snow-shot-screenshot-selection-reset-tests
        snow-shot-screen-recording-toolbar-tests
        snow-shot-toolbar-shared-controls-tests
        snow-shot-pressure-brush-toolbar-tests
        snow-shot-screenshot-toolbar-i18n-tests
        PROPERTIES
        ENVIRONMENT
            "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-screenshot-selection-toolbar-hover-tests
        tests/screenshot_selection_toolbar_hover_tests.cpp
        include/snapx/presentation/screenshotselectiontoolbarwidget.h
        src/presentation/components/icons/icons.cpp
        src/presentation/selection/screenshotselectiontoolbarwidget.cpp
        src/presentation/selection/screenshotselectiontoolbarwidgets.h
        src/presentation/selection/screenshotselectiontoolbarwidgets.cpp
    )
    snapx_import_offscreen_platform(snow-shot-screenshot-selection-toolbar-hover-tests)
    target_include_directories(snow-shot-screenshot-selection-toolbar-hover-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/presentation/selection"
    )
    target_link_libraries(snow-shot-screenshot-selection-toolbar-hover-tests PRIVATE
        snapx_window_shortcuts
        adqt::widgets
        adqt_icon_core
        ant_design_icons_qt
        Qt6::Widgets
        snow_draw_engine_qt_canvas
    )
    add_test(
        NAME snow-shot-screenshot-selection-toolbar-hover-tests
        COMMAND snow-shot-screenshot-selection-toolbar-hover-tests
    )
    add_test(
        NAME snow-shot-screenshot-selection-toolbar-compact-ratio-tests
        COMMAND snow-shot-screenshot-selection-toolbar-hover-tests --compact-ratio-tests
    )
    add_test(
        NAME snow-shot-screenshot-selection-toolbar-icon-centering-tests
        COMMAND snow-shot-screenshot-selection-toolbar-hover-tests --icon-centering-tests
    )
    add_test(
        NAME snow-shot-screenshot-selection-toolbar-popup-regression-tests
        COMMAND snow-shot-screenshot-selection-toolbar-hover-tests --popup-regression-tests
    )
    set_tests_properties(snow-shot-screenshot-selection-toolbar-popup-regression-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        LABELS "unit"
    )
    set_tests_properties(snow-shot-screenshot-selection-toolbar-icon-centering-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        LABELS "unit"
    )
    set_tests_properties(snow-shot-screenshot-selection-toolbar-compact-ratio-tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        LABELS "unit"
    )
    set_tests_properties(snow-shot-screenshot-selection-toolbar-hover-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        LABELS "unit" SNOW_TEST_CROSS_PLATFORM TRUE TIMEOUT 60
    )
    if(WIN32)
        add_test(NAME snow-shot-screenshot-selection-toolbar-native-tests
            COMMAND snow-shot-screenshot-selection-toolbar-hover-tests -platform windows)
        set_tests_properties(snow-shot-screenshot-selection-toolbar-native-tests PROPERTIES
            ENVIRONMENT
                "QT_QPA_PLATFORM=windows;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QWindowsIntegrationPlugin>"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
            LABELS "interactive;windows" RUN_SERIAL TRUE TIMEOUT 60
        )
    endif()

    add_executable(snow-shot-screenshot-toolbar-remembered-tool-tests
        tests/screenshot_toolbar_remembered_tool_tests.cpp
        src/presentation/core/screenshotinteractionstate.cpp
        src/presentation/core/screenshotintelligentselectionmodel.cpp
        src/presentation/overlay/screenshotoverlayinputhandler.cpp
        src/presentation/overlay/screenshotoverlayshortcutcontroller.cpp
        src/presentation/selection/screenshotselectiongeometry.cpp
        src/presentation/selection/screenshotselectionmodel.cpp
        src/presentation/selection/screenshotselectionparams.cpp
        src/presentation/toolbar/screenshottoolbarpresentationstatefactory.cpp
        include/snapx/presentation/screenshotfloatingtoolpalettewindow.h
        include/snapx/presentation/screenshottoolbarwindow.h
        include/snapx/presentation/screenshottoolpalette.h
        include/snapx/presentation/screenshottoolpalettehost.h
        include/snapx/presentation/styles/thememanager.h
        src/presentation/components/icons/icons.cpp
        src/platform/windows/monitorgeometry.cpp
        src/presentation/core/screenshotgeometry.cpp
        src/presentation/core/screenshotcanvastoolstyles.cpp
        src/presentation/core/screenshotstylebinding.cpp
        src/presentation/tools/screenshotfloatingtoolpalettenative.cpp
        src/presentation/tools/screenshotfloatingtoolpalettewindow.cpp
        src/presentation/tools/screenshottoolbarmainpanel.cpp
        src/presentation/tools/screenshottoolpalettebuttons.cpp
        src/presentation/tools/screenshottoolpalettehost.cpp
        src/presentation/tools/screenshottoolpalettestylecontrols.cpp
        src/presentation/tools/screenshottoolpalettestylecomponents.cpp
        src/presentation/tools/screenshottoolpalettestylemodel.cpp
        src/presentation/tools/screenshottoolpalettestylepresets.cpp
        src/presentation/tools/screenshottoolpalette.cpp
        src/presentation/recording/recordingaudiogainpopover.cpp
        src/presentation/recording/recordingaudiogainpopover.h
        src/presentation/toolbar/screenshottoolbarwindow.cpp
        src/presentation/styles/thememanager.cpp
        src/presentation/styles/themecolorscheme.cpp
    )
    snapx_link_macos_window_platform(snow-shot-screenshot-toolbar-remembered-tool-tests)
    target_include_directories(snow-shot-screenshot-toolbar-remembered-tool-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-screenshot-toolbar-remembered-tool-tests PRIVATE
        snapx_window_shortcuts
        adqt_icon_core
        ant_design_icons_qt
        ant_design_qt
        Qt6::Widgets
        snow_draw_engine_qt_canvas
        snapx_storage
    )
    if(WIN32)
        target_link_libraries(snow-shot-screenshot-toolbar-remembered-tool-tests PRIVATE comctl32)
    endif()
    snapx_import_offscreen_platform(snow-shot-screenshot-toolbar-remembered-tool-tests)
    add_test(NAME snow-shot-speech-bubble-command-tests
        COMMAND snow-shot-screenshot-toolbar-remembered-tool-tests --speech-bubble-only -platform offscreen)
    set_tests_properties(snow-shot-speech-bubble-command-tests PROPERTIES
        LABELS "unit" SNOW_TEST_CROSS_PLATFORM TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-scrolling-interval-command-tests
        COMMAND snow-shot-screenshot-toolbar-remembered-tool-tests --scrolling-interval-only -platform offscreen)
    add_test(NAME snow-shot-edit-selection-toolbar-visibility-tests
        COMMAND snow-shot-screenshot-toolbar-remembered-tool-tests --edit-selection-toolbar-only -platform offscreen)
    add_test(NAME snow-shot-selection-toolbar-lifecycle-tests
        COMMAND snow-shot-screenshot-toolbar-remembered-tool-tests --selection-toolbar-lifecycle-only -platform offscreen)
    set_tests_properties(snow-shot-edit-selection-toolbar-visibility-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-selection-toolbar-lifecycle-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-eraser-commands-tests
        COMMAND snow-shot-screenshot-toolbar-remembered-tool-tests --eraser-only -platform offscreen)
    set_tests_properties(snow-shot-eraser-commands-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-screenshot-toolbar-remembered-tool-tests
        COMMAND snow-shot-screenshot-toolbar-remembered-tool-tests)
    set_tests_properties(snow-shot-scrolling-interval-command-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    set_tests_properties(snow-shot-screenshot-toolbar-remembered-tool-tests
        snow-shot-scrolling-interval-command-tests PROPERTIES
        RUN_SERIAL TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-global-canvas-tests
        tests/global_canvas_tests.cpp
        tests/global_canvas_laser_tests.cpp
        src/presentation/services/screenshotcanvascolorsampler.cpp
        src/presentation/services/screenshotcanvascolorsamplerwindow.cpp
        include/snapx/presentation/globalcanvascontroller.h
        src/presentation/globalcanvas/globalcanvascontroller.cpp
        src/presentation/globalcanvas/globalcanvasplatform.cpp
        src/platform/physicalcursor.cpp
        include/snapx/presentation/screenshotfloatingtoolpalettewindow.h
        include/snapx/presentation/screenshottoolpalette.h
        include/snapx/presentation/screenshottoolpalettehost.h
        include/snapx/presentation/styles/thememanager.h
        src/presentation/components/icons/icons.cpp
        src/platform/windows/monitorgeometry.cpp
        src/presentation/core/screenshotgeometry.cpp
        src/presentation/core/screenshotcanvastoolstyles.cpp
        src/presentation/core/screenshotstylebinding.cpp
        src/presentation/tools/screenshotfloatingtoolpalettenative.cpp
        src/presentation/tools/screenshotfloatingtoolpalettewindow.cpp
        src/presentation/tools/screenshottoolbarmainpanel.cpp
        src/presentation/tools/screenshottoolpalettebuttons.cpp
        src/presentation/tools/screenshottoolpalettehost.cpp
        src/presentation/tools/screenshottoolpalettestylecontrols.cpp
        src/presentation/tools/screenshottoolpalettestylecomponents.cpp
        src/presentation/tools/screenshottoolpalettestylemodel.cpp
        src/presentation/tools/screenshottoolpalettestylepresets.cpp
        src/presentation/tools/screenshottoolpalette.cpp
        src/presentation/recording/recordingaudiogainpopover.cpp
        src/presentation/recording/recordingaudiogainpopover.h
        src/presentation/styles/thememanager.cpp
        src/presentation/styles/themecolorscheme.cpp
    )
    target_include_directories(snow-shot-global-canvas-tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(snow-shot-global-canvas-tests PRIVATE
        snapx_window_shortcuts snapx_storage snow_draw_engine_qt_canvas
        adqt_icon_core ant_design_icons_qt ant_design_qt Qt6::Widgets Qt6::GuiPrivate)
    snapx_link_macos_window_platform(snow-shot-global-canvas-tests)
    if(WIN32)
        target_sources(snow-shot-global-canvas-tests PRIVATE src/platform/windows/pinnedwindownative.cpp)
        target_link_libraries(snow-shot-global-canvas-tests PRIVATE Qt6::GuiPrivate comctl32)
    endif()
    if(WIN32)
        add_test(NAME snow-shot-global-canvas-native-tests
            COMMAND snow-shot-global-canvas-tests --native-only -platform windows)
        set_tests_properties(snow-shot-global-canvas-native-tests PROPERTIES
            LABELS "interactive;windows" RUN_SERIAL TRUE TIMEOUT 90
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
        add_test(NAME snow-shot-global-canvas-color-sampling-native-tests
            COMMAND snow-shot-global-canvas-tests --color-sampling-native-only -platform windows)
        set_tests_properties(snow-shot-global-canvas-color-sampling-native-tests PROPERTIES
            LABELS "interactive;windows" RUN_SERIAL TRUE TIMEOUT 30
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()
    if(APPLE)
        add_test(NAME snow-shot-global-canvas-platform-tests
            COMMAND snow-shot-global-canvas-tests --platform-only -platform offscreen)
        set_tests_properties(snow-shot-global-canvas-platform-tests PROPERTIES
            LABELS "unit;macos" TIMEOUT 30)
        foreach(_safe_area_scale IN ITEMS 1 2)
            add_test(NAME snow-shot-global-canvas-safe-area-${_safe_area_scale}-tests
                COMMAND snow-shot-global-canvas-tests --safe-area-only -platform offscreen)
            set_tests_properties(snow-shot-global-canvas-safe-area-${_safe_area_scale}-tests PROPERTIES
                LABELS "unit;macos" SNOW_TEST_CROSS_PLATFORM TRUE RUN_SERIAL TRUE TIMEOUT 30
                ENVIRONMENT "QT_SCALE_FACTOR=${_safe_area_scale}")
        endforeach()
        add_test(NAME snow-shot-global-canvas-native-tests
            COMMAND snow-shot-global-canvas-tests --native-only -platform cocoa)
        set_tests_properties(snow-shot-global-canvas-native-tests PROPERTIES
            LABELS "interactive;macos" RUN_SERIAL TRUE TIMEOUT 90)
        add_test(NAME snow-shot-global-canvas-window-shadow-native-tests
            COMMAND snow-shot-global-canvas-tests --window-shadow-only -platform cocoa)
        set_tests_properties(snow-shot-global-canvas-window-shadow-native-tests PROPERTIES
            LABELS "interactive;macos" RUN_SERIAL TRUE TIMEOUT 30)
    endif()
    snapx_import_offscreen_platform(snow-shot-global-canvas-tests)
    foreach(_laser_scale IN ITEMS 1 1.25 1.5 2)
        add_test(NAME snow-shot-global-canvas-laser-${_laser_scale}-tests
            COMMAND snow-shot-global-canvas-tests --laser-pointer-only -platform offscreen)
        set_tests_properties(snow-shot-global-canvas-laser-${_laser_scale}-tests PROPERTIES
            LABELS "unit" SNOW_TEST_CROSS_PLATFORM TRUE TIMEOUT 30
            ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT};QT_SCALE_FACTOR=${_laser_scale}"
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endforeach()
    if(WIN32)
        add_test(NAME snow-shot-global-canvas-laser-native-tests
            COMMAND snow-shot-global-canvas-tests --laser-native-only -platform windows)
        set_tests_properties(snow-shot-global-canvas-laser-native-tests PROPERTIES
            LABELS "interactive;windows" RUN_SERIAL TRUE TIMEOUT 30
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()
    add_test(NAME snow-shot-global-canvas-magnifier-availability-tests
        COMMAND snow-shot-global-canvas-tests --magnifier-availability-only -platform offscreen)
    set_tests_properties(snow-shot-global-canvas-magnifier-availability-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-global-canvas-click-through-opacity-tests
        COMMAND snow-shot-global-canvas-tests --click-through-opacity-only -platform offscreen)
    set_tests_properties(snow-shot-global-canvas-click-through-opacity-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-global-canvas-click-through-style-tests
        COMMAND snow-shot-global-canvas-tests --click-through-style-only -platform offscreen)
    set_tests_properties(snow-shot-global-canvas-click-through-style-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-global-canvas-angle-wheel-tests
        COMMAND snow-shot-global-canvas-tests --angle-wheel-only -platform offscreen)
    set_tests_properties(snow-shot-global-canvas-angle-wheel-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    add_test(NAME snow-shot-global-canvas-window-shadow-tests
        COMMAND snow-shot-global-canvas-tests --window-shadow-only -platform offscreen)
    set_tests_properties(snow-shot-global-canvas-window-shadow-tests PROPERTIES LABELS "unit")
    add_test(NAME snow-shot-global-canvas-history-shortcut-tests
        COMMAND snow-shot-global-canvas-tests --history-shortcuts-only -platform offscreen)
    set_tests_properties(snow-shot-global-canvas-history-shortcut-tests PROPERTIES
        LABELS "unit" TIMEOUT 90 RUN_SERIAL TRUE)
    add_test(NAME snow-shot-global-canvas-saved-style-tests
        COMMAND snow-shot-global-canvas-tests --saved-styles-only -platform offscreen)
    set_tests_properties(snow-shot-global-canvas-saved-style-tests PROPERTIES LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-global-canvas-quick-selection-settings-tests
        COMMAND snow-shot-global-canvas-tests --quick-selection-settings-only -platform offscreen)
    set_tests_properties(snow-shot-global-canvas-quick-selection-settings-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-global-canvas-tests COMMAND snow-shot-global-canvas-tests -platform offscreen)
    set_tests_properties(snow-shot-global-canvas-tests PROPERTIES LABELS "unit" TIMEOUT 90
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-global-canvas-eraser-tests
        COMMAND snow-shot-global-canvas-tests --eraser-only -platform offscreen)
    set_tests_properties(snow-shot-global-canvas-eraser-tests PROPERTIES LABELS "unit" TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-global-canvas-color-sampling-tests
        COMMAND snow-shot-global-canvas-tests --color-sampling-only -platform offscreen)
    set_tests_properties(snow-shot-global-canvas-color-sampling-tests PROPERTIES LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    if(WIN32)
        add_executable(snow-shot-screenshot-toolbar-fill-color-hover-tests
            tests/screenshot_toolbar_fill_color_hover_tests.cpp
            include/snapx/presentation/screenshotfloatingtoolpalettewindow.h
            include/snapx/presentation/screenshottoolbarwindow.h
            include/snapx/presentation/screenshottoolpalette.h
            include/snapx/presentation/screenshottoolpalettehost.h
            include/snapx/presentation/styles/thememanager.h
            src/presentation/components/icons/icons.cpp
            src/platform/windows/monitorgeometry.cpp
            src/presentation/core/screenshotgeometry.cpp
            src/presentation/core/screenshotcanvastoolstyles.cpp
        src/presentation/core/screenshotstylebinding.cpp
            src/presentation/tools/screenshotfloatingtoolpalettenative.cpp
            src/presentation/tools/screenshotfloatingtoolpalettewindow.cpp
            src/presentation/tools/screenshottoolbarmainpanel.cpp
            src/presentation/tools/screenshottoolpalettebuttons.cpp
            src/presentation/tools/screenshottoolpalettehost.cpp
            src/presentation/tools/screenshottoolpalettestylecontrols.cpp
            src/presentation/tools/screenshottoolpalettestylecomponents.cpp
            src/presentation/tools/screenshottoolpalettestylemodel.cpp
            src/presentation/tools/screenshottoolpalettestylepresets.cpp
            src/presentation/tools/screenshottoolpalette.cpp
            src/presentation/recording/recordingaudiogainpopover.cpp
            src/presentation/recording/recordingaudiogainpopover.h
            src/presentation/toolbar/screenshottoolbarwindow.cpp
            src/presentation/styles/thememanager.cpp
            src/presentation/styles/themecolorscheme.cpp
        )
        target_include_directories(
            snow-shot-screenshot-toolbar-fill-color-hover-tests
            PRIVATE
                "${CMAKE_CURRENT_SOURCE_DIR}/include"
        )
        target_link_libraries(
            snow-shot-screenshot-toolbar-fill-color-hover-tests
            PRIVATE
                adqt_icon_core
                ant_design_icons_qt
                ant_design_qt
                Qt6::Widgets
                snow_draw_engine_qt_canvas
                comctl32
        )
        add_test(
            NAME snow-shot-screenshot-toolbar-fill-color-hover-tests
            COMMAND snow-shot-screenshot-toolbar-fill-color-hover-tests
        )
        set_tests_properties(
            snow-shot-screenshot-toolbar-fill-color-hover-tests
            PROPERTIES
                LABELS "interactive;windows"
                RUN_SERIAL TRUE
                TIMEOUT 90
                ENVIRONMENT
                    "QT_QPA_PLATFORM=windows;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QWindowsIntegrationPlugin>"
                ENVIRONMENT_MODIFICATION
                    "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )

        # This is intentionally not registered with CTest. It creates native
        # always-on-top windows, moves the real cursor, and is designed for
        # explicit Release benchmarking sessions.
        add_executable(snow-shot-screenshot-toolbar-render-benchmark
            tests/screenshot_toolbar_render_benchmark.cpp
            include/snapx/presentation/screenshotfloatingtoolpalettewindow.h
            include/snapx/presentation/screenshottoolbarwindow.h
            include/snapx/presentation/screenshottoolpalette.h
            include/snapx/presentation/screenshottoolpalettehost.h
            include/snapx/presentation/styles/thememanager.h
            src/presentation/components/icons/icons.cpp
            src/platform/windows/monitorgeometry.cpp
            src/presentation/core/screenshotgeometry.cpp
            src/presentation/core/screenshotcanvastoolstyles.cpp
        src/presentation/core/screenshotstylebinding.cpp
            src/presentation/tools/screenshotfloatingtoolpalettenative.cpp
            src/presentation/tools/screenshotfloatingtoolpalettewindow.cpp
            src/presentation/tools/screenshottoolbarmainpanel.cpp
            src/presentation/tools/screenshottoolpalettebuttons.cpp
            src/presentation/tools/screenshottoolpalettehost.cpp
            src/presentation/tools/screenshottoolpalettestylecontrols.cpp
            src/presentation/tools/screenshottoolpalettestylecomponents.cpp
            src/presentation/tools/screenshottoolpalettestylemodel.cpp
            src/presentation/tools/screenshottoolpalettestylepresets.cpp
            src/presentation/tools/screenshottoolpalette.cpp
            src/presentation/recording/recordingaudiogainpopover.cpp
            src/presentation/recording/recordingaudiogainpopover.h
            src/presentation/tools/screenshottoolbarperfinstrumentation.h
            src/presentation/toolbar/screenshottoolbarwindow.cpp
            src/presentation/styles/thememanager.cpp
            src/presentation/styles/themecolorscheme.cpp
        )
        target_compile_definitions(
            snow-shot-screenshot-toolbar-render-benchmark
            PRIVATE
                NOMINMAX
                SNAPX_TOOLBAR_PERF_INSTRUMENTATION=1
        )
        target_include_directories(
            snow-shot-screenshot-toolbar-render-benchmark
            PRIVATE
                "${CMAKE_CURRENT_SOURCE_DIR}/include"
        )
        target_link_libraries(
            snow-shot-screenshot-toolbar-render-benchmark
            PRIVATE
                adqt_icon_core
                ant_design_icons_qt
                ant_design_qt
                Qt6::Widgets
                snow_draw_engine_qt_canvas
                comctl32
                dwmapi
                user32
        )
    endif()

    add_executable(snow-shot-screen-recording-shortcut-tests
        tests/screen_recording_shortcut_tests.cpp
        include/snapx/presentation/screenshotfloatingtoolpalettewindow.h
        include/snapx/presentation/screenrecordingareawindow.h
        include/snapx/presentation/screenrecordingtoolbarwindow.h
        include/snapx/presentation/screenrecordingshortcutcontroller.h
        src/presentation/recording/screenrecordingareawindow.cpp
        src/presentation/recording/screenrecordingtoolbarwindow.cpp
        src/presentation/recording/screenrecordingshortcutcontroller.cpp
        src/presentation/recording/screenrecordinggeometry.cpp
        src/presentation/recording/recordingcountdownoverlay.cpp
        src/presentation/recording/recordingcountdownoverlay.h
        include/snapx/presentation/screenshottoolpalette.h
        include/snapx/presentation/screenshottoolpalettehost.h
        include/snapx/presentation/styles/thememanager.h
        src/presentation/components/icons/icons.cpp
        src/platform/windows/monitorgeometry.cpp
        src/presentation/core/screenshotgeometry.cpp
        src/presentation/core/screenshotcanvastoolstyles.cpp
        src/presentation/core/screenshotstylebinding.cpp
        src/presentation/styles/thememanager.cpp
        src/presentation/styles/themecolorscheme.cpp
        src/presentation/tools/screenshotfloatingtoolpalettenative.cpp
        src/presentation/tools/screenshotfloatingtoolpalettewindow.cpp
        src/presentation/tools/screenshottoolbarmainpanel.cpp
        src/presentation/tools/screenshottoolpalettebuttons.cpp
        src/presentation/tools/screenshottoolpalettehost.cpp
        src/presentation/tools/screenshottoolpalettestylecontrols.cpp
        src/presentation/tools/screenshottoolpalettestylecomponents.cpp
        src/presentation/tools/screenshottoolpalettestylemodel.cpp
        src/presentation/tools/screenshottoolpalettestylepresets.cpp
        src/presentation/tools/screenshottoolpalette.cpp
        src/presentation/recording/recordingaudiogainpopover.cpp
        src/presentation/recording/recordingaudiogainpopover.h
    )
    snapx_link_macos_window_platform(snow-shot-screen-recording-shortcut-tests)
    target_compile_definitions(snow-shot-screen-recording-shortcut-tests PRIVATE
        SNAPX_TEST_HOOKS=1
    )
    target_include_directories(snow-shot-screen-recording-shortcut-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-screen-recording-shortcut-tests PRIVATE
        adqt_icon_core
        ant_design_icons_qt
        ant_design_qt
        Qt6::Widgets
        snow_draw_engine_qt_canvas
        snapx_window_shortcuts
        snapx_storage
    )
    if(WIN32)
        target_link_libraries(snow-shot-screen-recording-shortcut-tests PRIVATE user32 comctl32)
    endif()
    add_test(NAME snow-shot-screen-recording-shortcut-tests
        COMMAND snow-shot-screen-recording-shortcut-tests)
    add_test(NAME snow-shot-recording-selection-tool-toggle-tests
        COMMAND snow-shot-screen-recording-shortcut-tests --selection-tools-only -platform offscreen)
    set_tests_properties(snow-shot-recording-selection-tool-toggle-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-recording-auto-hide-shortcut-tests
        COMMAND snow-shot-screen-recording-shortcut-tests --auto-hide-shortcuts-only -platform offscreen)
    set_tests_properties(snow-shot-recording-auto-hide-shortcut-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60 SNOW_TEST_CROSS_PLATFORM TRUE)
    add_test(NAME snow-shot-recording-modal-shortcut-tests
        COMMAND snow-shot-screen-recording-shortcut-tests --modal-shortcuts-only -platform offscreen)
    set_tests_properties(snow-shot-recording-modal-shortcut-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-recording-keyboard-options-shortcut-tests
        COMMAND snow-shot-screen-recording-shortcut-tests --keyboard-options-only -platform offscreen)
    set_tests_properties(snow-shot-recording-keyboard-options-shortcut-tests PROPERTIES
        LABELS "unit" RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    if(WIN32)
        foreach(_close_release_pair IN ITEMS
                "overlay|snow-shot-screenshot-canvas-renderer-tests"
                "pinned|snow-shot-pinned-window-tests"
                "recording|snow-shot-screen-recording-shortcut-tests")
            string(REPLACE "|" ";" _close_release_parts "${_close_release_pair}")
            list(GET _close_release_parts 0 _close_release_name)
            list(GET _close_release_parts 1 _close_release_target)
            add_test(NAME snow-shot-${_close_release_name}-close-release-native-tests
                COMMAND ${_close_release_target} --close-release-native -platform windows)
            set_tests_properties(snow-shot-${_close_release_name}-close-release-native-tests
                PROPERTIES LABELS "interactive;e2e;windows" RUN_SERIAL TRUE TIMEOUT 60
                ENVIRONMENT "QT_QPA_PLATFORM=windows")
        endforeach()
    endif()
    if(APPLE)
        set(_snow_recording_shortcut_platform cocoa)
        set(_snow_recording_shortcut_os macos)
    else()
        set(_snow_recording_shortcut_platform windows)
        set(_snow_recording_shortcut_os windows)
    endif()
    add_test(NAME snow-shot-recording-area-shortcut-tests
        COMMAND snow-shot-screen-recording-shortcut-tests --area-history-only -platform offscreen)
    set_tests_properties(snow-shot-recording-area-shortcut-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-recording-history-shortcut-tests
        COMMAND snow-shot-screen-recording-shortcut-tests --history-shortcuts-only)
    set_tests_properties(snow-shot-screen-recording-shortcut-tests
        snow-shot-recording-history-shortcut-tests PROPERTIES
        # The shortcut gating asserts real keyboard focus ownership, which the
        # non-activating floating toolbar only supports on a native platform.
        LABELS "interactive;e2e;${_snow_recording_shortcut_os}" RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT "QT_QPA_PLATFORM=${_snow_recording_shortcut_platform}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-floating-toolbar-drag-tests
        tests/screenshot_floating_toolbar_drag_tests.cpp
        include/snapx/presentation/screenshotfloatingtoolpalettewindow.h
        include/snapx/presentation/screenshottoolbarwindow.h
        include/snapx/presentation/screenshottoolpalette.h
        include/snapx/presentation/screenshottoolpalettehost.h
        include/snapx/presentation/styles/thememanager.h
        src/presentation/components/icons/icons.cpp
        src/platform/windows/monitorgeometry.cpp
        src/presentation/core/screenshotgeometry.cpp
        src/presentation/core/screenshotcanvastoolstyles.cpp
        src/presentation/core/screenshotstylebinding.cpp
        src/presentation/styles/thememanager.cpp
        src/presentation/styles/themecolorscheme.cpp
        src/presentation/tools/screenshotfloatingtoolpalettenative.cpp
        src/presentation/tools/screenshotfloatingtoolpalettewindow.cpp
        src/presentation/tools/screenshottoolbarmainpanel.cpp
        src/presentation/tools/screenshottoolpalettebuttons.cpp
        src/presentation/tools/screenshottoolpalettehost.cpp
        src/presentation/tools/screenshottoolpalettestylecontrols.cpp
        src/presentation/tools/screenshottoolpalettestylecomponents.cpp
        src/presentation/tools/screenshottoolpalettestylemodel.cpp
        src/presentation/tools/screenshottoolpalettestylepresets.cpp
        src/presentation/tools/screenshottoolpalette.cpp
        src/presentation/recording/recordingaudiogainpopover.cpp
        src/presentation/recording/recordingaudiogainpopover.h
        src/presentation/toolbar/screenshottoolbarwindow.cpp
    )
    snapx_link_macos_window_platform(snow-shot-floating-toolbar-drag-tests)
    target_compile_definitions(snow-shot-floating-toolbar-drag-tests PRIVATE
        SNAPX_TEST_HOOKS=1
    )
    target_include_directories(snow-shot-floating-toolbar-drag-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-floating-toolbar-drag-tests PRIVATE
        adqt_icon_core
        ant_design_icons_qt
        ant_design_qt
        Qt6::Widgets
        snow_draw_engine_qt_canvas
    )
    if(WIN32)
        target_link_libraries(snow-shot-floating-toolbar-drag-tests PRIVATE
            comctl32
        )
    endif()
    if(APPLE)
        target_sources(snow-shot-floating-toolbar-drag-tests PRIVATE
            ../cmake/test-support/macos_native_input.mm)
        target_link_libraries(snow-shot-floating-toolbar-drag-tests PRIVATE "-framework AppKit")
        target_include_directories(snow-shot-floating-toolbar-drag-tests PRIVATE ../cmake/test-support)
        add_test(NAME snow-shot-macos-toolbar-shadow-input-tests
            COMMAND snow-shot-floating-toolbar-drag-tests --macos-shadow-input-only -platform cocoa)
        set_tests_properties(snow-shot-macos-toolbar-shadow-input-tests PROPERTIES
            LABELS "interactive;macos" SNOW_TEST_CROSS_PLATFORM TRUE RUN_SERIAL TRUE TIMEOUT 60)
        add_test(NAME snow-shot-macos-toolbar-cross-display-drag-tests
            COMMAND snow-shot-floating-toolbar-drag-tests --macos-cross-display-only -platform cocoa)
        set_tests_properties(snow-shot-macos-toolbar-cross-display-drag-tests PROPERTIES
            LABELS "interactive;macos" SNOW_TEST_CROSS_PLATFORM TRUE RUN_SERIAL TRUE
            TIMEOUT 60 SKIP_RETURN_CODE 77)
    endif()
    # Exercise the real UI host with the same overlay and toolbar implementations.
    get_target_property(_color_picker_overlay_sources
        snow-shot-screenshot-canvas-renderer-tests SOURCES)
    get_target_property(_color_picker_toolbar_sources
        snow-shot-screenshot-toolbar-remembered-tool-tests SOURCES)
    set(_color_picker_lifecycle_sources
        ${_color_picker_overlay_sources} ${_color_picker_toolbar_sources})
    list(FILTER _color_picker_lifecycle_sources EXCLUDE REGEX "^tests/")
    list(FILTER _color_picker_lifecycle_sources EXCLUDE
        REGEX "/(directcapturehistory|screenshothistoryservice)[.]")
    list(REMOVE_DUPLICATES _color_picker_lifecycle_sources)
    # Exercise scrolling session replacement with synthetic frames and native policy adapters.
    add_library(snow-shot-scrolling-settings-test-runtime OBJECT
        include/snapx/presentation/screenshotscrollingcapturecontroller.h
        src/presentation/capture/screenshotscrollingcapturecontroller.cpp
        src/presentation/capture/screenshotscrollingpipeline.cpp)
    target_include_directories(snow-shot-scrolling-settings-test-runtime PRIVATE include src
        "${SNAPX_CAPTURE_CRATES_DIR}/crates/stitch-images-c/include")
    target_link_libraries(snow-shot-scrolling-settings-test-runtime PRIVATE
        Qt6::Widgets snow_draw_engine_qt_canvas snow_canvas_image snow_stitch_images_c
        snapx_diagnostics ant_design_qt adqt_icon_core ant_design_icons_qt)
    target_compile_definitions(snow-shot-scrolling-settings-test-runtime PRIVATE
        setWindowExcludedFromCapture=snowTestSetWindowExcludedFromCapture
        captureWindowId=snowTestCaptureWindowId
        screenshotScrollPermission=snowTestScrollPermission
        sendScreenshotScroll=snowTestSendScreenshotScroll
        sendScrollingWheelStep=snowTestSendScrollingWheelStep
        flushWindowComposition=snowTestFlushWindowComposition)
    set(_scrolling_settings_test_sources ${_color_picker_lifecycle_sources}
        ${SNAPX_COLLAGE_EXPORT_TEST_SOURCES}
        src/presentation/services/screenshotexportscrollingsource.cpp)
    list(REMOVE_DUPLICATES _scrolling_settings_test_sources)
    # Image splitting links snapx_settings. Reuse its form/theme implementations and MOC
    # objects instead of compiling a second copy from the overlay fixture's source inventory.
    list(REMOVE_ITEM _scrolling_settings_test_sources ${SNAPX_SETTINGS_SOURCES})
    add_executable(snow-shot-scrolling-capture-settings-tests
        tests/scrolling_capture_settings_tests.cpp
        ${_scrolling_settings_test_sources}
        src/presentation/overlay/screenshotoverlaycoordinator.cpp
        src/presentation/overlay/screenshotoverlayuihost.cpp
        src/presentation/services/screenshotcolorpickerwindow.cpp
        include/snapx/presentation/screenshotselectiontoolbarwidget.h
        src/presentation/selection/screenshotselectiontoolbarwidget.cpp
        src/presentation/selection/screenshotselectiontoolbarwidgets.h
        src/presentation/selection/screenshotselectiontoolbarwidgets.cpp)
    target_include_directories(snow-shot-scrolling-capture-settings-tests PRIVATE include src
        src/image src/presentation/services)
    target_link_libraries(snow-shot-scrolling-capture-settings-tests PRIVATE
        snow-shot-scrolling-settings-test-runtime snapx_diagnostics snapx_storage
        snapx_image_split snapx_settings
        snapx_window_shortcuts snow_draw_engine_qt_canvas snow_canvas_image snow_stitch_images_c
        ant_design_qt adqt_icon_core ant_design_icons_qt Qt6::Widgets)
    snapx_link_macos_window_platform(snow-shot-scrolling-capture-settings-tests)
    if(WIN32)
        target_link_libraries(snow-shot-scrolling-capture-settings-tests PRIVATE comctl32)
    elseif(APPLE)
        target_sources(snow-shot-scrolling-capture-settings-tests PRIVATE
            src/platform/macos/windowcaptureexclusion.mm)
        target_link_libraries(snow-shot-scrolling-capture-settings-tests PRIVATE
            "-framework AppKit" "-framework CoreGraphics")
    endif()
    snapx_import_offscreen_platform(snow-shot-scrolling-capture-settings-tests)
    add_test(NAME snow-shot-scrolling-capture-settings-tests
        COMMAND snow-shot-scrolling-capture-settings-tests -platform offscreen)
    add_test(NAME snow-shot-scrolling-image-split-tests
        COMMAND snow-shot-scrolling-capture-settings-tests --image-split-only -platform offscreen)
    set_tests_properties(snow-shot-scrolling-capture-settings-tests
        snow-shot-scrolling-image-split-tests PROPERTIES
        LABELS "unit" SNOW_TEST_CROSS_PLATFORM TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_executable(snow-shot-color-picker-lifecycle-tests
        tests/screenshot_color_picker_lifecycle_tests.cpp
        src/presentation/services/screenshotshortcutexitconfirmation.cpp
        src/presentation/services/screenshotcanvascolorsampler.cpp
        src/presentation/services/screenshotcanvascolorsamplerwindow.cpp
        src/presentation/services/screenshotcolorpickercontroller.cpp
        src/platform/physicalcursor.cpp
        ${_color_picker_lifecycle_sources}
        src/presentation/overlay/screenshotoverlaycoordinator.cpp
        src/presentation/overlay/screenshotoverlayuihost.cpp
        src/presentation/services/screenshotcolorpickerwindow.cpp
        include/snapx/presentation/screenshotselectiontoolbarwidget.h
        src/presentation/selection/screenshotselectiontoolbarwidget.cpp
        src/presentation/selection/screenshotselectiontoolbarwidgets.h
        src/presentation/selection/screenshotselectiontoolbarwidgets.cpp
    )
    add_test(NAME snow-shot-screenshot-style-binding-tests
        COMMAND snow-shot-color-picker-lifecycle-tests --style-binding-only -platform offscreen)
    set_tests_properties(snow-shot-screenshot-style-binding-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    add_test(NAME snow-shot-selection-toolbar-visibility-tests
        COMMAND snow-shot-color-picker-lifecycle-tests --selection-toolbar-visibility-only -platform offscreen)
    set_tests_properties(snow-shot-selection-toolbar-visibility-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    snapx_link_macos_window_platform(snow-shot-color-picker-lifecycle-tests)
    target_compile_definitions(snow-shot-color-picker-lifecycle-tests PRIVATE
        SNAPX_BENCH_INTERNALS=1)
    target_include_directories(snow-shot-color-picker-lifecycle-tests PRIVATE include)
    target_link_libraries(snow-shot-color-picker-lifecycle-tests PRIVATE
        snapx_diagnostics snapx_storage snapx_window_shortcuts
        snow_draw_engine_qt_canvas ant_design_qt adqt_icon_core ant_design_icons_qt Qt6::Widgets)
    if(WIN32)
        target_link_libraries(snow-shot-color-picker-lifecycle-tests PRIVATE comctl32)
    elseif(APPLE)
        target_sources(snow-shot-color-picker-lifecycle-tests PRIVATE
            src/platform/macos/windowcaptureexclusion.mm)
        target_link_libraries(snow-shot-color-picker-lifecycle-tests PRIVATE
            "-framework AppKit" "-framework CoreGraphics")
    endif()
    if(APPLE)
        set_source_files_properties(tests/screenshot_color_picker_lifecycle_tests.cpp
            PROPERTIES LANGUAGE OBJCXX)
        add_test(NAME snow-shot-macos-canvas-sampler-stacking-native-tests
            COMMAND snow-shot-color-picker-lifecycle-tests --canvas-sampler-only -platform cocoa)
        set_tests_properties(snow-shot-macos-canvas-sampler-stacking-native-tests PROPERTIES
            LABELS "interactive;macos" RUN_SERIAL TRUE TIMEOUT 60)
    endif()
    snapx_import_offscreen_platform(snow-shot-color-picker-lifecycle-tests)
    add_test(NAME snow-shot-exit-confirmation-stacking-tests
        COMMAND snow-shot-color-picker-lifecycle-tests --exit-confirmation-stacking-only -platform offscreen)
    set_tests_properties(snow-shot-exit-confirmation-stacking-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-canvas-sampling-session-tests
        COMMAND snow-shot-color-picker-lifecycle-tests --canvas-sampler-only -platform offscreen)
    set_tests_properties(snow-shot-canvas-sampling-session-tests PROPERTIES LABELS "unit" TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-overlay-reveal-tests
        COMMAND snow-shot-color-picker-lifecycle-tests --overlay-reveal-only -platform offscreen)
    set_tests_properties(snow-shot-overlay-reveal-tests PROPERTIES
        LABELS "unit" SNOW_TEST_CROSS_PLATFORM TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-color-picker-lifecycle-tests
        COMMAND snow-shot-color-picker-lifecycle-tests)
    add_test(NAME snow-shot-toolbar-picker-hover-tests
        COMMAND snow-shot-color-picker-lifecycle-tests --toolbar-picker-hover-only)
    add_test(NAME snow-shot-toolbar-guide-hover-tests
        COMMAND snow-shot-color-picker-lifecycle-tests --toolbar-guide-hover-only)
    set_tests_properties(snow-shot-toolbar-guide-hover-tests PROPERTIES
        LABELS "unit" SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        TIMEOUT 60)
    set_tests_properties(snow-shot-toolbar-picker-hover-tests PROPERTIES
        LABELS "unit"
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        TIMEOUT 60)
    if(WIN32)
        add_test(NAME snow-shot-tool-stacking-native-tests
            COMMAND snow-shot-color-picker-lifecycle-tests --stacking-only -platform windows)
        set_tests_properties(snow-shot-tool-stacking-native-tests PROPERTIES
            LABELS "interactive;windows" RUN_SERIAL TRUE)
        add_test(NAME snow-shot-exit-confirmation-stacking-native-tests
            COMMAND snow-shot-color-picker-lifecycle-tests --exit-confirmation-stacking-only -platform windows)
        set_tests_properties(snow-shot-exit-confirmation-stacking-native-tests PROPERTIES
            LABELS "interactive;windows" RUN_SERIAL TRUE TIMEOUT 60)
    endif()
    set_tests_properties(snow-shot-color-picker-lifecycle-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        TIMEOUT 60)
    # Share the real screenshot UI implementation between deterministic frame tests
    # and the preparation benchmark; the fixture never substitutes the presenter.
    set(_selection_presentation_sources ${_color_picker_lifecycle_sources}
        src/presentation/services/screenshotcolorpickercontroller.cpp
        src/platform/physicalcursor.cpp
        src/presentation/overlay/screenshotoverlaycoordinator.cpp
        src/presentation/overlay/screenshotoverlayuihost.cpp
        src/presentation/services/screenshotcolorpickerwindow.cpp
        include/snapx/presentation/screenshotselectiontoolbarwidget.h
        src/presentation/selection/screenshotselectiontoolbarwidget.cpp
        src/presentation/selection/screenshotselectiontoolbarwidgets.h
        src/presentation/selection/screenshotselectiontoolbarwidgets.cpp
        src/presentation/services/screenshotpresentationservices.cpp
        src/presentation/core/screenshotsmartselectiontransition.cpp
        src/presentation/toolbar/screenshottoolbarpresenter.cpp
        src/presentation/toolbar/screenshottoolbarpresentationstatefactory.cpp)
    list(REMOVE_DUPLICATES _selection_presentation_sources)
    function(snapx_selection_presentation_runtime target source_root canvas_target)
        set(_sources)
        foreach(_source IN LISTS _selection_presentation_sources)
            list(APPEND _sources "${source_root}/${_source}")
        endforeach()
        add_library(${target} STATIC ${_sources})
        target_include_directories(${target} BEFORE PUBLIC "${source_root}/include")
        target_compile_definitions(${target} PUBLIC SNAPX_BENCH_INTERNALS=1)
        target_link_libraries(${target} PUBLIC snapx_diagnostics snapx_storage
            snapx_window_shortcuts ${canvas_target} ant_design_qt adqt_icon_core
            ant_design_icons_qt Qt6::Widgets Qt6::GuiPrivate)
        snapx_link_macos_window_platform(${target})
        if(WIN32)
            target_link_libraries(${target} PUBLIC comctl32)
        elseif(APPLE)
            target_sources(${target} PRIVATE "${source_root}/src/platform/macos/windowcaptureexclusion.mm")
            target_link_libraries(${target} PUBLIC "-framework AppKit" "-framework CoreGraphics")
        endif()
    endfunction()
    snapx_selection_presentation_runtime(snow-shot-selection-presentation-runtime
        "${CMAKE_CURRENT_SOURCE_DIR}" snow_draw_engine_qt_canvas)
    target_sources(snow-shot-selection-presentation-runtime PRIVATE
        src/presentation/services/screenshotpresentationframescheduler.cpp)
    add_executable(snow-shot-presentation-frame-scheduler-tests
        tests/screenshot_presentation_frame_scheduler_tests.cpp
        src/presentation/services/screenshotpresentationframescheduler.cpp)
    target_include_directories(snow-shot-presentation-frame-scheduler-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(snow-shot-presentation-frame-scheduler-tests PRIVATE Qt6::Core)
    add_test(NAME snow-shot-presentation-frame-scheduler-tests
        COMMAND snow-shot-presentation-frame-scheduler-tests)
    set_tests_properties(snow-shot-presentation-frame-scheduler-tests PROPERTIES
        LABELS "unit" TIMEOUT 30
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_executable(snow-shot-animation-codec-tests tests/animation_codec_tests.cpp)
    target_include_directories(snow-shot-animation-codec-tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(snow-shot-animation-codec-tests PRIVATE snapx_image_codec)
    snapx_import_offscreen_platform(snow-shot-animation-codec-tests)
    add_test(NAME snow-shot-animation-codec-tests
        COMMAND snow-shot-animation-codec-tests -platform offscreen)
    set_tests_properties(snow-shot-animation-codec-tests PROPERTIES LABELS "unit" TIMEOUT 60)

    # Exercise the in-executable codec ABI with static Qt, including Qt builds
    # that provide bundled libpng. APNG must use only the ordinary PNG API.
    add_library(snapx_animation_static_backend STATIC ${SNAPX_IMAGE_CODEC_BACKEND_SOURCES})
    target_include_directories(snapx_animation_static_backend PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/image")
    target_compile_definitions(snapx_animation_static_backend PUBLIC
        SNAPX_IMAGE_CODEC_BACKEND_STATIC=1)
    target_link_libraries(snapx_animation_static_backend PRIVATE
        snow_pixel_buffer snow_image::snow_image_static)
    target_compile_features(snapx_animation_static_backend PUBLIC cxx_std_20)
    set_target_properties(snapx_animation_static_backend PROPERTIES
        AUTOMOC OFF AUTORCC OFF AUTOUIC OFF)
    add_library(snapx_animation_static_qt_codec STATIC ${SNAPX_IMAGE_CODEC_SOURCES})
    target_include_directories(snapx_animation_static_qt_codec PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include" "${CMAKE_CURRENT_SOURCE_DIR}/src/image"
        "${SNAPX_SNOW_IMAGE_DIR}/include")
    target_link_libraries(snapx_animation_static_qt_codec PUBLIC
        snapx_animation_static_backend snow_canvas_image Qt6::Core Qt6::Gui)
    target_compile_features(snapx_animation_static_qt_codec PUBLIC cxx_std_20)
    add_executable(snow-shot-animation-static-codec-tests tests/animation_codec_tests.cpp)
    target_include_directories(snow-shot-animation-static-codec-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(snow-shot-animation-static-codec-tests PRIVATE
        snapx_animation_static_qt_codec)
    snapx_import_offscreen_platform(snow-shot-animation-static-codec-tests)
    add_test(NAME snow-shot-animation-static-codec-tests
        COMMAND snow-shot-animation-static-codec-tests -platform offscreen)
    set_tests_properties(snow-shot-animation-static-codec-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    if(WIN32 AND NOT SNAPX_IMAGE_CODEC_BACKEND_STATIC)
        add_custom_command(TARGET snow-shot-animation-static-codec-tests POST_BUILD
            COMMAND "${CMAKE_COMMAND}"
                "-DSNOW_RUNTIME_ROOT_LIBRARY=$<TARGET_FILE:snow-shot-animation-static-codec-tests>"
                "-DSNOW_RUNTIME_DESTINATION=$<TARGET_FILE_DIR:snow-shot-animation-static-codec-tests>"
                "-DSNOW_RUNTIME_SEARCH_DIRECTORY=${_SNAPX_IMAGE_RUNTIME_SEARCH_DIRECTORY}"
                -P "${_SNAPX_IMAGE_RUNTIME_STAGING_SCRIPT}"
            COMMENT "Staging static animation codec test runtime dependencies" VERBATIM)
    endif()

    add_executable(snow-shot-animation-playback-tests tests/screenshot_animation_playback_tests.cpp)
    target_link_libraries(snow-shot-animation-playback-tests PRIVATE snapx_animation_playback)
    snapx_import_offscreen_platform(snow-shot-animation-playback-tests)
    add_test(NAME snow-shot-animation-playback-tests
        COMMAND snow-shot-animation-playback-tests -platform offscreen)
    set_tests_properties(snow-shot-animation-playback-tests PROPERTIES LABELS "unit" TIMEOUT 60)
    if(SNAPX_BUILD_BENCHMARKS)
        add_executable(snow-shot-animation-playback-benchmark
            tests/screenshot_animation_playback_performance_benchmark.cpp)
        target_link_libraries(snow-shot-animation-playback-benchmark PRIVATE snapx_animation_playback)
        snapx_import_offscreen_platform(snow-shot-animation-playback-benchmark)
        add_executable(snow-shot-presentation-frame-scheduler-benchmark
            tests/screenshot_presentation_frame_scheduler_performance_benchmark.cpp
            src/presentation/services/screenshotpresentationframescheduler.cpp)
        target_include_directories(snow-shot-presentation-frame-scheduler-benchmark PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/include")
        target_link_libraries(snow-shot-presentation-frame-scheduler-benchmark PRIVATE Qt6::Core)
    endif()
    add_executable(snow-shot-selection-presentation-tests
        tests/screenshot_selection_presentation_tests.cpp)
    target_link_libraries(snow-shot-selection-presentation-tests PRIVATE
        snow-shot-selection-presentation-runtime)
    snapx_import_offscreen_platform(snow-shot-selection-presentation-tests)
    add_test(NAME snow-shot-selection-presentation-tests
        COMMAND snow-shot-selection-presentation-tests -platform offscreen)
    add_test(NAME snow-shot-selection-color-picker-tests
        COMMAND snow-shot-selection-presentation-tests --picker-drag-only -platform offscreen)
    add_test(NAME snow-shot-adaptive-guide-colors-tests
        COMMAND snow-shot-selection-presentation-tests --adaptive-guides-only -platform offscreen)
    add_test(NAME snow-shot-toolbar-presenter-lifetime-tests
        COMMAND snow-shot-selection-presentation-tests --toolbar-presenter-lifetime-only -platform offscreen)
    add_executable(snow-shot-selection-wheel-tests
        tests/screenshot_selection_wheel_tests.cpp)
    target_link_libraries(snow-shot-selection-wheel-tests PRIVATE
        snow-shot-selection-presentation-runtime)
    snapx_import_offscreen_platform(snow-shot-selection-wheel-tests)
    add_test(NAME snow-shot-selection-wheel-tests
        COMMAND snow-shot-selection-wheel-tests -platform offscreen)
    set_tests_properties(snow-shot-selection-wheel-tests PROPERTIES
        LABELS "unit" TIMEOUT 60 SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_executable(snow-shot-selection-quick-set-tests
        tests/screenshot_selection_quick_sets_tests.cpp
        src/presentation/services/screenshothistoryservice.cpp
        src/presentation/services/screenshotimagefileservice.cpp)
    target_include_directories(snow-shot-selection-quick-set-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/image")
    target_link_libraries(snow-shot-selection-quick-set-tests PRIVATE
        snow-shot-selection-presentation-runtime snapx_image_codec)
    snapx_import_offscreen_platform(snow-shot-selection-quick-set-tests)
    add_test(NAME snow-shot-selection-quick-set-compound-tests
        COMMAND snow-shot-selection-quick-set-tests --compound-only -platform offscreen)
    add_test(NAME snow-shot-selection-quick-set-restore-tests
        COMMAND snow-shot-selection-quick-set-tests --restore-only -platform offscreen)
    set_tests_properties(snow-shot-selection-quick-set-compound-tests
        snow-shot-selection-quick-set-restore-tests PROPERTIES
        LABELS "unit" TIMEOUT 60 SNOW_TEST_CROSS_PLATFORM TRUE
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-overlay-preparation-tests
        COMMAND snow-shot-color-picker-lifecycle-tests --overlay-preparation-only -platform offscreen)
    add_test(NAME snow-shot-pointer-presentation-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --pointer-presentation-only -platform offscreen)
    add_test(NAME snow-shot-background-coverage-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --background-coverage-only -platform offscreen)
    add_test(NAME snow-shot-rectangular-selection-rendering-tests
        COMMAND snow-shot-screenshot-canvas-renderer-tests --rectangular-selection-rendering-only -platform offscreen)
    set_tests_properties(snow-shot-selection-presentation-tests snow-shot-selection-color-picker-tests
        snow-shot-adaptive-guide-colors-tests
        snow-shot-toolbar-presenter-lifetime-tests snow-shot-overlay-preparation-tests
        snow-shot-background-coverage-tests snow-shot-pointer-presentation-tests
        snow-shot-rectangular-selection-rendering-tests
        PROPERTIES LABELS "unit" TIMEOUT 60
        SNOW_TEST_CROSS_PLATFORM TRUE ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    if(SNAPX_BUILD_BENCHMARKS)
        if(APPLE)
            # Opt-in native startup timing; intentionally not registered with CTest.
            add_executable(snow-shot-backing-store-startup-benchmark
                tests/screenshot_backing_store_startup_performance_benchmark.cpp)
            target_include_directories(snow-shot-backing-store-startup-benchmark PRIVATE
                "${SNAPX_CAPTURE_CRATES_DIR}/crates/capture-c/include")
            target_link_libraries(snow-shot-backing-store-startup-benchmark PRIVATE
                snow-shot-selection-presentation-runtime snow_capture_c)
        endif()
        add_executable(snow-shot-selection-presentation-benchmark
            tests/screenshot_selection_presentation_performance_benchmark.cpp)
        target_link_libraries(snow-shot-selection-presentation-benchmark PRIVATE
            snow-shot-selection-presentation-runtime)
        snapx_import_offscreen_platform(snow-shot-selection-presentation-benchmark)
        set(SNAPX_SELECTION_PRESENTATION_BASELINE_DIR "" CACHE PATH
            "Optional archived source tree for the same presentation benchmark")
        set(SNAPX_SELECTION_PRESENTATION_BASELINE_CANVAS_LIBRARY "" CACHE FILEPATH
            "Canvas library built from the archived sources")
        if(SNAPX_SELECTION_PRESENTATION_BASELINE_DIR AND
           SNAPX_SELECTION_PRESENTATION_BASELINE_CANVAS_LIBRARY)
            add_library(snow-shot-selection-baseline-canvas STATIC IMPORTED)
            set_target_properties(snow-shot-selection-baseline-canvas PROPERTIES
                SYSTEM FALSE
                IMPORTED_LOCATION "${SNAPX_SELECTION_PRESENTATION_BASELINE_CANVAS_LIBRARY}"
                INTERFACE_INCLUDE_DIRECTORIES
                    "${SNAPX_SELECTION_PRESENTATION_BASELINE_DIR}/draw_engine_qt/include")
            get_target_property(_canvas_dependencies snow_draw_engine_qt_canvas INTERFACE_LINK_LIBRARIES)
            set_target_properties(snow-shot-selection-baseline-canvas PROPERTIES
                INTERFACE_LINK_LIBRARIES "${_canvas_dependencies}")
            snapx_selection_presentation_runtime(snow-shot-selection-presentation-baseline-runtime
                "${SNAPX_SELECTION_PRESENTATION_BASELINE_DIR}/snapx"
                snow-shot-selection-baseline-canvas)
            target_sources(snow-shot-selection-presentation-baseline-runtime PRIVATE
                "${SNAPX_SELECTION_PRESENTATION_BASELINE_DIR}/snapx/src/presentation/overlay/screenshotimagerendering.cpp")
            # Reuse unchanged support archives, replacing the canvas throughout their
            # transitive link interfaces (storage's image codec also links the canvas).
            function(snapx_baseline_needs_canvas dependency output visited)
                if(dependency MATCHES "^\\$<LINK_ONLY:([^>]+)>$")
                    snapx_baseline_needs_canvas("${CMAKE_MATCH_1}" _needed "${visited}")
                    set(${output} "${_needed}" PARENT_SCOPE)
                    return()
                endif()
                if(dependency STREQUAL "snow_draw_engine_qt_canvas")
                    set(${output} TRUE PARENT_SCOPE)
                    return()
                endif()
                set(${output} FALSE PARENT_SCOPE)
                if(NOT TARGET "${dependency}" OR dependency IN_LIST visited)
                    return()
                endif()
                get_target_property(_type "${dependency}" TYPE)
                get_target_property(_imported "${dependency}" IMPORTED)
                if(NOT _type STREQUAL "STATIC_LIBRARY" OR _imported)
                    return()
                endif()
                list(APPEND visited "${dependency}")
                get_target_property(_links "${dependency}" INTERFACE_LINK_LIBRARIES)
                if(_links)
                    foreach(_link IN LISTS _links)
                        snapx_baseline_needs_canvas("${_link}" _needed "${visited}")
                        if(_needed)
                            set(${output} TRUE PARENT_SCOPE)
                            return()
                        endif()
                    endforeach()
                endif()
            endfunction()
            function(snapx_baseline_dependency dependency output)
                if(dependency MATCHES "^\\$<LINK_ONLY:([^>]+)>$")
                    snapx_baseline_dependency("${CMAKE_MATCH_1}" _mapped)
                    set(${output} "$<LINK_ONLY:${_mapped}>" PARENT_SCOPE)
                    return()
                endif()
                if(dependency STREQUAL "snow_draw_engine_qt_canvas")
                    set(${output} snow-shot-selection-baseline-canvas PARENT_SCOPE)
                    return()
                endif()
                if(TARGET "${dependency}")
                    get_target_property(_type "${dependency}" TYPE)
                    get_target_property(_imported "${dependency}" IMPORTED)
                    snapx_baseline_needs_canvas("${dependency}" _needs_override "")
                    if(_type STREQUAL "STATIC_LIBRARY" AND NOT _imported AND _needs_override)
                        string(REPLACE "::" "-" _wrapper "snow-shot-baseline-${dependency}")
                        if(NOT TARGET "${_wrapper}")
                            add_library("${_wrapper}" INTERFACE)
                            add_dependencies("${_wrapper}" "${dependency}")
                            target_link_libraries("${_wrapper}" INTERFACE "$<TARGET_FILE:${dependency}>")
                            foreach(_property IN ITEMS INTERFACE_INCLUDE_DIRECTORIES
                                INTERFACE_COMPILE_DEFINITIONS INTERFACE_COMPILE_OPTIONS
                                INTERFACE_COMPILE_FEATURES)
                                get_target_property(_value "${dependency}" "${_property}")
                                if(_value)
                                    set_target_properties("${_wrapper}" PROPERTIES "${_property}" "${_value}")
                                endif()
                            endforeach()
                            get_target_property(_links "${dependency}" INTERFACE_LINK_LIBRARIES)
                            if(_links)
                                foreach(_link IN LISTS _links)
                                    snapx_baseline_dependency("${_link}" _mapped)
                                    target_link_libraries("${_wrapper}" INTERFACE "${_mapped}")
                                endforeach()
                            endif()
                        endif()
                        set(${output} "${_wrapper}" PARENT_SCOPE)
                        return()
                    endif()
                endif()
                set(${output} "${dependency}" PARENT_SCOPE)
            endfunction()
            function(snapx_finish_baseline_dependencies)
                get_target_property(_baseline_links snow-shot-selection-presentation-baseline-runtime
                    INTERFACE_LINK_LIBRARIES)
                set(_mapped_baseline_links)
                foreach(_link IN LISTS _baseline_links)
                    snapx_baseline_dependency("${_link}" _mapped)
                    list(APPEND _mapped_baseline_links "${_mapped}")
                endforeach()
                set_target_properties(snow-shot-selection-presentation-baseline-runtime PROPERTIES
                    INTERFACE_LINK_LIBRARIES "${_mapped_baseline_links}")
            endfunction()
            # Image-codec backends receive their canvas link later in this directory.
            cmake_language(DEFER CALL snapx_finish_baseline_dependencies)
            target_include_directories(snow-shot-selection-presentation-baseline-runtime BEFORE PUBLIC
                "${SNAPX_SELECTION_PRESENTATION_BASELINE_DIR}/draw_engine_qt/include")
            target_compile_definitions(snow-shot-selection-presentation-baseline-runtime PUBLIC
                SNAPX_SELECTION_PRESENTATION_BASELINE=1)
            file(READ "${SNAPX_SELECTION_PRESENTATION_BASELINE_DIR}/snapx/include/snapx/presentation/screenshotpresentationservices.h"
                _baseline_presentation_header)
            if(_baseline_presentation_header MATCHES "flushPendingFrame" AND
               _baseline_presentation_header MATCHES "monotonicNanoseconds")
                target_compile_definitions(snow-shot-selection-presentation-baseline-runtime PUBLIC
                    SNAPX_SELECTION_BASELINE_HAS_FRAME_SCHEDULER=1)
            endif()
            add_executable(snow-shot-selection-presentation-baseline-benchmark
                tests/screenshot_selection_presentation_performance_benchmark.cpp)
            target_link_libraries(snow-shot-selection-presentation-baseline-benchmark PRIVATE
                snow-shot-selection-presentation-baseline-runtime)
            snapx_import_offscreen_platform(snow-shot-selection-presentation-baseline-benchmark)
        endif()
    endif()
    if(SNAPX_BUILD_BENCHMARKS AND TARGET snow-shot-selection-baseline-canvas)
        # Keep the harness identical while freezing renderer code, inline geometry,
        # and canvas implementation at the archived comparison revision.
        set(_selection_render_baseline_root
            "${SNAPX_SELECTION_PRESENTATION_BASELINE_DIR}/snapx")
        set(_selection_render_baseline_sources)
        foreach(_source IN ITEMS
            include/snapx/presentation/screenshotcanvasrenderer.h
            include/snapx/presentation/screenshotselectionshadowrenderer.h
            src/presentation/ocr/screenshotocrpresentation.cpp
            src/presentation/ocr/screenshotocrtextlayout.cpp
            src/presentation/ocr/screenshotocrtexttransform.cpp
            src/presentation/ocr/screenshotocrlayout.cpp
            src/presentation/ocr/screenshottabledocument.cpp
            src/presentation/overlay/screenshotcanvasrenderer.cpp
            src/presentation/overlay/screenshotimagerendering.cpp
            src/presentation/overlay/screenshotselectionshadowrenderer.cpp)
            list(APPEND _selection_render_baseline_sources
                "${_selection_render_baseline_root}/${_source}")
        endforeach()
        add_executable(snow-shot-selection-render-baseline-benchmark
            tests/screenshot_selection_render_benchmark.cpp
            ${_selection_render_baseline_sources})
        target_compile_definitions(snow-shot-selection-render-baseline-benchmark PRIVATE
            NOMINMAX SNAPX_BENCH_INTERNALS=1 SNAPX_SELECTION_RENDER_BASELINE=1)
        target_include_directories(snow-shot-selection-render-baseline-benchmark BEFORE PRIVATE
            "${_selection_render_baseline_root}/include"
            "${SNAPX_SELECTION_PRESENTATION_BASELINE_DIR}/draw_engine_qt/include"
            "${SNAPX_SELECTION_PRESENTATION_BASELINE_DIR}/draw_engine_qt/src/rendering"
            "${SNAPX_SELECTION_PRESENTATION_BASELINE_DIR}/draw_engine_qt/crates/draw-engine-c/include")
        snapx_baseline_dependency(ant_design_qt _selection_render_baseline_antd)
        target_link_libraries(snow-shot-selection-render-baseline-benchmark PRIVATE
            Qt6::Widgets ${_selection_render_baseline_antd} snow-shot-selection-baseline-canvas)
        if(WIN32)
            target_link_libraries(snow-shot-selection-render-baseline-benchmark PRIVATE dwmapi user32)
        endif()
        snapx_import_offscreen_platform(snow-shot-selection-render-baseline-benchmark)
        unset(_selection_render_baseline_root)
        unset(_selection_render_baseline_sources)
        unset(_selection_render_baseline_antd)
    endif()
    if(WIN32 AND SNAPX_BUILD_BENCHMARKS AND
       TARGET snow-shot-selection-presentation-baseline-runtime)
        add_executable(snow-shot-selection-toolbar-baseline-performance-benchmark
            tests/screenshot_selection_toolbar_performance_benchmark.cpp)
        target_compile_definitions(snow-shot-selection-toolbar-baseline-performance-benchmark PRIVATE
            SNOW_SELECTION_TOOLBAR_BASELINE=1)
        target_link_libraries(snow-shot-selection-toolbar-baseline-performance-benchmark PRIVATE
            snow-shot-selection-presentation-baseline-runtime)
        snapx_import_offscreen_platform(snow-shot-selection-toolbar-baseline-performance-benchmark)
    endif()
    if(SNAPX_BUILD_BENCHMARKS)
        set(_selection_validation_targets snapx snow-shot-selection-presentation-tests
            snow-shot-selection-presentation-benchmark snow-shot-screenshot-canvas-renderer-tests
            snow-shot-color-picker-lifecycle-tests snow-shot-smart-selection-transition-tests
            snow-shot-presentation-frame-scheduler-tests
            snow-shot-presentation-frame-scheduler-benchmark)
        if(WIN32)
            list(APPEND _selection_validation_targets
                snow-shot-selection-render-benchmark
                snow-shot-selection-toolbar-performance-benchmark
                snow-shot-screenshot-selection-toolbar-hover-tests)
        endif()
        foreach(_target IN ITEMS snow-shot-selection-presentation-baseline-benchmark
            snow-shot-selection-render-baseline-benchmark
            snow-shot-selection-toolbar-baseline-performance-benchmark
            snow-canvas-custom-renderer-tests snow-canvas-distance-tests)
            if(TARGET ${_target})
                list(APPEND _selection_validation_targets ${_target})
            endif()
        endforeach()
        add_custom_target(snow-shot-selection-presentation-validation-build
            DEPENDS ${_selection_validation_targets})
        unset(_selection_validation_targets)
    endif()
    unset(_selection_presentation_sources)
    unset(_color_picker_overlay_sources)
    unset(_color_picker_toolbar_sources)
    unset(_color_picker_lifecycle_sources)

    snapx_import_offscreen_platform(snow-shot-floating-toolbar-drag-tests)
    add_test(NAME snow-shot-toolbar-stable-tool-frame-tests
        COMMAND snow-shot-floating-toolbar-drag-tests --stable-tool-frame-only -platform offscreen)
    set_tests_properties(snow-shot-toolbar-stable-tool-frame-tests PROPERTIES
        LABELS "unit" SNOW_TEST_CROSS_PLATFORM TRUE)
    add_test(NAME snow-shot-border-cursor-tool-restoration-tests
        COMMAND snow-shot-floating-toolbar-drag-tests --border-cursor-only -platform offscreen)
    set_tests_properties(snow-shot-border-cursor-tool-restoration-tests PROPERTIES LABELS "unit")
    add_test(NAME snow-shot-interrupted-toolbar-drag-tests
        COMMAND snow-shot-floating-toolbar-drag-tests --interrupted-drag-only -platform offscreen)
    set_tests_properties(snow-shot-interrupted-toolbar-drag-tests PROPERTIES LABELS "unit")
    if(NOT APPLE)
        add_test(NAME snow-shot-floating-toolbar-dpi-frame-reconcile-tests
            COMMAND snow-shot-floating-toolbar-drag-tests --dpi-frame-reconcile-only)
        set_tests_properties(snow-shot-floating-toolbar-dpi-frame-reconcile-tests PROPERTIES
            ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()
    if(APPLE)
        foreach(_toolbar_dpr IN ITEMS 1 2)
            add_test(NAME snow-shot-macos-toolbar-logical-${_toolbar_dpr}x-tests
                COMMAND snow-shot-floating-toolbar-drag-tests --macos-logical-only)
            set_tests_properties(snow-shot-macos-toolbar-logical-${_toolbar_dpr}x-tests PROPERTIES
                LABELS "unit;macos" SNOW_TEST_CROSS_PLATFORM TRUE TIMEOUT 60
                ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT};QT_SCALE_FACTOR=${_toolbar_dpr}")
        endforeach()
        add_test(NAME snow-shot-macos-toolbar-native-tests
            COMMAND snow-shot-floating-toolbar-drag-tests --macos-logical-only -platform cocoa)
        add_test(NAME snow-shot-macos-toolbar-focus-tests
            COMMAND snow-shot-floating-toolbar-drag-tests --keyboard-focus-only -platform cocoa)
        set_tests_properties(snow-shot-macos-toolbar-native-tests snow-shot-macos-toolbar-focus-tests
            PROPERTIES LABELS "interactive;macos" SNOW_TEST_CROSS_PLATFORM TRUE
            RUN_SERIAL TRUE TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=cocoa")
    endif()
    if(WIN32)
        add_test(NAME snow-shot-floating-toolbar-capture-screen-switch-tests
            COMMAND snow-shot-floating-toolbar-drag-tests --capture-screen-switch-only)
        set_tests_properties(snow-shot-floating-toolbar-capture-screen-switch-tests PROPERTIES
            RUN_SERIAL TRUE
            SKIP_RETURN_CODE 77
            LABELS "interactive;windows"
            ENVIRONMENT "QT_QPA_PLATFORM=windows"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()
    add_test(NAME snow-shot-floating-toolbar-keyboard-focus-tests
        COMMAND snow-shot-floating-toolbar-drag-tests --keyboard-focus-only)
    set_tests_properties(snow-shot-floating-toolbar-keyboard-focus-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    if(WIN32)
        add_test(NAME snow-shot-floating-toolbar-keyboard-focus-windows-tests
            COMMAND snow-shot-floating-toolbar-drag-tests --keyboard-focus-only)
        set_tests_properties(snow-shot-floating-toolbar-keyboard-focus-windows-tests PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=windows"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()
    add_test(NAME snow-shot-floating-toolbar-drag-tests
        COMMAND snow-shot-floating-toolbar-drag-tests)
    if(WIN32)
        add_test(NAME snow-shot-floating-toolbar-hardware-drag-tests
            COMMAND snow-shot-floating-toolbar-drag-tests --hardware-drag-only)
        add_test(NAME snow-shot-floating-toolbar-reverse-drag-tests
            COMMAND snow-shot-floating-toolbar-drag-tests --reverse-hardware-drag-only)
        add_test(NAME snow-shot-floating-toolbar-seam-straddle-drag-tests
            COMMAND snow-shot-floating-toolbar-drag-tests --seam-straddle-drag-only)
        set_tests_properties(
            snow-shot-floating-toolbar-hardware-drag-tests
            snow-shot-floating-toolbar-reverse-drag-tests
            snow-shot-floating-toolbar-seam-straddle-drag-tests
            PROPERTIES LABELS "interactive;windows" RUN_SERIAL TRUE SKIP_RETURN_CODE 77
            TIMEOUT 120 ENVIRONMENT "QT_QPA_PLATFORM=windows"
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()
    add_test(
        NAME snow-shot-floating-toolbar-action-layout-tests
        COMMAND snow-shot-floating-toolbar-drag-tests --action-layout-only
    )
    add_test(
        NAME snow-shot-floating-toolbar-recording-hit-test-tests
        COMMAND snow-shot-floating-toolbar-drag-tests --recording-hit-test-only
    )
    add_test(
        NAME snow-shot-screenshot-selection-reset-command-tests
        COMMAND snow-shot-floating-toolbar-drag-tests --selection-reset-only
    )
    set_tests_properties(snow-shot-screenshot-selection-reset-command-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    add_test(
        NAME snow-shot-screenshot-cancel-ordering-tests
        COMMAND snow-shot-floating-toolbar-drag-tests --cancel-ordering-only -platform offscreen
    )
    set_tests_properties(snow-shot-screenshot-cancel-ordering-tests PROPERTIES
        LABELS "unit"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    add_test(
        NAME snow-shot-jump-to-translation-page-toolbar-tests
        COMMAND snow-shot-floating-toolbar-drag-tests --jump-to-translation-page-only
            -platform offscreen
    )
    set_tests_properties(snow-shot-jump-to-translation-page-toolbar-tests PROPERTIES
        LABELS "unit"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    set_tests_properties(snow-shot-floating-toolbar-drag-tests PROPERTIES
        RUN_SERIAL TRUE
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    set_tests_properties(snow-shot-floating-toolbar-action-layout-tests PROPERTIES
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    set_tests_properties(snow-shot-floating-toolbar-recording-hit-test-tests PROPERTIES
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    if(NOT WIN32)
        set_tests_properties(snow-shot-floating-toolbar-drag-tests PROPERTIES
            ENVIRONMENT
                "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        )
        set_tests_properties(snow-shot-floating-toolbar-action-layout-tests PROPERTIES
            ENVIRONMENT
                "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        )
        set_tests_properties(snow-shot-floating-toolbar-recording-hit-test-tests PROPERTIES
            ENVIRONMENT
                "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        )
    endif()

    add_executable(snow-shot-adqt-dpi-stable-tests
        tests/adqt_dpi_stable_tests.cpp
    )
    if(WIN32)
        target_link_libraries(snow-shot-adqt-dpi-stable-tests PRIVATE comctl32)
    endif()
    target_link_libraries(snow-shot-adqt-dpi-stable-tests PRIVATE
        adqt_icon_core
        ant_design_icons_qt
        ant_design_qt
        Qt6::Widgets
        Qt6::Svg
    )
    snapx_import_offscreen_platform(snow-shot-adqt-dpi-stable-tests)
    add_test(
        NAME snow-shot-adqt-dpi-stable-tests
        COMMAND snow-shot-adqt-dpi-stable-tests
    )
    add_test(NAME snow-shot-toolbar-control-scaling-tests
        COMMAND snow-shot-screenshot-tool-palette-tests --dpi-scaling-only -platform offscreen)
    set_tests_properties(snow-shot-toolbar-control-scaling-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-adqt-dpi-stable-offscreen-tests
        COMMAND snow-shot-adqt-dpi-stable-tests -platform offscreen)
    set_tests_properties(snow-shot-adqt-dpi-stable-offscreen-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-floating-toolbar-dpi-transaction-offscreen-tests
        COMMAND snow-shot-floating-toolbar-drag-tests --dpi-frame-reconcile-only -platform offscreen)
    set_tests_properties(snow-shot-floating-toolbar-dpi-transaction-offscreen-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    if(WIN32)
        set_tests_properties(snow-shot-adqt-dpi-stable-tests PROPERTIES
            ENVIRONMENT
                "QT_QPA_PLATFORM=windows;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QWindowsIntegrationPlugin>"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    else()
        set_tests_properties(snow-shot-adqt-dpi-stable-tests PROPERTIES
            ENVIRONMENT
                "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    endif()

    add_executable(snow-shot-generated-icon-pack-tests
        tests/generated_icon_pack_tests.cpp
        src/presentation/components/icons/icons.cpp
    )
    target_include_directories(snow-shot-generated-icon-pack-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-generated-icon-pack-tests PRIVATE
        ant_design_icons_qt
        Qt6::Widgets
        Qt6::Svg
    )
    if(WIN32 AND QT_FEATURE_static)
        # Exercise the release application's explicit plugin policy even
        # when the Debug preset enables Qt's default plugin imports.
        qt_import_plugins(snow-shot-generated-icon-pack-tests
            NO_DEFAULT INCLUDE ${_snow_shot_static_qt_plugins})
    endif()
    add_test(NAME snow-shot-border-fill-icon-tests
        COMMAND snow-shot-generated-icon-pack-tests --border-fill-only -platform offscreen)
    set_tests_properties(snow-shot-border-fill-icon-tests PROPERTIES TIMEOUT 30 LABELS unit)
    add_test(NAME snow-shot-live-window-status-icon-tests
        COMMAND snow-shot-generated-icon-pack-tests --live-window-status-only -platform offscreen)
    set_tests_properties(snow-shot-live-window-status-icon-tests PROPERTIES TIMEOUT 30 LABELS unit
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-reveal-icon-tests
        COMMAND snow-shot-generated-icon-pack-tests --reveal-only -platform offscreen)
    set_tests_properties(snow-shot-reveal-icon-tests PROPERTIES TIMEOUT 30 LABELS unit
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(
        NAME snow-shot-generated-icon-pack-tests
        COMMAND snow-shot-generated-icon-pack-tests
    )
    if(WIN32)
        set_tests_properties(snow-shot-generated-icon-pack-tests PROPERTIES
            ENVIRONMENT
                "QT_QPA_PLATFORM=windows;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QWindowsIntegrationPlugin>"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    else()
        set_tests_properties(snow-shot-generated-icon-pack-tests PROPERTIES
            ENVIRONMENT
                "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    endif()

    add_executable(snow-shot-application-icon-tests
        tests/application_icon_tests.cpp
        src/presentation/components/icons/icons.cpp
    )
    if(WIN32)
        target_sources(snow-shot-application-icon-tests PRIVATE
            resources/app-icon.ico
            resources/windows-app-icon.rc
        )
    endif()
    target_include_directories(snow-shot-application-icon-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-application-icon-tests PRIVATE
        ant_design_icons_qt
        Qt6::Widgets
        Qt6::Svg
    )
    if(WIN32 AND QT_FEATURE_static)
        qt_import_plugins(snow-shot-application-icon-tests
            NO_DEFAULT INCLUDE ${_snow_shot_static_qt_plugins})
    endif()
    add_test(
        NAME snow-shot-application-icon-tests
        COMMAND snow-shot-application-icon-tests
    )
    set_tests_properties(snow-shot-application-icon-tests PROPERTIES
        ENVIRONMENT
            "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-sidebar-widget-tests
        tests/sidebar_widget_tests.cpp
        include/snapx/presentation/components/sidebarwidget.h
        include/snapx/presentation/styles/themecolorscheme.h
        include/snapx/presentation/styles/thememanager.h
        src/presentation/components/sidebarwidget.cpp
        src/presentation/styles/themecolorscheme.cpp
        src/presentation/styles/thememanager.cpp
    )
    target_include_directories(snow-shot-sidebar-widget-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-sidebar-widget-tests PRIVATE
        ant_design_qt
        snapx_settings_search
        Qt6::Widgets
    )
    if(WIN32)
        target_link_libraries(snow-shot-sidebar-widget-tests PRIVATE ntdll)
    endif()
    add_test(
        NAME snow-shot-sidebar-widget-tests
        COMMAND snow-shot-sidebar-widget-tests
    )
    if(WIN32)
        set_tests_properties(snow-shot-sidebar-widget-tests PROPERTIES
            ENVIRONMENT
                "QT_QPA_PLATFORM=windows;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QWindowsIntegrationPlugin>"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    else()
        set_tests_properties(snow-shot-sidebar-widget-tests PROPERTIES
            ENVIRONMENT
                "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    endif()

    add_executable(snow-shot-application-search-tests
        tests/application_search_tests.cpp
        "${CMAKE_CURRENT_SOURCE_DIR}/../test-support/fonts/recording_test_fonts.qrc"
        include/snapx/presentation/styles/thememanager.h
        src/presentation/styles/themecolorscheme.cpp
        src/presentation/styles/thememanager.cpp
    )
    target_link_libraries(snow-shot-application-search-tests PRIVATE
        snapx_settings_search
    )
    snapx_import_offscreen_platform(snow-shot-application-search-tests)
    add_test(
        NAME snow-shot-application-search-tests
        COMMAND snow-shot-application-search-tests -platform offscreen
    )
    set_tests_properties(snow-shot-application-search-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        LABELS "unit"
    )

    add_executable(snow-shot-main-content-header-tests
        tests/main_content_header_tests.cpp
        include/snapx/presentation/components/sidebarwidget.h
        src/presentation/components/sidebarwidget.cpp
        include/snapx/presentation/components/maincontentheaderwidget.h
        include/snapx/presentation/styles/themecolorscheme.h
        include/snapx/presentation/styles/thememanager.h
        src/presentation/components/maincontentheaderwidget.cpp
        src/presentation/styles/themecolorscheme.cpp
        src/presentation/styles/thememanager.cpp
    )
    target_include_directories(snow-shot-main-content-header-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-main-content-header-tests PRIVATE
        ant_design_icons_qt
        ant_design_qt
        snapx_settings_search
        Qt6::Widgets
        snapx_storage
    )
    if(WIN32)
        target_link_libraries(snow-shot-main-content-header-tests PRIVATE ntdll)
    endif()
    snapx_import_offscreen_platform(snow-shot-main-content-header-tests)
    add_test(
        NAME snow-shot-main-content-header-tests
        COMMAND snow-shot-main-content-header-tests
    )
    if(WIN32)
        set_tests_properties(snow-shot-main-content-header-tests PROPERTIES
            ENVIRONMENT
                "QT_QPA_PLATFORM=windows;QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QWindowsIntegrationPlugin>"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    else()
        set_tests_properties(snow-shot-main-content-header-tests PROPERTIES
            ENVIRONMENT
                "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
            ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    endif()

    add_executable(snow-shot-toolbar-main-panel-tests
        tests/screenshot_toolbar_main_panel_tests.cpp
        include/snapx/presentation/screenshottoolpalette.h
        include/snapx/presentation/styles/thememanager.h
        src/presentation/components/icons/icons.cpp
        src/presentation/styles/thememanager.cpp
        src/presentation/styles/themecolorscheme.cpp
        src/presentation/tools/screenshottoolbarmainpanel.cpp
        src/presentation/tools/screenshottoolpalettebuttons.cpp
        src/presentation/tools/screenshottoolpalettestylecontrols.cpp
        src/presentation/tools/screenshottoolpalettestylecomponents.cpp
        src/presentation/tools/screenshottoolpalettestylemodel.cpp
        src/presentation/tools/screenshottoolpalettestylepresets.cpp
        src/presentation/tools/screenshottoolpalette.cpp
        src/presentation/recording/recordingaudiogainpopover.cpp
        src/presentation/recording/recordingaudiogainpopover.h
    )
    target_include_directories(snow-shot-toolbar-main-panel-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(snow-shot-toolbar-main-panel-tests PRIVATE
        ant_design_qt
        snow_draw_engine_qt_canvas
        Qt6::Widgets
        Qt6::Svg
        Qt6::Network
    )
    add_test(
        NAME snow-shot-toolbar-main-panel-tests
        COMMAND snow-shot-toolbar-main-panel-tests
    )
    set_tests_properties(snow-shot-toolbar-main-panel-tests PROPERTIES
        ENVIRONMENT
            "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
    add_test(NAME snow-shot-toolbar-tooltip-tests
        COMMAND snow-shot-toolbar-main-panel-tests --tooltips-only -platform offscreen)
    add_test(NAME snow-shot-toolbar-action-loading-tests
        COMMAND snow-shot-toolbar-main-panel-tests --action-loading-only -platform offscreen)
    set_tests_properties(snow-shot-toolbar-action-loading-tests PROPERTIES
        LABELS "unit" SNOW_TEST_CROSS_PLATFORM TRUE RUN_SERIAL TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}")
    set_tests_properties(snow-shot-toolbar-tooltip-tests PROPERTIES
        LABELS "unit" SNOW_TEST_CROSS_PLATFORM TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-speech-bubble-toolbar-tests
        COMMAND snow-shot-toolbar-main-panel-tests --speech-bubble-only -platform offscreen)
    add_test(NAME snow-shot-recording-audio-icon-tests
        COMMAND snow-shot-toolbar-main-panel-tests --recording-audio-only -platform offscreen)
    set_tests_properties(snow-shot-recording-audio-icon-tests PROPERTIES
        LABELS "unit" SNOW_TEST_CROSS_PLATFORM TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    set_tests_properties(snow-shot-speech-bubble-toolbar-tests PROPERTIES
        LABELS "unit" SNOW_TEST_CROSS_PLATFORM TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(NAME snow-shot-toolbar-skin-tests
        COMMAND snow-shot-toolbar-main-panel-tests --skin-only -platform offscreen)
    set_tests_properties(snow-shot-toolbar-skin-tests PROPERTIES
        LABELS "unit" SNOW_TEST_CROSS_PLATFORM TRUE TIMEOUT 60
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    add_test(
        NAME snow-shot-toolbar-icon-centering-hidpi-tests
        COMMAND snow-shot-toolbar-main-panel-tests --icon-centering-only
    )
    set_tests_properties(snow-shot-toolbar-icon-centering-hidpi-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT};QT_SCALE_FACTOR=2"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        LABELS "unit;windows"
    )

    if(APPLE)
        add_executable(snow-shot-macos-window-capture-exclusion-tests
            tests/macos_window_capture_exclusion_tests.mm
            src/platform/macos/windowcaptureexclusion.mm)
        target_include_directories(snow-shot-macos-window-capture-exclusion-tests PRIVATE
            include src "${SNAPX_CAPTURE_CRATES_DIR}/crates/capture-c/include")
        target_link_libraries(snow-shot-macos-window-capture-exclusion-tests PRIVATE
            Qt6::Widgets snow_capture_c "${SNAPX_APPKIT_FRAMEWORK}")
        add_test(NAME snow-shot-macos-window-capture-exclusion-tests
            COMMAND snow-shot-macos-window-capture-exclusion-tests -platform cocoa)
        add_test(NAME snow-shot-macos-window-capture-exclusion-pixels-tests
            COMMAND snow-shot-macos-window-capture-exclusion-tests -platform cocoa --pixels)
        set_tests_properties(snow-shot-macos-window-capture-exclusion-tests
            snow-shot-macos-window-capture-exclusion-pixels-tests PROPERTIES
            LABELS "interactive;macos" RUN_SERIAL TRUE TIMEOUT 60 SKIP_RETURN_CODE 77)
    endif()

    add_executable(snow-shot-window-capture-exclusion-tests
        tests/window_capture_exclusion_tests.cpp
        src/presentation/capture/windowcaptureexclusion.h
        src/presentation/capture/windowinputtransparency.h
    )
    target_include_directories(snow-shot-window-capture-exclusion-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    target_link_libraries(snow-shot-window-capture-exclusion-tests PRIVATE Qt6::Widgets)
    add_test(
        NAME snow-shot-window-capture-exclusion-tests
        COMMAND snow-shot-window-capture-exclusion-tests
    )
    set_tests_properties(snow-shot-window-capture-exclusion-tests PROPERTIES
        ENVIRONMENT "${_SNAPX_OFFSCREEN_QPA_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    add_executable(snow-shot-scrolling-capture-exclusion-tests
        tests/scrolling_capture_exclusion_tests.cpp
        src/presentation/capture/screenshotscrollingpipeline.cpp
        src/presentation/capture/screenshotscrollingnativesource.cpp)
    target_include_directories(snow-shot-scrolling-capture-exclusion-tests PRIVATE
        include src "${SNAPX_CAPTURE_CRATES_DIR}/crates/capture-c/include"
        "${SNAPX_CAPTURE_CRATES_DIR}/crates/stitch-images-c/include")
    target_link_libraries(snow-shot-scrolling-capture-exclusion-tests PRIVATE
        snow_canvas_image
        Qt6::Widgets snow_stitch_images_c snapx_diagnostics)
    foreach(_capture_test_function IN ITEMS stream_create_region stream_receive stream_stop
            stream_destroy stream_stats stream_set_target_fps stream_frame_info
            stream_frame_release last_error_message)
        target_compile_definitions(snow-shot-scrolling-capture-exclusion-tests PRIVATE
            "snow_capture_${_capture_test_function}=snow_test_capture_${_capture_test_function}")
    endforeach()
    snapx_import_offscreen_platform(snow-shot-scrolling-capture-exclusion-tests)
    add_test(NAME snow-shot-scrolling-capture-exclusion-tests
        COMMAND snow-shot-scrolling-capture-exclusion-tests -platform offscreen)
    set_tests_properties(snow-shot-scrolling-capture-exclusion-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    get_target_property(_recording_test_sources snow-shot-screenshot-tool-palette-tests SOURCES)
    list(FILTER _recording_test_sources EXCLUDE REGEX "tests/screenshot_tool_palette_tests.cpp$")
    # The shared settings libraries supply the icons, theme objects and Qt metaobjects.
    list(REMOVE_ITEM _recording_test_sources
        src/presentation/components/icons/icons.cpp
        include/snapx/presentation/styles/thememanager.h
        src/presentation/styles/thememanager.cpp
        src/presentation/styles/themecolorscheme.cpp)
    add_executable(snow-shot-screen-recording-controller-tests
        ${_recording_test_sources}
        tests/screen_recording_controller_tests.cpp
        tests/screen_recording_toolbar_auto_hide_tests.cpp
        tests/recording_color_sampler_tests.cpp
        tests/recording_popup_exclusion_tests.cpp
        include/snapx/presentation/screenrecordingcontroller.h
        include/snapx/presentation/screenrecordingfolder.h
        include/snapx/presentation/screenrecordingareawindow.h
        include/snapx/presentation/screenrecordingtoolbarwindow.h
        include/snapx/presentation/screenshotfloatingtoolpalettewindow.h
        include/snapx/presentation/screenshottoolpalettehost.h
        src/presentation/recording/recordingtrimtoolbar.cpp
        src/presentation/recording/recordingtrimsession.cpp
        src/presentation/recording/recordingrenderdialog.cpp
        src/presentation/recording/recordingrenderdialog.h
        src/presentation/recording/recordingrenderjob.cpp
        src/presentation/recording/recordingrenderjob.h
        src/presentation/recording/screenrecordingcontroller.cpp
        src/presentation/recording/recordingcolorsampler.cpp
        src/presentation/recording/recordingcolorsampler.h
        src/presentation/services/screenshotcanvascolorsampler.cpp
        src/presentation/services/screenshotcanvascolorsamplerwindow.cpp
        src/presentation/services/screenshotclipboardservice.cpp
        src/presentation/recording/screenrecordingfolder.cpp
        src/presentation/recording/recordingeffectpreview.cpp
        src/presentation/recording/recordingeffectpreview.h
        src/presentation/recording/recordingeffectstyle.h
        include/snapx/presentation/screenrecordingshortcutcontroller.h
        src/presentation/recording/screenrecordingshortcutcontroller.cpp
        src/presentation/recording/screenrecordingareawindow.cpp
        src/presentation/recording/screenrecordingtoolbarwindow.cpp
        src/presentation/recording/screenrecordinggeometry.cpp
        src/presentation/recording/recordingcountdownoverlay.cpp
        src/presentation/recording/recordingcountdownoverlay.h
        src/presentation/tools/screenshotfloatingtoolpalettewindow.cpp
        src/presentation/tools/screenshotfloatingtoolpalettenative.cpp
        src/presentation/tools/screenshottoolpalettehost.cpp
        src/platform/windows/monitorgeometry.cpp
        src/presentation/core/screenshotgeometry.cpp
        src/presentation/services/screenshotexportartifact.cpp
        include/snapx/presentation/screenshotexportcoordinator.h
        src/presentation/services/screenshotimagefileservice.cpp
        src/presentation/services/screenshotpdfexport.cpp
        src/platform/windows/windowchrome.cpp
    )
    snapx_link_macos_window_platform(snow-shot-screen-recording-controller-tests)
    target_include_directories(snow-shot-screen-recording-controller-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${SNAPX_CAPTURE_CRATES_DIR}/crates/capture-c/include"
        "${SNAPX_CAPTURE_CRATES_DIR}/crates/recording-c/include")
    target_link_libraries(snow-shot-screen-recording-controller-tests PRIVATE
        adqt_icon_core ant_design_icons_qt ant_design_qt snow_draw_engine_qt_canvas
        snapx_storage snapx_image_codec snapx_window_shortcuts snapx_settings
        Qt6::Widgets Qt6::GuiPrivate snow_recording_effects_c snow_capture_c)
    if(APPLE)
        target_sources(snow-shot-screen-recording-controller-tests PRIVATE
            src/platform/macos/windowcaptureexclusion.mm
            tests/macos_capture_exclusion_probe.mm
            tests/macos_recording_modal_probe.mm)
        target_link_libraries(snow-shot-screen-recording-controller-tests PRIVATE "${SNAPX_APPKIT_FRAMEWORK}")
    endif()
    target_compile_definitions(snow-shot-screen-recording-controller-tests PRIVATE SNAPX_TEST_HOOKS=1)
    target_compile_definitions(snow-shot-screen-recording-controller-tests PRIVATE
        SNAPX_TEST_TRANSLATIONS_DIR="${CMAKE_CURRENT_BINARY_DIR}")
    add_dependencies(snow-shot-screen-recording-controller-tests snapx_release_translations)
    target_sources(snow-shot-screen-recording-controller-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../test-support/fonts/recording_test_fonts.qrc")
    # Override only the test executable: exercise the real controller without
    # opening capture devices, recording the desktop, or exporting media.
    target_compile_definitions(snow-shot-screen-recording-controller-tests PRIVATE
        screenshotWindowNamesAtPoint=test_recording_window_names_at_point)
    foreach(_operation create_direct create_deferred finalize_deferred destroy start pause resume request_stop stop state set_audio_gain set_audio_metering take_audio_levels capture_viewport request_exclusions exclusion_status)
        target_compile_definitions(snow-shot-screen-recording-controller-tests PRIVATE
            "snow_recording_session_${_operation}=test_recording_session_${_operation}")
    endforeach()
    foreach(_operation create cancel destroy set_gain set_metering take_levels)
        target_compile_definitions(snow-shot-screen-recording-controller-tests PRIVATE
            "snow_recording_audio_monitor_${_operation}=test_recording_audio_monitor_${_operation}")
    endforeach()
    foreach(_operation create configure set_active retry destroy error)
        target_compile_definitions(snow-shot-screen-recording-controller-tests PRIVATE
            "snow_webcam_${_operation}=test_webcam_${_operation}")
    endforeach()
    snapx_import_offscreen_platform(snow-shot-screen-recording-controller-tests)
    add_test(NAME snow-shot-screen-recording-controller-tests
        COMMAND snow-shot-screen-recording-controller-tests -platform offscreen)
    set_tests_properties(snow-shot-screen-recording-controller-tests PROPERTIES
        LABELS "unit" TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
endif()
