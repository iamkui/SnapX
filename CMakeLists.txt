cmake_minimum_required(VERSION 4.2)

# Set the deployment target before CMake initializes Apple's compiler flags.
if(CMAKE_HOST_APPLE AND NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "15.0" CACHE STRING "Minimum supported macOS version.")
endif()

if(CMAKE_HOST_WIN32 AND CMAKE_CXX_COMPILER MATCHES "clang-cl")
    find_program(SNOW_MSVC_LIB_EXECUTABLE NAMES lib.exe REQUIRED)
    set(CMAKE_AR "${SNOW_MSVC_LIB_EXECUTABLE}" CACHE FILEPATH "MSVC archiver for clang-cl." FORCE)
endif()

project(snapx_workspace VERSION 0.2.0 LANGUAGES CXX)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/BuildToolchain.cmake")
snow_require_msvc_version()

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/WindowsArchitecture.cmake")
snow_configure_windows_architecture()

set(SNAPX_VERSION "1.2.3")
if(NOT SNAPX_VERSION MATCHES "^([0-9]+\\.[0-9]+\\.[0-9]+)(-[0-9A-Za-z.-]+)?$")
    message(FATAL_ERROR "SNAPX_VERSION must be a semantic version such as 0.8.0-dev")
endif()
set(SNAPX_VERSION_NUMERIC "${CMAKE_MATCH_1}")
set(SNAPX_DISTRIBUTION_CHANNEL "standalone" CACHE STRING
    "SnapX Windows distribution channel: standalone or store.")
set_property(CACHE SNAPX_DISTRIBUTION_CHANNEL PROPERTY STRINGS standalone store)
set(SNAPX_PRIVACY_POLICY_URL "https://snowshot.top/privacy.html" CACHE STRING
    "Public HTTPS privacy policy URL for SnapX.")
if(NOT SNAPX_PRIVACY_POLICY_URL MATCHES "^https://[A-Za-z0-9][A-Za-z0-9./_-]*$")
    message(FATAL_ERROR "SNAPX_PRIVACY_POLICY_URL must be a public HTTPS URL")
endif()
if(NOT SNAPX_DISTRIBUTION_CHANNEL MATCHES "^(standalone|store)$")
    message(FATAL_ERROR "SNAPX_DISTRIBUTION_CHANNEL must be standalone or store")
endif()
if(SNAPX_DISTRIBUTION_CHANNEL STREQUAL "store")
    if(NOT WIN32)
        message(FATAL_ERROR "The SnapX Store channel requires Windows")
    endif()
    if(NOT SNOW_WINDOWS_ARCHITECTURE STREQUAL "x64")
        message(FATAL_ERROR "The SnapX Store channel supports x64 only")
    endif()
    if(NOT SNAPX_VERSION STREQUAL SNAPX_VERSION_NUMERIC)
        message(FATAL_ERROR "The Store channel requires a stable numeric SnapX version")
    endif()
    set(_SNAPX_CONFIGURED_STORE_BUILD 1)
else()
    set(_SNAPX_CONFIGURED_STORE_BUILD 0)
endif()
set(SNAPX_PRODUCT_NAME "SnapX")
set(SNAPX_EXECUTABLE_NAME "snapx")
set(SNAPX_VENDOR "SnapX")
set(SNAPX_DESCRIPTION
    "SnapX - A modern screenshot utility for capturing, annotating, pinning, and recognizing screen content.")
set(SNAPX_HOMEPAGE_URL "https://github.com/iamkui/SnapX")
set(SNAPX_SUPPORT_EMAIL "")
set(SNAPX_COPYRIGHT "Copyright (C) 2025-2026")

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC AND NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    add_compile_options(/MP)
elseif(APPLE)
    # Preserve source/line information in optimized objects for release dSYMs.
    # Debug already supplies -g through CMake's configuration flags.
    add_compile_options("$<$<NOT:$<CONFIG:Debug>>:-g>")
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(ProjectWarnings)
include(Workspace)
include(Qt)
include(RustStaticLibrary)

option(SNAPX_WORKSPACE_BUILD_ANT_DESIGN_QT "Build the Ant Design Qt libraries." ON)
option(SNAPX_WORKSPACE_BUILD_SNOW_IMAGE "Build the Snow Image library." ON)
option(SNAPX_WORKSPACE_BUILD_DRAW_ENGINE "Build the Snow Draw Engine Qt library." ON)
option(SNAPX_WORKSPACE_BUILD_DRAW_ENGINE_DEMO "Build the Snow Draw Engine Qt demo." OFF)
option(SNAPX_WORKSPACE_BUILD_IMAGE_VIEWER "Build Snow Image Viewer." ON)
option(SNAPX_WORKSPACE_BUILD_SNOW_SHOT "Build SnapX." ON)
set(_snow_mini_default ${SNAPX_WORKSPACE_BUILD_SNOW_SHOT})
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES STREQUAL "arm64")
    set(_snow_mini_default OFF)
endif()
option(SNAPX_WORKSPACE_BUILD_SNAPX_MINI "Build SnapX Mini alongside SnapX." ${_snow_mini_default})
if(SNAPX_DISTRIBUTION_CHANNEL STREQUAL "store" AND SNAPX_WORKSPACE_BUILD_SNAPX_MINI)
    message(FATAL_ERROR "The Store channel supports SnapX Full only; disable SNAPX_WORKSPACE_BUILD_SNAPX_MINI")
endif()
if(SNAPX_WORKSPACE_BUILD_SNAPX_MINI AND NOT SNAPX_WORKSPACE_BUILD_SNOW_SHOT)
    message(FATAL_ERROR "SnapX Mini requires SNAPX_WORKSPACE_BUILD_SNOW_SHOT=ON")
endif()
if(SNAPX_WORKSPACE_BUILD_SNAPX_MINI AND APPLE AND NOT CMAKE_OSX_ARCHITECTURES STREQUAL "arm64")
    message(FATAL_ERROR "SnapX Mini supports Apple Silicon (arm64) only on macOS")
endif()
option(SNAPX_WORKSPACE_BUILD_TESTS "Build tests for all enabled projects." ON)
option(SNAPX_BUILD_RUNTIME_TESTS
    "Build focused OCR and crash diagnostics tests without unrelated test targets." OFF)
option(SNAPX_WORKSPACE_BUILD_BENCHMARKS "Build opt-in benchmark targets." OFF)
option(SNAPX_SCROLLING_PERF_DETAIL "Compile detailed scrolling C++ and Rust timings." OFF)
option(SNAPX_WORKSPACE_STRICT_COMPILE "Enable strict warnings for all projects." ON)
option(SNAPX_WORKSPACE_ENABLE_CLANG_TIDY "Run clang-tidy while compiling C++ targets." OFF)
option(SNAPX_WORKSPACE_RELEASE_STATIC "Prefer static libraries and the static MSVC runtime." OFF)
option(SNAPX_WORKSPACE_QT_STATIC "Link the release executable against a static Qt build." OFF)
option(SNAPX_WORKSPACE_PACKAGE_SNOW_SHOT "Configure the SnapX platform package." OFF)
option(
    SNAPX_WORKSPACE_ENABLE_RELEASE_OPTIMIZATION
    "Enable IPO/LTO and size/dead-code linker optimizations for Release targets."
    ON
)

if(APPLE AND SNAPX_WORKSPACE_BUILD_SNOW_SHOT)
    if(CMAKE_OSX_DEPLOYMENT_TARGET VERSION_LESS "15.0")
        message(FATAL_ERROR "SnapX requires CMAKE_OSX_DEPLOYMENT_TARGET >= 15.0")
    endif()
    if(CMAKE_OSX_ARCHITECTURES AND NOT CMAKE_OSX_ARCHITECTURES MATCHES "^(arm64|x86_64)$")
        message(FATAL_ERROR "Build one SnapX architecture at a time: arm64 or x86_64")
    endif()
endif()

set(SNOW_QT_STATIC_DIR "" CACHE PATH
    "Qt 6 CMake package directory for the static release kit.")
if(SNAPX_WORKSPACE_QT_STATIC AND SNOW_QT_STATIC_DIR STREQUAL "" AND
   DEFINED ENV{SNOW_QT_STATIC_DIR} AND NOT "$ENV{SNOW_QT_STATIC_DIR}" STREQUAL "")
    set(SNOW_QT_STATIC_DIR "$ENV{SNOW_QT_STATIC_DIR}" CACHE PATH
        "Qt 6 CMake package directory for the static release kit." FORCE)
endif()
if(SNAPX_WORKSPACE_QT_STATIC AND NOT SNOW_QT_STATIC_DIR STREQUAL "")
    set(Qt6_DIR "${SNOW_QT_STATIC_DIR}" CACHE PATH
        "Qt 6 CMake package directory." FORCE)
endif()

set(SNAPX_WORKSPACE_API_BASE_URL "" CACHE STRING
    "Default SnapX API base URL. Set explicitly for reproducible builds.")
set(SNAPX_WORKSPACE_FREE_TRANSLATION_API_BASE_URL "" CACHE STRING
    "Free translation API base URL. Set explicitly by the build preset.")
set(SNOW_RUST_CARGO_TARGET_DIR
    "${CMAKE_BINARY_DIR}/cargo"
    CACHE PATH
    "Cargo target directory for the active CMake build tree.")
set(SNOW_RUST_RELEASE_PROFILE "release" CACHE STRING
    "Cargo profile used for non-Debug Rust builds.")

snow_workspace_configure_paths()
# Resolve imported metadata before configuring codecs, CRT linkage, or creating
# any workspace targets. Subprojects also use this contract when built alone.
if(SNAPX_WORKSPACE_BUILD_ANT_DESIGN_QT OR SNAPX_WORKSPACE_BUILD_DRAW_ENGINE OR
   SNAPX_WORKSPACE_BUILD_IMAGE_VIEWER OR SNAPX_WORKSPACE_BUILD_SNOW_SHOT)
    snow_find_qt(COMPONENTS Core Gui GLOBAL)
endif()
snow_workspace_configure_options()

snow_msvc_arm64_requires_native_codegen(_snow_arm64_native_codegen)
if(_snow_arm64_native_codegen)
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE OFF)
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_MINSIZEREL OFF)
    add_compile_options($<$<OR:$<CONFIG:Release>,$<CONFIG:MinSizeRel>>:/GL->)
elseif(SNAPX_WORKSPACE_ENABLE_RELEASE_OPTIMIZATION)
    # CMake's IPO abstraction selects /GL + /LTCG on MSVC and -flto on GCC/Clang.
    # Applying it at directory scope also covers the C++ libraries that feed the
    # SnapX executable, instead of optimizing only the final executable.
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_MINSIZEREL ON)
endif()

# Resolve the Snow Image codec profile before any child project can configure
# the shared snow_image target. Child-level cache writes would otherwise occur
# after target creation and leave the cache claiming codecs that were never
# compiled into the library.
if(NOT DEFINED SNOW_IMAGE_PROFILE OR SNOW_IMAGE_PROFILE STREQUAL "")
    set(SNOW_IMAGE_PROFILE "full" CACHE STRING
        "Snow Image codec profile used by the workspace." FORCE)
endif()
set(_snow_workspace_all_image_codecs
    PNG JPEG GIF ICON XBITMAP SVG HEIF JXL EXR WEBP TIFF
)
if(SNOW_IMAGE_PROFILE STREQUAL "full")
    set(_snow_workspace_image_codecs
        ${_snow_workspace_all_image_codecs}
    )
elseif(SNAPX_WORKSPACE_BUILD_SNOW_SHOT)
    # Keep SnapX's raster export codecs and animated pin decoders in the
    # minimal workspace configuration as well as the full profile.
    set(_snow_workspace_image_codecs PNG JPEG GIF HEIF JXL WEBP TIFF)
else()
    set(_snow_workspace_image_codecs)
endif()
foreach(_snow_image_codec IN LISTS _snow_workspace_all_image_codecs)
    list(FIND _snow_workspace_image_codecs "${_snow_image_codec}" _snow_image_codec_index)
    if(_snow_image_codec_index GREATER -1)
        set(_snow_image_codec_value ON)
    else()
        set(_snow_image_codec_value OFF)
    endif()
    set(SNOW_IMAGE_CODEC_${_snow_image_codec} ${_snow_image_codec_value} CACHE BOOL
        "Enable the ${_snow_image_codec} Snow Image codec for this workspace profile." FORCE)
endforeach()
unset(_snow_image_codec)
unset(_snow_image_codec_index)
unset(_snow_image_codec_value)
unset(_snow_workspace_all_image_codecs)
unset(_snow_workspace_image_codecs)

if(SNAPX_WORKSPACE_BUILD_TESTS OR SNAPX_BUILD_RUNTIME_TESTS)
    enable_testing()
endif()

if(SNAPX_WORKSPACE_BUILD_SNOW_SHOT)
    set(_snow_scrolling_perf_features)
    if(SNAPX_SCROLLING_PERF_DETAIL)
        list(APPEND _snow_scrolling_perf_features perf-instrumentation)
    endif()
    snow_add_rust_static_library(snapx_rust_ffi_bundle
        PACKAGE snow-shot-rust-ffi
        MANIFEST_DIR "${CMAKE_CURRENT_SOURCE_DIR}/rust_ffi"
        OUTPUT_NAME snapx_rust_ffi
        FEATURES ${_snow_scrolling_perf_features}
        STRIP_MSVC_DIRECTIVES
    )
    snow_add_rust_bundle_selector(snapx_rust_ffi_selector snapx_rust_ffi_bundle)
    foreach(_snow_rust_ffi_target IN ITEMS
            snow_capture_c
            snow_recording_c
            snow_recording_effects_c
            snow_ui_selector_c
            snow_stitch_images_c
            snow_draw_engine_c
            snow_visual_region_detector_c)
        add_library("${_snow_rust_ffi_target}" INTERFACE)
        target_link_libraries("${_snow_rust_ffi_target}" INTERFACE
            snapx_rust_ffi_selector)
    endforeach()
    unset(_snow_rust_ffi_target)
    target_include_directories(snow_recording_effects_c INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/crates/crates/recording-effects-c/include")
endif()

if(SNAPX_WORKSPACE_BUILD_IMAGE_VIEWER AND NOT SNAPX_WORKSPACE_BUILD_SNOW_IMAGE)
    message(FATAL_ERROR "SNAPX_WORKSPACE_BUILD_IMAGE_VIEWER requires SNAPX_WORKSPACE_BUILD_SNOW_IMAGE=ON")
endif()
if(SNAPX_WORKSPACE_BUILD_ANT_DESIGN_QT AND NOT SNAPX_WORKSPACE_BUILD_SNOW_IMAGE)
    message(FATAL_ERROR "SNAPX_WORKSPACE_BUILD_ANT_DESIGN_QT requires SNAPX_WORKSPACE_BUILD_SNOW_IMAGE=ON")
endif()
if(SNAPX_WORKSPACE_BUILD_SNOW_SHOT AND
   (NOT SNAPX_WORKSPACE_BUILD_ANT_DESIGN_QT OR
    NOT SNAPX_WORKSPACE_BUILD_SNOW_IMAGE OR
    NOT SNAPX_WORKSPACE_BUILD_DRAW_ENGINE))
    message(FATAL_ERROR
        "SNAPX_WORKSPACE_BUILD_SNOW_SHOT requires Ant Design Qt, Snow Image, and the Draw Engine")
endif()

if(SNAPX_WORKSPACE_BUILD_SNOW_IMAGE)
    set(SNOW_IMAGE_BUILD_TESTS ${SNAPX_WORKSPACE_BUILD_TESTS} CACHE BOOL
        "Build Snow Image tests." FORCE)
    if(SNAPX_WORKSPACE_RELEASE_STATIC)
        set(SNOW_IMAGE_BUILD_SHARED OFF CACHE BOOL
            "Build the shared Snow Image library." FORCE)
    else()
        set(SNOW_IMAGE_BUILD_SHARED ON CACHE BOOL
            "Build the shared Snow Image library." FORCE)
    endif()
    set(SNOW_IMAGE_BUILD_STATIC ON CACHE BOOL
        "Build the static Snow Image library." FORCE)
    set(SNOW_IMAGE_BUILD_BENCHMARKS ${SNAPX_WORKSPACE_BUILD_BENCHMARKS} CACHE BOOL
        "Build Snow Image benchmarks." FORCE)
    set(SNOW_IMAGE_ENABLE_INSTALL OFF CACHE BOOL
        "Install Snow Image as a standalone package." FORCE)
    add_subdirectory(image "${CMAKE_BINARY_DIR}/image")
endif()

if(SNAPX_WORKSPACE_BUILD_ANT_DESIGN_QT)
    # Shipping builds retain all themes of icons used by the app and its widgets.
    # Development, benchmarks and other apps keep the public library's full pack.
    if(SNAPX_WORKSPACE_ENABLE_RELEASE_SIZE_OPTIMIZATION AND
       SNAPX_WORKSPACE_BUILD_SNOW_SHOT AND SNAPX_WORKSPACE_PACKAGE_SNOW_SHOT AND
       NOT SNAPX_WORKSPACE_BUILD_TESTS AND NOT SNAPX_WORKSPACE_BUILD_BENCHMARKS AND
       NOT SNAPX_WORKSPACE_BUILD_IMAGE_VIEWER)
        set(ADQT_ICON_USAGE_ROOTS
            "${CMAKE_CURRENT_SOURCE_DIR}/snapx/src"
            "${CMAKE_CURRENT_SOURCE_DIR}/snapx/include"
            "${CMAKE_CURRENT_SOURCE_DIR}/draw_engine_qt/src"
            "${CMAKE_CURRENT_SOURCE_DIR}/draw_engine_qt/include")
    else()
        set(ADQT_ICON_USAGE_ROOTS "")
    endif()
    add_subdirectory(ant_design_qt "${CMAKE_BINARY_DIR}/ant_design_qt")
endif()

if(SNAPX_WORKSPACE_BUILD_DRAW_ENGINE)
    set(SNOW_DRAW_ENGINE_QT_BUILD_DEMO ${SNAPX_WORKSPACE_BUILD_DRAW_ENGINE_DEMO} CACHE BOOL
        "Build the Snow Draw Engine Qt demo." FORCE)
    set(SNOW_DRAW_ENGINE_QT_BUILD_TESTS ${SNAPX_WORKSPACE_BUILD_TESTS} CACHE BOOL
        "Build Snow Draw Engine Qt tests." FORCE)
    set(SNOW_DRAW_ENGINE_QT_BUILD_BENCHMARKS ${SNAPX_WORKSPACE_BUILD_BENCHMARKS} CACHE BOOL
        "Build Snow Draw Engine Qt benchmarks." FORCE)
    set(SNOW_DRAW_ENGINE_QT_STRICT_COMPILE ${SNAPX_WORKSPACE_STRICT_COMPILE} CACHE BOOL
        "Strict Snow Draw Engine Qt compilation." FORCE)
    add_subdirectory(draw_engine_qt "${CMAKE_BINARY_DIR}/draw_engine_qt")
endif()

if(SNAPX_WORKSPACE_BUILD_IMAGE_VIEWER)
    set(SNOW_IMAGE_VIEWER_BUILD_TESTS ${SNAPX_WORKSPACE_BUILD_TESTS} CACHE BOOL
        "Build Snow Image Viewer tests." FORCE)
    set(SNOW_IMAGE_VIEWER_STRICT_COMPILE ${SNAPX_WORKSPACE_STRICT_COMPILE} CACHE BOOL
        "Strict Snow Image Viewer compilation." FORCE)
    set(SNOW_IMAGE_VIEWER_VCPKG_ROOT "${SNOW_VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}"
        CACHE PATH "Root-managed vcpkg installation used for runtime staging." FORCE)
    add_subdirectory(image_viewer "${CMAKE_BINARY_DIR}/image_viewer")
endif()

if(SNAPX_WORKSPACE_BUILD_SNOW_SHOT)
    set(SNAPX_BUILD_TESTS ${SNAPX_WORKSPACE_BUILD_TESTS} CACHE BOOL
        "Build SnapX tests." FORCE)
    set(SNAPX_BUILD_BENCHMARKS ${SNAPX_WORKSPACE_BUILD_BENCHMARKS} CACHE BOOL
        "Build SnapX benchmarks." FORCE)
    set(SNAPX_ENABLE_STRICT_COMPILE ${SNAPX_WORKSPACE_STRICT_COMPILE} CACHE BOOL
        "Strict SnapX compilation." FORCE)
    set(SNAPX_RELEASE_STATIC ${SNAPX_WORKSPACE_RELEASE_STATIC} CACHE BOOL
        "Prefer static SnapX release linkage." FORCE)
    set(SNAPX_QT_STATIC ${SNAPX_WORKSPACE_QT_STATIC} CACHE BOOL
        "Link SnapX against a static Qt build." FORCE)
    set(SNAPX_API_BASE_URL "${SNAPX_WORKSPACE_API_BASE_URL}" CACHE STRING
        "SnapX API base URL." FORCE)
    set(SNAPX_FREE_TRANSLATION_API_BASE_URL "${SNAPX_WORKSPACE_FREE_TRANSLATION_API_BASE_URL}" CACHE STRING
        "Free translation API base URL." FORCE)
    set(SNAPX_LIBCLANG_DIR "${SNOW_LIBCLANG_BIN_DIR}" CACHE PATH
        "Directory containing libclang.dll for Rust bindgen." FORCE)
    set(SNAPX_FFMPEG_BIN_DIR "${SNOW_FFMPEG_ROOT}/bin" CACHE PATH
        "Directory containing FFmpeg runtime DLLs." FORCE)
    set(SNOW_DRAW_ENGINE_QT_BUILD_DEMO ${SNAPX_WORKSPACE_BUILD_DRAW_ENGINE_DEMO} CACHE BOOL
        "Build the nested draw engine demo." FORCE)
    set(SNOW_DRAW_ENGINE_QT_BUILD_TESTS ${SNAPX_WORKSPACE_BUILD_TESTS} CACHE BOOL
        "Build nested draw engine tests." FORCE)
    set(SNOW_DRAW_ENGINE_QT_BUILD_BENCHMARKS ${SNAPX_WORKSPACE_BUILD_BENCHMARKS} CACHE BOOL
        "Build nested draw engine benchmarks." FORCE)
    add_subdirectory(snapx "${CMAKE_BINARY_DIR}/snapx")
endif()

function(_snow_apply_test_labels directory)
    get_property(_directory_tests DIRECTORY "${directory}" PROPERTY TESTS)
    foreach(_snow_test IN LISTS _directory_tests)
        unset(_snow_test_labels)
        get_property(_snow_test_labels TEST "${_snow_test}" DIRECTORY "${directory}" PROPERTY LABELS)
        if(NOT _snow_test_labels OR
           _snow_test_labels STREQUAL "NOTFOUND" OR
           _snow_test_labels MATCHES "-NOTFOUND$")
            set(_snow_test_labels unit)
        endif()
        if(_snow_test MATCHES "real-mouse|uia-e2e")
            list(APPEND _snow_test_labels interactive e2e)
        elseif(_snow_test MATCHES "benchmark|performance")
            list(APPEND _snow_test_labels benchmark)
        elseif(_snow_test MATCHES "pinned-window|context-menu|toolbar|tooltip|recognition-window")
            get_property(_snow_test_portable TEST "${_snow_test}" DIRECTORY "${directory}"
                PROPERTY SNOW_TEST_CROSS_PLATFORM)
            if(NOT _snow_test_portable)
                list(APPEND _snow_test_labels windows)
            endif()
        endif()
        list(REMOVE_DUPLICATES _snow_test_labels)
        set_tests_properties("${_snow_test}" DIRECTORY "${directory}"
            PROPERTIES LABELS "${_snow_test_labels}")
    endforeach()

    get_property(_child_directories DIRECTORY "${directory}" PROPERTY SUBDIRECTORIES)
    foreach(_child_directory IN LISTS _child_directories)
        _snow_apply_test_labels("${_child_directory}")
    endforeach()
endfunction()

if(SNAPX_WORKSPACE_BUILD_TESTS OR SNAPX_BUILD_RUNTIME_TESTS)
    _snow_apply_test_labels("${CMAKE_CURRENT_BINARY_DIR}")
endif()

function(_snow_collect_build_targets directory output_variable)
    get_property(_directory_targets DIRECTORY "${directory}" PROPERTY BUILDSYSTEM_TARGETS)
    get_property(_child_directories DIRECTORY "${directory}" PROPERTY SUBDIRECTORIES)
    set(_collected_targets ${_directory_targets})
    foreach(_child_directory IN LISTS _child_directories)
        _snow_collect_build_targets("${_child_directory}" _child_targets)
        list(APPEND _collected_targets ${_child_targets})
    endforeach()
    list(REMOVE_DUPLICATES _collected_targets)
    set(${output_variable} "${_collected_targets}" PARENT_SCOPE)
endfunction()

if(NOT TARGET snow-all)
    add_custom_target(snow-all)
    _snow_collect_build_targets("${CMAKE_CURRENT_BINARY_DIR}" _snow_workspace_targets)
    foreach(_snow_target IN LISTS _snow_workspace_targets)
        if(TARGET ${_snow_target})
            get_target_property(_snow_target_type "${_snow_target}" TYPE)
            get_target_property(
                _snow_target_exclude_from_all "${_snow_target}" EXCLUDE_FROM_ALL)
        endif()
        if(NOT _snow_target_exclude_from_all AND
           _snow_target_type MATCHES
           "^(EXECUTABLE|STATIC_LIBRARY|SHARED_LIBRARY|MODULE_LIBRARY|OBJECT_LIBRARY)$")
            add_dependencies(snow-all ${_snow_target})
        endif()
        unset(_snow_target_exclude_from_all)
        unset(_snow_target_type)
    endforeach()
    unset(_snow_workspace_targets)
endif()

if(NOT TARGET snow-tests)
    set(_snow_deterministic_test_exclude "interactive|e2e|benchmark")
    add_custom_target(snow-tests
        COMMAND ${CMAKE_CTEST_COMMAND}
            --test-dir "${CMAKE_BINARY_DIR}"
            -C "$<CONFIG>"
            -LE ${_snow_deterministic_test_exclude}
            --output-on-failure
        USES_TERMINAL
        VERBATIM
    )
    add_dependencies(snow-tests snow-all)
    unset(_snow_deterministic_test_exclude)
endif()

if(NOT TARGET snow-benchmarks)
    add_custom_target(snow-benchmarks)
    foreach(_snow_benchmark IN ITEMS
        snow-shot-history-performance-benchmark
        snow-shot-direct-recording-performance-benchmark
        snow-shot-realtime-recording-performance-benchmark
        snow-shot-selection-render-benchmark
        snow-shot-screenshot-toolbar-render-benchmark
        snow-shot-save-to-file-performance-benchmark
        snow-shot-scrolling-preview-benchmark
        snow-shot-scrolling-result-async-benchmark
        snow-shot-scrolling-image-performance-benchmark
    )
        if(TARGET ${_snow_benchmark})
            add_dependencies(snow-benchmarks ${_snow_benchmark})
        endif()
    endforeach()
endif()

if(WIN32)
    set(_snow_format_command powershell -NoProfile -ExecutionPolicy Bypass
        -File "${CMAKE_CURRENT_SOURCE_DIR}/scripts/check-cpp-format.ps1")
    set(_snow_lint_command powershell -NoProfile -ExecutionPolicy Bypass
        -File "${CMAKE_CURRENT_SOURCE_DIR}/scripts/check-rust.ps1")
else()
    set(_snow_format_command bash "${CMAKE_CURRENT_SOURCE_DIR}/scripts/check-cpp-format.sh")
    set(_snow_lint_command bash "${CMAKE_CURRENT_SOURCE_DIR}/scripts/check-rust.sh"
        snow-ocr-process)
endif()
if(NOT TARGET snow-format)
    add_custom_target(snow-format COMMAND ${_snow_format_command} USES_TERMINAL)
endif()
if(NOT TARGET snow-lint)
    add_custom_target(snow-lint COMMAND ${_snow_lint_command} USES_TERMINAL)
endif()

if(SNAPX_WORKSPACE_PACKAGE_SNOW_SHOT AND APPLE)
    include(cmake/MacOSPackage.cmake)
endif()

if(SNAPX_WORKSPACE_PACKAGE_SNOW_SHOT AND NOT APPLE AND
   SNAPX_DISTRIBUTION_CHANNEL STREQUAL "standalone")
    if(NOT TARGET snapx)
        message(FATAL_ERROR "SNAPX_WORKSPACE_PACKAGE_SNOW_SHOT requires SNAPX_WORKSPACE_BUILD_SNOW_SHOT=ON")
    endif()
    set(CPACK_PACKAGE_NAME "snow-shot")
    set(CPACK_INSTALL_CMAKE_PROJECTS "${CMAKE_BINARY_DIR};${CMAKE_PROJECT_NAME};SnowShot;/")
    set(CPACK_COMPONENTS_ALL SnowShot)
    set(CPACK_PACKAGE_VENDOR "${SNAPX_VENDOR}")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${SNAPX_PRODUCT_NAME} screenshot utility")
    set(CPACK_PACKAGE_DESCRIPTION "${SNAPX_DESCRIPTION}")
    set(CPACK_PACKAGE_HOMEPAGE_URL "${SNAPX_HOMEPAGE_URL}")
    set(CPACK_PACKAGE_VERSION "${SNAPX_VERSION}")
    set(CPACK_PACKAGE_INSTALL_DIRECTORY "SnowShot")
    set(CPACK_PACKAGE_INSTALL_REGISTRY_KEY "SnowShot")
    set(CPACK_PACKAGE_FILE_NAME "snow-shot-${SNAPX_VERSION}-${SNOW_WINDOWS_PLATFORM}")
    set(CPACK_PACKAGE_DIRECTORY "${CMAKE_BINARY_DIR}")
    set(CPACK_PACKAGE_CHECKSUM "SHA256")
    set(CPACK_PACKAGE_DESCRIPTION_FILE
        "${CMAKE_CURRENT_SOURCE_DIR}/snapx/packaging/README.txt")
    set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/snapx/LICENSE")
    set(CPACK_RESOURCE_FILE_README
        "${CMAKE_CURRENT_SOURCE_DIR}/snapx/packaging/README.txt")
    set(CPACK_PACKAGE_EXECUTABLES
        "${SNAPX_EXECUTABLE_NAME}" "${SNAPX_PRODUCT_NAME}")
    set(CPACK_CREATE_DESKTOP_LINKS "${SNAPX_EXECUTABLE_NAME}")
    set(CPACK_GENERATOR "NSIS")
    set(CPACK_NSIS_DISPLAY_NAME "${SNAPX_PRODUCT_NAME}")
    set(CPACK_NSIS_PACKAGE_NAME "${SNAPX_PRODUCT_NAME}")
    set(CPACK_NSIS_INSTALL_ROOT "$PROGRAMFILES64")
    set(CPACK_NSIS_EXECUTABLES_DIRECTORY "bin")
    set(CPACK_NSIS_INSTALLED_ICON_NAME "bin\\\\${SNAPX_EXECUTABLE_NAME}.exe")
    set(CPACK_NSIS_MUI_ICON "${CMAKE_CURRENT_SOURCE_DIR}/snapx/resources/app-icon.ico")
    set(CPACK_NSIS_MUI_UNIICON "${CMAKE_CURRENT_SOURCE_DIR}/snapx/resources/app-icon.ico")
    set(CPACK_NSIS_MUI_FINISHPAGE_RUN "${SNAPX_EXECUTABLE_NAME}.exe")
    set(CPACK_NSIS_UNINSTALL_NAME "Uninstall ${SNAPX_PRODUCT_NAME}")
    set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
    set(CPACK_NSIS_MODIFY_PATH OFF)
    set(CPACK_NSIS_MANIFEST_DPI_AWARE ON)
    string(CONCAT CPACK_NSIS_DEFINES
        "VIProductVersion \"${SNAPX_VERSION_NUMERIC}.0\"\n"
        "VIAddVersionKey /LANG=1033 \"CompanyName\" \"${SNAPX_VENDOR}\"\n"
        "VIAddVersionKey /LANG=1033 \"FileDescription\" \"${SNAPX_PRODUCT_NAME} installer\"\n"
        "VIAddVersionKey /LANG=1033 \"FileVersion\" \"${SNAPX_VERSION_NUMERIC}.0\"\n"
        "VIAddVersionKey /LANG=1033 \"InternalName\" \"snow-shot-installer\"\n"
        "VIAddVersionKey /LANG=1033 \"LegalCopyright\" \"${SNAPX_COPYRIGHT}\"\n"
        "VIAddVersionKey /LANG=1033 \"OriginalFilename\" \"${CPACK_PACKAGE_FILE_NAME}.exe\"\n"
        "VIAddVersionKey /LANG=1033 \"ProductName\" \"${SNAPX_PRODUCT_NAME}\"\n"
        "VIAddVersionKey /LANG=1033 \"ProductVersion\" \"${SNAPX_VERSION}\""
    )
    set(CPACK_NSIS_BRANDING_TEXT "${SNAPX_PRODUCT_NAME} ${SNAPX_VERSION}")
    set(CPACK_NSIS_BRANDING_TEXT_TRIM_POSITION "CENTER")
    set(CPACK_NSIS_HELP_LINK "${SNAPX_HOMEPAGE_URL}")
    set(CPACK_NSIS_URL_INFO_ABOUT "${SNAPX_HOMEPAGE_URL}")
    set(CPACK_NSIS_CONTACT "${SNAPX_SUPPORT_EMAIL}")
    set(CPACK_VERBATIM_VARIABLES ON)
    include(cmake/PackageCompression.cmake)
    option(SNAPX_USE_7Z_PAYLOAD "Use executable-aware 7z installer payload compression." ON)
    if(SNAPX_USE_7Z_PAYLOAD)
        include(cmake/InstallerPayload.cmake)
        snapx_add_installer_payload()
        add_dependencies(snapx snow-shot-payload-extractor)
        if(TARGET snapx_mini)
            add_dependencies(snapx_mini snow-shot-payload-extractor)
        endif()
        snapx_apply_nsis_compression(PAYLOAD)
    else()
        snapx_apply_nsis_compression()
    endif()
    include(cmake/Installer.cmake)
    include(CPack)
endif()

if(SNAPX_WORKSPACE_PACKAGE_SNOW_SHOT AND SNAPX_DISTRIBUTION_CHANNEL STREQUAL "standalone")
    include(cmake/MiniPackage.cmake)
endif()
