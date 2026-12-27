if(NOT TARGET snapx_mini)
    return()
endif()

# Use CPack's normal encoder to create a second configuration. The standard
# CPackConfig.cmake remains the historical full product configuration.
function(snapx_configure_mini_package)
    # include(CPack) leaves source-package variables in the caller's scope.
    # Start from the saved binary configuration, including its generator and
    # install inputs, so Mini cannot accidentally package the source tree.
    get_cmake_property(_snow_cpack_variables VARIABLES)
    foreach(_variable IN LISTS _snow_cpack_variables)
        if(_variable MATCHES "^CPACK_")
            unset(${_variable})
        endif()
    endforeach()
    include("${CMAKE_BINARY_DIR}/CPackConfig.cmake")
    set(CPACK_PACKAGE_NAME snow-shot-mini)
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "SnapX Mini screenshot utility")
    set(CPACK_PACKAGE_DESCRIPTION_FILE "${CMAKE_SOURCE_DIR}/snapx/packaging/README-mini.txt")
    set(CPACK_RESOURCE_FILE_README "${CMAKE_SOURCE_DIR}/snapx/packaging/README-mini.txt")
    set(CPACK_PACKAGE_INSTALL_DIRECTORY SnowShotMini)
    set(CPACK_PACKAGE_INSTALL_REGISTRY_KEY SnowShotMini)
    set(CPACK_INSTALL_CMAKE_PROJECTS "${CMAKE_BINARY_DIR};${CMAKE_PROJECT_NAME};SnowShotMini;/")
    set(CPACK_COMPONENTS_ALL SnowShotMini)
    if(APPLE)
        include("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/PackageCompression.cmake")
        snapx_apply_dmg_compression()
        set(CPACK_PACKAGE_FILE_NAME "snow-shot-mini-${SNAPX_VERSION}-macos-arm64")
        set(CPACK_DMG_VOLUME_NAME "SnapX Mini")
        set(CPACK_SNAPX_BUNDLE_NAME snapx_mini)
        set(CPACK_SNAPX_PRODUCT_NAME "SnapX Mini")
        set(CPACK_DMG_DS_STORE_SETUP_SCRIPT "${_snow_dmg_assets}/dmg-mini-layout.applescript")
        set(_background "${CMAKE_BINARY_DIR}/macos/dmg-mini-background.svg")
        set(CPACK_DMG_BACKGROUND_IMAGE "${CMAKE_BINARY_DIR}/macos/dmg-mini-background.png")
        configure_file("${_snow_dmg_assets}/dmg-mini-background.svg" "${_background}" @ONLY)
        execute_process(COMMAND /usr/bin/sips -s format png "${_background}"
            --out "${CPACK_DMG_BACKGROUND_IMAGE}" OUTPUT_QUIET COMMAND_ERROR_IS_FATAL ANY)
    else()
        set(SNAPX_PRODUCT_NAME "SnapX Mini")
        set(SNAPX_EXECUTABLE_NAME snapx_mini)
        if(NOT SNOW_WINDOWS_PLATFORM)
            if(NOT SNOW_WINDOWS_ARCHITECTURE)
                set(SNOW_WINDOWS_ARCHITECTURE x64)
            endif()
            set(SNOW_WINDOWS_PLATFORM "windows-${SNOW_WINDOWS_ARCHITECTURE}")
        endif()
        set(CPACK_PACKAGE_FILE_NAME "snow-shot-mini-${SNAPX_VERSION}-${SNOW_WINDOWS_PLATFORM}")
        set(CPACK_PACKAGE_EXECUTABLES snapx_mini "SnapX Mini")
        set(CPACK_CREATE_DESKTOP_LINKS snapx_mini)
        set(CPACK_NSIS_DISPLAY_NAME "SnapX Mini")
        set(CPACK_NSIS_PACKAGE_NAME "SnapX Mini")
        set(CPACK_NSIS_INSTALLED_ICON_NAME "bin\\\\snapx_mini.exe")
        set(CPACK_NSIS_MUI_FINISHPAGE_RUN snapx_mini.exe)
        set(CPACK_NSIS_UNINSTALL_NAME "Uninstall SnapX Mini")
        set(CPACK_NSIS_BRANDING_TEXT "SnapX Mini ${SNAPX_VERSION}")
        set(CPACK_NSIS_EXTRA_INSTALL_COMMANDS "")
        set(CPACK_NSIS_EXTRA_UNINSTALL_COMMANDS "")
        string(CONCAT CPACK_NSIS_DEFINES
            "VIProductVersion \"${SNAPX_VERSION_NUMERIC}.0\"\n"
            "VIAddVersionKey /LANG=1033 \"CompanyName\" \"${SNAPX_VENDOR}\"\n"
            "VIAddVersionKey /LANG=1033 \"FileDescription\" \"SnapX Mini installer\"\n"
            "VIAddVersionKey /LANG=1033 \"FileVersion\" \"${SNAPX_VERSION_NUMERIC}.0\"\n"
            "VIAddVersionKey /LANG=1033 \"InternalName\" \"snow-shot-mini-installer\"\n"
            "VIAddVersionKey /LANG=1033 \"LegalCopyright\" \"${SNAPX_COPYRIGHT}\"\n"
            "VIAddVersionKey /LANG=1033 \"OriginalFilename\" \"${CPACK_PACKAGE_FILE_NAME}.exe\"\n"
            "VIAddVersionKey /LANG=1033 \"ProductName\" \"SnapX Mini\"\n"
            "VIAddVersionKey /LANG=1033 \"ProductVersion\" \"${SNAPX_VERSION}\"\n"
            "!define SNAPX_INSTALLER_PRODUCT_NAME \"SnapX Mini\"\n"
            "!define SNAPX_INSTALLER_EXECUTABLE \"snapx_mini\"\n"
            "!define SNAPX_INSTALLER_UPDATER \"snow-shot-mini-updater\"\n")
        include("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/PackageCompression.cmake")
        if(CPACK_SNAPX_USE_7Z_PAYLOAD)
            snapx_apply_nsis_compression(PAYLOAD)
        else()
            snapx_apply_nsis_compression()
        endif()
        set(SNAPX_NSIS_DIRECTORY "${CMAKE_BINARY_DIR}/snow-shot-mini-nsis")
        include("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/Installer.cmake")
        set(CPACK_MODULE_PATH "${CMAKE_MODULE_PATH}")
        foreach(_var IN ITEMS CPACK_NSIS_EXTRA_INSTALL_COMMANDS CPACK_NSIS_EXTRA_UNINSTALL_COMMANDS)
            string(REPLACE "snow-shot-updater.exe" "snow-shot-mini-updater.exe" ${_var} "${${_var}}")
        endforeach()
    endif()
    cpack_encode_variables()
    configure_file("${CMAKE_ROOT}/Templates/CPackConfig.cmake.in"
        "${CMAKE_BINARY_DIR}/CPackSnowShotMiniConfig.cmake" @ONLY)
endfunction()
snapx_configure_mini_package()
