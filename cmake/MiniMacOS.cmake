snow_embed_sparkle(snapx_mini snapx_mini.app SnowShotMini)
set_target_properties(snapx_mini PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/packaging/macos/Info-mini.plist.in"
    MACOSX_BUNDLE_ICON_FILE snow-shot.icns
    INSTALL_RPATH "@executable_path/../Frameworks" INSTALL_RPATH_USE_LINK_PATH TRUE)
target_sources(snapx_mini PRIVATE "${_snow_macos_icon}")
foreach(_language IN ITEMS en zh-Hans zh-Hant)
    set(_strings "${CMAKE_CURRENT_SOURCE_DIR}/packaging/macos/mini/${_language}.lproj/InfoPlist.strings")
    set_source_files_properties("${_strings}" PROPERTIES MACOSX_PACKAGE_LOCATION "Resources/${_language}.lproj")
    target_sources(snapx_mini PRIVATE "${_strings}")
endforeach()
target_link_options(snapx_mini PRIVATE -Wl,-headerpad_max_install_names)
if(SNAPX_RELEASE_STATIC AND CMAKE_BUILD_TYPE STREQUAL "Release")
    # The shared OCR worker's dSYM is collected by the Full symbol rule.
    file(READ "${CMAKE_CURRENT_LIST_DIR}/GenerateDiagnosticsSymbols.cmake.in" _mini_symbols)
    string(REGEX REPLACE "# Cargo.*$" "" _mini_symbols "${_mini_symbols}")
    string(REPLACE "snapx>" "snapx_mini>" _mini_symbols "${_mini_symbols}")
    string(REPLACE "snapx.dSYM" "snapx_mini.dSYM" _mini_symbols "${_mini_symbols}")
    string(CONFIGURE "${_mini_symbols}" _mini_symbols @ONLY)
    file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/GenerateSnowShotMiniDiagnosticsSymbols-$<CONFIG>.cmake"
        CONTENT "${_mini_symbols}")
    add_custom_command(TARGET snapx_mini POST_BUILD COMMAND "${CMAKE_COMMAND}" -P
        "${CMAKE_CURRENT_BINARY_DIR}/GenerateSnowShotMiniDiagnosticsSymbols-$<CONFIG>.cmake"
        VERBATIM)
endif()
if(NOT SNOW_MACOS_CODESIGN_IDENTITY STREQUAL "-")
    add_custom_command(TARGET snapx_mini POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:snapx_mini>"
            "$<TARGET_FILE:snapx_mini>.snow-signing"
        COMMAND /usr/bin/codesign --force --sign "${SNOW_MACOS_CODESIGN_IDENTITY}"
            --identifier com.snowshot.snapx_mini "$<TARGET_FILE:snapx_mini>.snow-signing"
        COMMAND /usr/bin/codesign --verify --strict "$<TARGET_FILE:snapx_mini>.snow-signing"
        COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:snapx_mini>.snow-signing"
            "$<TARGET_FILE:snapx_mini>"
        COMMAND "${CMAKE_COMMAND}" -E rm -f "$<TARGET_FILE:snapx_mini>.snow-signing"
        VERBATIM)
endif()
add_custom_target(snapx_mini-ocr-assets
    COMMAND "${Python3_EXECUTABLE}" "${SNOW_MACOS_OCR_TOOL}" stage
        --arch "${SNOW_MACOS_OCR_ARCH}"
        --manifest "${SNOW_MACOS_OCR_MANIFEST}"
        --runtime-dir "$<TARGET_FILE_DIR:snapx_mini>"
        --worker "$<TARGET_FILE:snow_ocr_process>" --runtime-only
        ${_snow_macos_ocr_runtime_arguments}
    DEPENDS snow_ocr_process VERBATIM)
add_dependencies(snapx_mini snapx_mini-ocr-assets)
install(PROGRAMS "$<TARGET_FILE:snow_ocr_process>" DESTINATION "${_mini_bindir}" COMPONENT SnowShotMini)
install(DIRECTORY "$<TARGET_FILE_DIR:snapx_mini>/assets/ocr"
    DESTINATION "${_mini_bindir}/assets" COMPONENT SnowShotMini PATTERN models EXCLUDE)
if(NOT SNAPX_QT_STATIC)
    install(FILES "$<TARGET_FILE:Qt6::QOffscreenIntegrationPlugin>"
        DESTINATION "snapx_mini.app/Contents/PlugIns/platforms" COMPONENT SnowShotMini)
endif()
if(SNAPX_RELEASE_STATIC)
    install(DIRECTORY "${_snow_static_qt_licenses}/"
        DESTINATION "${_mini_datadir}/snow-shot-mini/licenses/third-party/qt" COMPONENT SnowShotMini)
    install(DIRECTORY "${SNOW_FFMPEG_ROOT}/share/"
        DESTINATION "${_mini_datadir}/snow-shot-mini/licenses/third-party/vcpkg"
        COMPONENT SnowShotMini FILES_MATCHING PATTERN copyright)
endif()
include("${CMAKE_CURRENT_LIST_DIR}/RustLicenses.cmake")
snow_install_rust_licenses(
    COMPONENT SnowShotMini
    DESTINATION "snapx_mini.app/Contents/Resources/snow-shot-mini/licenses/third-party/cargo"
    TARGETS snapx_rust_ffi_bundle snow_ocr_process snapx_mini_mcp)
file(READ "${CMAKE_CURRENT_LIST_DIR}/DeployMacOS.cmake.in" _mini_deploy)
string(REPLACE "@SNOW_MACOS_OCR_RUNTIME_ONLY@" "ON" _mini_deploy "${_mini_deploy}")
string(REPLACE "snapx.app" "snapx_mini.app" _mini_deploy "${_mini_deploy}")
string(REPLACE "snow-shot-mcp" "snow-shot-mini-mcp" _mini_deploy "${_mini_deploy}")
string(REPLACE "snow-shot-updater" "snow-shot-mini-updater" _mini_deploy "${_mini_deploy}")
string(REPLACE "macos-ocr-verification.json" "macos-mini-ocr-verification.json" _mini_deploy "${_mini_deploy}")
string(APPEND _mini_deploy [==[
set(SNAPX_MINI_APP "${_app}")
set(SNAPX_MINI_STATIC @SNAPX_RELEASE_STATIC@)
set(SNAPX_MINI_MCP @SNAPX_ENABLE_MCP@)
include("@CMAKE_CURRENT_LIST_DIR@/AssertMiniMacOSPayload.cmake")
]==])
string(CONFIGURE "${_mini_deploy}" _mini_deploy @ONLY)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/DeploySnowShotMiniMacOS.cmake" "${_mini_deploy}")
install(SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/DeploySnowShotMiniMacOS.cmake" COMPONENT SnowShotMini)
