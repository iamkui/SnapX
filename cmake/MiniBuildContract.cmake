# Full-only leaf implementations must never enter Mini through a copied source
# list or a transitive static/object library. Shared image codecs and recording
# dependencies remain available because Mini still saves images and records.
include_guard(GLOBAL)

set(SNAPX_MINI_EXCLUDED_SOURCE_NAMES
    accountpagewidget accountsessionservice accountsecretstore
    selectedtexttranslationcoordinator selectedtexttranslationcontroller
    standalonetranslationwindow translationpagewidget translationpagecontroller
    translationservice translationlanguages translationlanguagedetector snowshotapiclient
    texttranslationsettingswidget customaimodelssettingswidget
    screenshottranslationsettingsdialog
    screenshotqrcontroller screenshotqrrecognitionservice
    screenshotimageconversioncontroller screenshotimageconversionview
    screenshottabledocument screenshottableeditor screenshotrecognitionfileexport
    screenshotlatexrenderer screenshotclipboardformularenderer)
list(JOIN SNAPX_MINI_EXCLUDED_SOURCE_NAMES "|" _snow_mini_source_names)
set(SNAPX_MINI_EXCLUDED_SOURCE_PATTERN
    "(^|[/,:])(${_snow_mini_source_names})\\.(cpp|h|mm)($|>)")
set(SNAPX_MINI_EXCLUDED_LINK_TARGETS
    snapx_translation snow_selected_text_c snow_language_detection_c
    snapx_full_rust_ffi_bundle
    opencv_wechat_qrcode opencv_objdetect opencv_dnn
    snapx_latex_renderer snapx_microtex snapx_clipboard_formula_renderer)
set(SNAPX_MINI_EXCLUDED_TARGETS
    ${SNAPX_MINI_EXCLUDED_LINK_TARGETS}
    snapx snapx_edition_full
    snapx_storage snapx_main_window_skin snapx_settings_catalog snapx_settings_search
    snapx_settings snapx_collage snapx_image_split snapx_global_mouse snapx_login_item
    snapx_administrator snapx_permissions snapx_updates
    snapx_diagnostics snapx_crash_bridge snapx_print snapx_airdrop
    snapx_mcp snapx_mcp_build
    snow-shot-updater-binary snow-shot-updater-binary_build
    snapx_release_translations)
if(WIN32)
    # Windows Mini acquires its trusted text OCR worker on demand. macOS Mini
    # bundles the local worker but acquires every selected model on demand.
    list(APPEND SNAPX_MINI_EXCLUDED_TARGETS
        snow_ocr_process snow_ocr_process_build snow_ocr_diagnostics_bridge)
endif()

function(snapx_mini_filter_sources output)
    set(_sources ${ARGN})
    if(NOT _sources)
        set(${output} "" PARENT_SCOPE)
        return()
    endif()
    list(TRANSFORM _sources REPLACE "\\\\" "/")
    list(FILTER _sources EXCLUDE REGEX "${SNAPX_MINI_EXCLUDED_SOURCE_PATTERN}")
    list(FILTER _sources EXCLUDE REGEX "qrc_snow_shot_translations\\.cpp$|/snapx_translations\\.qrc$")
    list(FILTER _sources EXCLUDE REGEX "(^|/)(qrc_snow_shot_microtex\\.cpp|snapx_microtex\\.qrc)$")
    # Qt also attaches generated .qm inputs as header-only target sources. Do
    # not copy these, or building Mini still invokes Full's lrelease commands.
    list(FILTER _sources EXCLUDE REGEX "(^|/)snapx_(en_US|zh_CN|zh_TW)\\.qm$")
    set(${output} "${_sources}" PARENT_SCOPE)
endfunction()

# Inspect target references even inside LINK_ONLY, TARGET_OBJECTS and conditional
# generator expressions. Reject all configurations, including currently inactive
# branches, so switching a preset cannot silently restore an excluded feature.
function(snapx_assert_mini_build_contract root)
    set(_pending ${root})
    set(_visited)
    while(_pending)
        list(POP_FRONT _pending _target)
        if(_target IN_LIST _visited)
            continue()
        endif()
        list(APPEND _visited "${_target}")
        get_target_property(_alias ${_target} ALIASED_TARGET)
        if(_alias)
            list(APPEND _pending "${_alias}")
        endif()
        if(_target IN_LIST SNAPX_MINI_EXCLUDED_TARGETS)
            message(FATAL_ERROR "Mini build includes Full-only target: ${_target} (from ${root})")
        endif()
        foreach(_property IN ITEMS SOURCES INTERFACE_SOURCES LINK_LIBRARIES
                INTERFACE_LINK_LIBRARIES MANUALLY_ADDED_DEPENDENCIES)
            get_target_property(_items ${_target} ${_property})
            if(NOT _items)
                continue()
            endif()
            if(_property MATCHES "SOURCES$")
                foreach(_source IN LISTS _items)
                    string(REPLACE "\\" "/" _source "${_source}")
                    if(_source MATCHES "${SNAPX_MINI_EXCLUDED_SOURCE_PATTERN}" OR
                            _source MATCHES "qrc_snow_shot_translations\\.cpp$|/snapx_translations\\.qrc$" OR
                            _source MATCHES "(^|/)(qrc_snow_shot_microtex\\.cpp|snapx_microtex\\.qrc)$" OR
                            (_source MATCHES "(^|/)snapx_(en_US|zh_CN|zh_TW)\\.qm$" AND
                                NOT _source MATCHES "(^|/)i18n/mini/snapx_[^/]+\\.qm$"))
                        message(FATAL_ERROR "Mini build includes Full-only source: ${_source} (${_target})")
                    endif()
                endforeach()
            endif()
            set(_expressions)
            foreach(_item IN LISTS _items)
                if(TARGET "${_item}")
                    list(APPEND _pending "${_item}")
                elseif(_property MATCHES "SOURCES$")
                    string(REGEX MATCHALL "\\$<TARGET_OBJECTS:[^>]+>" _objects "${_item}")
                    list(APPEND _expressions ${_objects})
                elseif(_item MATCHES "\\$<")
                    list(APPEND _expressions "${_item}")
                endif()
            endforeach()
            string(REGEX MATCHALL "[A-Za-z0-9_.:+-]+" _references "${_expressions}")
            foreach(_reference IN LISTS _references)
                # ':' is also a generator-expression separator. Keep namespace
                # aliases such as Qt6::Core intact while unwrapping expressions.
                string(REGEX REPLACE "(^|[^:]):([^:])" "\\1;\\2" _references_in_item "${_reference}")
                foreach(_dependency IN LISTS _references_in_item)
                    if(TARGET "${_dependency}")
                        list(APPEND _pending "${_dependency}")
                    endif()
                endforeach()
            endforeach()
        endforeach()
    endwhile()
endfunction()
