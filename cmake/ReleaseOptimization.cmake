# Apply before Mini clones the Full targets so both editions use the same policy.
# These libraries contain configuration metadata and infrequent OS/network tasks.
# Mixed settings/storage libraries deliberately keep a speed policy: history
# thumbnails, PNG preparation, clipboard decoding and global shortcuts live there.
set(SNAPX_RELEASE_SIZE_TARGETS
    snapx_settings_catalog snapx_settings_search
    snapx_translation snapx_login_item snapx_administrator
    snapx_permissions snapx_updates snapx_crash_bridge snapx_microtex)
set(SNAPX_RELEASE_SPEED_TARGETS
    snapx snapx_storage snapx_settings snapx_shortcuts
    snapx_window_shortcuts snapx_global_mouse snapx_diagnostics
    snapx_image_codec snapx_image_codec_backend snapx_latex_renderer
    snapx_history_pin snapx_clipboard_placement
    snapx_collage snapx_collage_core snapx_image_split snapx_image_split_core
    snapx_macos_clipboard snapx_macos_cursor snapx_macos_window_platform)

# Serialization/import/export do not participate in image processing loops.
set(SNAPX_RELEASE_SIZE_STORAGE_SOURCES
    src/storage/configurationarchive.cpp
    src/storage/configurationstore.cpp
    src/storage/configurationschema.cpp
    src/storage/exportfilename.cpp
    src/storage/persistedselectioncodec.cpp
    src/storage/persistedwindowgeometry.cpp
    src/storage/settingsadapters.cpp
    src/storage/storagedirectorychange.cpp)

# Settings forms and schema adapters are cold; history, thumbnail/clipboard
# code, streaming translation, theme rendering and shortcut dispatch stay fast.
set(SNAPX_RELEASE_SIZE_SETTINGS_SOURCES
    src/presentation/components/aboutpagewidget.cpp
    src/presentation/components/clouduploadsettingswidget.cpp
    src/presentation/components/customaimodelssettingswidget.cpp
    src/presentation/components/screenrecordingsettingsdialog.cpp
    src/presentation/components/settingscustomwidget.cpp
    src/presentation/components/settingspagewidget.cpp
    src/presentation/components/storagestatussettingswidget.cpp
    src/presentation/components/texttranslationsettingswidget.cpp
    src/presentation/settings/settingsbackend.cpp
    src/presentation/settings/settingsformfield.cpp
    src/presentation/settings/settingsruntimesession.cpp)

# The main executable mixes the shell with the latency-sensitive capture UI.
set(SNAPX_RELEASE_SIZE_SHELL_SOURCES
    src/app/applicationrestart.cpp
    src/presentation/components/contentcardwidget.cpp
    src/presentation/components/maincontentheaderwidget.cpp
    src/presentation/components/screenshottranslationsettingsdialog.cpp
    src/presentation/components/sidebarwidget.cpp
    src/presentation/components/titlebarwidget.cpp)

# Window orchestration and settings are cold. Composition, transformed rows,
# editor painting, image preparation and PDF/export pixel loops stay fast.
set(SNAPX_RELEASE_SIZE_COLLAGE_SOURCES
    src/presentation/collage/collagewindow.cpp
    src/presentation/collage/collagewindowcoordinator.cpp
    src/presentation/collage/collagepdfsettingswidget.cpp)
set(SNAPX_RELEASE_SIZE_IMAGE_SPLIT_SOURCES
    src/presentation/imagesplit/imagesplitwindow.cpp)

if(SNAPX_ENABLE_AGGRESSIVE_RELEASE_OPTIMIZATION OR SNAPX_RELEASE_STATIC)
    foreach(_target IN LISTS SNAPX_RELEASE_SPEED_TARGETS SNAPX_RELEASE_SIZE_TARGETS)
        if(TARGET "${_target}")
            set(_policy speed)
            if(SNAPX_WORKSPACE_ENABLE_RELEASE_SIZE_OPTIMIZATION AND
               _target IN_LIST SNAPX_RELEASE_SIZE_TARGETS)
                set(_policy size)
            endif()
            snow_apply_release_options("${_target}" POLICY "${_policy}")
        endif()
    endforeach()

    snow_apply_release_size_sources(snapx_storage SOURCES
        ${SNAPX_RELEASE_SIZE_STORAGE_SOURCES})

    snow_apply_release_size_sources(snapx_settings SOURCES
        ${SNAPX_RELEASE_SIZE_SETTINGS_SOURCES})

    snow_apply_release_size_sources(snapx SOURCES
        ${SNAPX_RELEASE_SIZE_SHELL_SOURCES})

    snow_apply_release_size_sources(snapx_collage SOURCES
        ${SNAPX_RELEASE_SIZE_COLLAGE_SOURCES})

    snow_apply_release_size_sources(snapx_image_split SOURCES
        ${SNAPX_RELEASE_SIZE_IMAGE_SPLIT_SOURCES})
endif()

if(SNAPX_BUILD_TESTS)
    add_test(NAME snow-shot-release-optimization-policy-tests
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/test-release-optimization.py")
    set_tests_properties(snow-shot-release-optimization-policy-tests PROPERTIES
        LABELS unit TIMEOUT 60)
    if(WIN32)
        add_test(NAME snow-shot-release-optimization-pch-tests
            COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/test-release-optimization-pch.py")
        set_tests_properties(snow-shot-release-optimization-pch-tests PROPERTIES
            LABELS "unit;windows" TIMEOUT 120)
    endif()
endif()
