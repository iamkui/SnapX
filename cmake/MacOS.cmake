snow_embed_sparkle(snapx snapx.app SnowShot)
# The Rust static archive does not propagate Cargo's native link metadata to CMake.
find_package(PkgConfig REQUIRED)
set(_snow_saved_pkg_config_path "$ENV{PKG_CONFIG_PATH}")
set(ENV{PKG_CONFIG_PATH} "${SNOW_FFMPEG_ROOT}/lib/pkgconfig")
set(_snow_saved_pkg_config_argn "${PKG_CONFIG_ARGN}")
if(SNAPX_RELEASE_STATIC)
    set(PKG_CONFIG_ARGN --static)
endif()
pkg_check_modules(SNAPX_FFMPEG REQUIRED IMPORTED_TARGET GLOBAL
    libavfilter libavformat libavcodec libswresample libswscale libavutil)
set(PKG_CONFIG_ARGN "${_snow_saved_pkg_config_argn}")
set(ENV{PKG_CONFIG_PATH} "${_snow_saved_pkg_config_path}")

# FindPkgConfig places Apple's two-token `-framework Name` pairs in
# INTERFACE_LINK_OPTIONS. CMake de-duplicates repeated options, which can leave
# later framework names as bare linker inputs. The complete framework closure
# is resolved with find_library below, so remove the unsafe pkg-config pairs
# while preserving unrelated options such as -pthread.
include("${CMAKE_CURRENT_LIST_DIR}/PkgConfigAppleFrameworks.cmake")
get_target_property(_snow_ffmpeg_link_options
    PkgConfig::SNAPX_FFMPEG INTERFACE_LINK_OPTIONS)
if(_snow_ffmpeg_link_options)
    snow_strip_pkg_config_apple_framework_options(
        _snow_ffmpeg_link_options ${_snow_ffmpeg_link_options})
    set_property(TARGET PkgConfig::SNAPX_FFMPEG PROPERTY
        INTERFACE_LINK_OPTIONS "${_snow_ffmpeg_link_options}")
endif()
set(_snow_native_libraries PkgConfig::SNAPX_FFMPEG objc)
foreach(_framework IN ITEMS AppKit ApplicationServices AVFoundation AudioToolbox
        Carbon CoreAudio CoreFoundation CoreGraphics CoreImage CoreMedia CoreVideo
        Foundation IOSurface Metal ScreenCaptureKit Security VideoToolbox)
    find_library(SNOW_MACOS_${_framework} NAMES ${_framework} REQUIRED)
    list(APPEND _snow_native_libraries "${SNOW_MACOS_${_framework}}")
endforeach()
if(TARGET snapx_rust_ffi_bundle)
    # Each feature variant is a complete Rust archive. Full hosts omit the
    # default archive, so both variants need their native dependency closure.
    foreach(_snow_rust_bundle IN ITEMS
            snapx_rust_ffi_bundle snapx_full_rust_ffi_bundle)
        if(TARGET ${_snow_rust_bundle})
            target_link_libraries(${_snow_rust_bundle} INTERFACE ${_snow_native_libraries})
        endif()
    endforeach()
else()
    target_link_libraries(snow_recording_c INTERFACE ${_snow_native_libraries})
    target_link_libraries(snow_capture_c INTERFACE ${_snow_native_libraries})
endif()

set_target_properties(snapx PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_LIST_DIR}/../snapx/packaging/macos/Info.plist.in"
    MACOSX_BUNDLE_BUNDLE_NAME "SnapX"
    MACOSX_BUNDLE_BUNDLE_VERSION "${SNAPX_VERSION_NUMERIC}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${SNAPX_VERSION_NUMERIC}"
    MACOSX_BUNDLE_ICON_FILE "snow-shot.icns"
    INSTALL_RPATH "@executable_path/../Frameworks"
    INSTALL_RPATH_USE_LINK_PATH TRUE)

foreach(_snow_bundle_language IN ITEMS en zh-Hans zh-Hant)
    set(_snow_bundle_strings
        "${CMAKE_CURRENT_LIST_DIR}/../snapx/packaging/macos/${_snow_bundle_language}.lproj/InfoPlist.strings")
    set_source_files_properties("${_snow_bundle_strings}" PROPERTIES
        MACOSX_PACKAGE_LOCATION "Resources/${_snow_bundle_language}.lproj")
    target_sources(snapx PRIVATE "${_snow_bundle_strings}")
endforeach()

set(_snow_macos_icon_artwork
    "${CMAKE_CURRENT_LIST_DIR}/../snapx/resources/app-icon.svg")
set(_snow_macos_icon "${CMAKE_CURRENT_BINARY_DIR}/macos/snow-shot.icns")
add_custom_command(
    OUTPUT "${_snow_macos_icon}"
    COMMAND "${CMAKE_COMMAND}"
        -DSNOW_MACOS_ICON_ARTWORK=${_snow_macos_icon_artwork}
        -DSNOW_MACOS_ICON_OUTPUT=${_snow_macos_icon}
        -P "${CMAKE_CURRENT_LIST_DIR}/GenerateMacOSIcon.cmake"
    DEPENDS
        "${_snow_macos_icon_artwork}"
        "${CMAKE_CURRENT_LIST_DIR}/GenerateMacOSIcon.cmake"
    COMMENT "Generating the SnapX macOS application icon"
    VERBATIM)
set_source_files_properties("${_snow_macos_icon}" PROPERTIES
    GENERATED TRUE
    MACOSX_PACKAGE_LOCATION Resources)
target_sources(snapx PRIVATE "${_snow_macos_icon}")
if(TARGET snapx_image_codec_backend)
    set_target_properties(snapx_image_codec_backend PROPERTIES
        INSTALL_RPATH "@loader_path" INSTALL_RPATH_USE_LINK_PATH TRUE)
endif()
target_link_options(snapx PRIVATE -Wl,-headerpad_max_install_names)

if(SNAPX_RELEASE_STATIC)
    get_filename_component(_snow_static_qt_prefix "${Qt6_DIR}/../../.." ABSOLUTE)
    set(_snow_static_qt_licenses "${_snow_static_qt_prefix}/share/snow-apps/qt-licenses")
    if(NOT IS_DIRECTORY "${_snow_static_qt_licenses}")
        message(FATAL_ERROR
            "The audited static Qt license bundle is missing: ${_snow_static_qt_licenses}")
    endif()
    install(DIRECTORY "${_snow_static_qt_licenses}/"
        DESTINATION "snapx.app/Contents/Resources/snapx/licenses/third-party/qt"
        COMPONENT SnowShot)
    install(DIRECTORY "${SNOW_FFMPEG_ROOT}/share/"
        DESTINATION "snapx.app/Contents/Resources/snapx/licenses/third-party/vcpkg"
        COMPONENT SnowShot FILES_MATCHING PATTERN "copyright")
endif()

# Keep the crash collector inside the app, beside the main executable and worker.
set(_snow_handler_zlib "")
if(NOT SNAPX_RELEASE_STATIC)
    set(_snow_handler_zlib "$<TARGET_FILE:ZLIB::ZLIB>")
endif()
add_custom_command(TARGET snapx POST_BUILD
    COMMAND "${CMAKE_COMMAND}"
        "-DSNOW_HANDLER_SOURCE=${SNOW_CRASHPAD_HANDLER}"
        "-DSNOW_HANDLER_DIRECTORY=$<TARGET_FILE_DIR:snapx>"
        "-DSNOW_HANDLER_ZLIB=${_snow_handler_zlib}"
        -P "${CMAKE_CURRENT_LIST_DIR}/StageCrashHandler.cmake"
    VERBATIM)
install(PROGRAMS "${SNOW_CRASHPAD_HANDLER}"
    DESTINATION "snapx.app/Contents/MacOS" COMPONENT SnowShot)

# Archive UUID-matched symbols outside the app bundle for offline symbolication.
find_program(SNOW_DSYMUTIL dsymutil REQUIRED)
if(TARGET snow_ocr_process)
    configure_file("${CMAKE_CURRENT_LIST_DIR}/GenerateDiagnosticsSymbols.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/GenerateDiagnosticsSymbols.cmake.in" @ONLY)
    file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/GenerateSnowShotDiagnosticsSymbols-$<CONFIG>.cmake"
        INPUT "${CMAKE_CURRENT_BINARY_DIR}/GenerateDiagnosticsSymbols.cmake.in")
    add_custom_target(snow-shot-diagnostics-symbols
        COMMAND "${CMAKE_COMMAND}" -P
            "${CMAKE_CURRENT_BINARY_DIR}/GenerateSnowShotDiagnosticsSymbols-$<CONFIG>.cmake"
        DEPENDS snapx snow_ocr_process
        VERBATIM)
endif()
target_compile_options(snapx PRIVATE -g)
foreach(_snow_diagnostics_target snapx_diagnostics snapx_crash_bridge snow_ocr_diagnostics_bridge)
    if(TARGET ${_snow_diagnostics_target})
        target_compile_options(${_snow_diagnostics_target} PRIVATE -g)
    endif()
endforeach()

set(SNOW_MACOS_OCR_ASSETS_ENABLED OFF)
if(CMAKE_OSX_ARCHITECTURES STREQUAL "x86_64")
    set(SNOW_MACOS_OCR_ARCH x64)
else()
    set(SNOW_MACOS_OCR_ARCH arm64)
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(SNOW_MACOS_OCR_TOOL "${CMAKE_CURRENT_LIST_DIR}/../scripts/macos-ocr.py")
set(SNOW_MACOS_OCR_MANIFEST "${CMAKE_CURRENT_LIST_DIR}/../snapx/packaging/ocr-asset-manifest.json")
if(CMAKE_OSX_ARCHITECTURES MATCHES "^(arm64|x86_64)$" AND TARGET snow_ocr_process)
    set(SNOW_MACOS_OCR_ASSETS_ENABLED ON)
    set(_snow_macos_ocr_runtime_arguments)
    if(NOT SNAPX_RELEASE_STATIC)
        list(APPEND _snow_macos_ocr_runtime_arguments --library-dir "${SNOW_FFMPEG_ROOT}/lib")
    endif()
    foreach(_host IN ITEMS snapx snow-shot-ocr-recognition-service-tests)
        if(TARGET ${_host})
            # Always check the content hashes: Cargo can rebuild the worker without
            # relinking its Qt host. A host POST_BUILD hook would miss that update.
            add_custom_target(${_host}-ocr-assets
                COMMAND "${Python3_EXECUTABLE}" "${SNOW_MACOS_OCR_TOOL}" stage
                    --arch "${SNOW_MACOS_OCR_ARCH}"
                    --manifest "${SNOW_MACOS_OCR_MANIFEST}"
                    --runtime-dir "$<TARGET_FILE_DIR:${_host}>"
                    --worker "$<TARGET_FILE:snow_ocr_process>"
                    ${_snow_macos_ocr_runtime_arguments}
                DEPENDS snow_ocr_process
                    "${SNOW_MACOS_OCR_TOOL}" "${SNOW_MACOS_OCR_MANIFEST}"
                VERBATIM)
            add_dependencies(${_host} ${_host}-ocr-assets)
        endif()
    endforeach()
    install(DIRECTORY "$<TARGET_FILE_DIR:snapx>/assets/ocr"
        DESTINATION "snapx.app/Contents/MacOS/assets" COMPONENT SnowShot)
endif()

if(NOT SNAPX_QT_STATIC)
    include("${CMAKE_CURRENT_LIST_DIR}/Qt.cmake")
    snow_qt_bin_directory(_snow_qt_bin)
    if(NOT TARGET Qt6::QOffscreenIntegrationPlugin)
        message(FATAL_ERROR "The selected Qt kit does not provide the offscreen platform plugin")
    endif()
    install(FILES "$<TARGET_FILE:Qt6::QOffscreenIntegrationPlugin>"
        DESTINATION "snapx.app/Contents/PlugIns/platforms" COMPONENT SnowShot)
    find_program(SNOW_MACDEPLOYQT NAMES macdeployqt HINTS "${_snow_qt_bin}"
        NO_DEFAULT_PATH REQUIRED)
else()
    set(SNOW_MACDEPLOYQT "")
endif()
set(SNOW_MACOS_CODESIGN_IDENTITY "-" CACHE STRING
    "PROJECT requires the persistent release certificate; AUTO provisions a development identity; '-' uses ad-hoc signing")
if(SNOW_MACOS_CODESIGN_IDENTITY STREQUAL "")
    message(FATAL_ERROR "SNOW_MACOS_CODESIGN_IDENTITY must be PROJECT, AUTO, a certificate identity, or '-'")
elseif(SNOW_MACOS_CODESIGN_IDENTITY STREQUAL "PROJECT" OR SNAPX_WORKSPACE_PACKAGE_SNOW_SHOT)
    execute_process(
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/../scripts/macos-signing.py" identity
        RESULT_VARIABLE _snow_release_identity_result
        OUTPUT_VARIABLE _snow_release_identity
        ERROR_VARIABLE _snow_release_identity_error
        OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(NOT _snow_release_identity_result EQUAL 0)
        message(FATAL_ERROR "Project release signing identity unavailable: ${_snow_release_identity_error}")
    endif()
    if(NOT SNOW_MACOS_CODESIGN_IDENTITY STREQUAL "PROJECT" AND
       NOT SNOW_MACOS_CODESIGN_IDENTITY STREQUAL "${_snow_release_identity}")
        message(FATAL_ERROR "Distributable DMGs must use the project release signing identity")
    endif()
    set(SNOW_MACOS_CODESIGN_IDENTITY "${_snow_release_identity}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_LIST_DIR}/../snapx/packaging/macos/release-signing.pem"
        "${CMAKE_CURRENT_LIST_DIR}/../scripts/install-macos.sh")
elseif(SNOW_MACOS_CODESIGN_IDENTITY STREQUAL "AUTO")
    execute_process(
        COMMAND "${CMAKE_CURRENT_LIST_DIR}/../scripts/ensure-macos-codesign-identity.sh"
        RESULT_VARIABLE _snow_codesign_result
        OUTPUT_VARIABLE SNOW_MACOS_CODESIGN_IDENTITY
        ERROR_VARIABLE _snow_codesign_error
        OUTPUT_STRIP_TRAILING_WHITESPACE)
    string(LENGTH "${SNOW_MACOS_CODESIGN_IDENTITY}" _snow_codesign_length)
    if(NOT _snow_codesign_result EQUAL 0 OR
       NOT SNOW_MACOS_CODESIGN_IDENTITY MATCHES "^[0-9A-Fa-f]+$" OR
       NOT _snow_codesign_length EQUAL 40)
        message(FATAL_ERROR
            "Could not provision the local macOS signing identity: ${_snow_codesign_error}")
    endif()
endif()
if(NOT SNOW_MACOS_CODESIGN_IDENTITY STREQUAL "-")
    # Ninja otherwise leaves the raw executable linker/ad-hoc signed, making its
    # TCC designated requirement change on every relink during IDE debugging.
    # Sign a standalone copy because codesign treats the in-bundle executable as
    # the whole bundle, while the raw development layout keeps data under MacOS.
    add_custom_command(TARGET snapx POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:snapx>"
            "$<TARGET_FILE:snapx>.snow-signing"
        COMMAND /usr/bin/codesign --force --sign "${SNOW_MACOS_CODESIGN_IDENTITY}"
            --identifier com.snowshot.snapx "$<TARGET_FILE:snapx>.snow-signing"
        COMMAND /usr/bin/codesign --verify --strict "$<TARGET_FILE:snapx>.snow-signing"
        COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:snapx>.snow-signing"
            "$<TARGET_FILE:snapx>"
        COMMAND "${CMAKE_COMMAND}" -E rm -f "$<TARGET_FILE:snapx>.snow-signing"
        VERBATIM)
endif()
include("${CMAKE_CURRENT_LIST_DIR}/RustLicenses.cmake")
snow_install_rust_licenses(
    COMPONENT SnowShot
    DESTINATION "snapx.app/Contents/Resources/snapx/licenses/third-party/cargo"
    TARGETS snapx_full_rust_ffi_bundle snow_selected_text_c snow_ocr_process snapx_mcp)
# Full includes its default model; Mini supplies its own runtime-only policy.
set(SNOW_MACOS_OCR_RUNTIME_ONLY OFF)
configure_file("${CMAKE_CURRENT_LIST_DIR}/DeployMacOS.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/DeploySnowShotMacOS.cmake" @ONLY)
install(SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/DeploySnowShotMacOS.cmake" COMPONENT SnowShot)
