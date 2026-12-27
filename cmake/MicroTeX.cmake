include_guard(GLOBAL)

# The upstream build always creates a sample and selects extra platform dependencies. Build
# only its pinned library closure using SnapX's resolved Qt kit and CRT configuration.
function(snapx_add_latex_renderer)
    if(TARGET snapx_latex_renderer)
        return()
    endif()
    include(FetchContent)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    find_package(tinyxml2 CONFIG REQUIRED)
    FetchContent_Declare(snow_microtex_source
        URL "https://codeload.github.com/NanoMichael/MicroTeX/zip/0e3707f6dafebb121d98b53c64364d16fefe481d"
        URL_HASH "SHA512=4b6e410fd80488b59a190a9e17658dfb26e02c5c0694a64a981146eef38c4756b2f2d5196b926d8ba1b5e8460cf5082ba99dfee7169716b6117edd15b9e68189"
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE
        SOURCE_SUBDIR snow-shot-no-upstream-build)
    FetchContent_MakeAvailable(snow_microtex_source)

    set(_support "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/microtex")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${_support}/patch_source.py" "${_support}/compact_tables.py"
        "${_support}/preview.h" "${_support}/preview.cpp"
        "${_support}/tables.h" "${_support}/tables.cpp")
    set(_source "${CMAKE_CURRENT_BINARY_DIR}/microtex-source")
    set(_patch_key "0e3707f6dafebb121d98b53c64364d16fefe481d")
    foreach(_patch_file IN ITEMS patch_source.py compact_tables.py preview.h preview.cpp
                                 tables.h tables.cpp)
        file(SHA256 "${_support}/${_patch_file}" _patch_hash)
        string(APPEND _patch_key "${_patch_hash}")
    endforeach()
    string(SHA256 _patch_key "${_patch_key}")
    set(_existing_key "")
    if(EXISTS "${_source}/snow-patch-key.txt")
        file(READ "${_source}/snow-patch-key.txt" _existing_key)
    endif()
    if(NOT _patch_key STREQUAL _existing_key)
        # file(COPY) can skip patched files whose timestamps match upstream.
        # Regeneration must always patch a pristine copy and drop obsolete files.
        file(REMOVE_RECURSE "${_source}")
        file(MAKE_DIRECTORY "${_source}")
        file(COPY "${snow_microtex_source_SOURCE_DIR}/src" DESTINATION "${_source}")
        execute_process(COMMAND "${Python3_EXECUTABLE}" "${_support}/patch_source.py" "${_source}"
            RESULT_VARIABLE _patch_result OUTPUT_VARIABLE _patch_output ERROR_VARIABLE _patch_error)
        if(NOT _patch_result EQUAL 0)
            message(FATAL_ERROR "MicroTeX integration patch failed: ${_patch_output}${_patch_error}")
        endif()
        configure_file("${_support}/preview.h" "${_source}/src/preview.h" COPYONLY)
        configure_file("${_support}/preview.cpp" "${_source}/src/preview.cpp" COPYONLY)
        configure_file("${_support}/tables.h" "${_source}/src/tables.h" COPYONLY)
        configure_file("${_support}/tables.cpp" "${_source}/src/tables.cpp" COPYONLY)
        file(WRITE "${_source}/snow-patch-key.txt" "${_patch_key}")
    endif()

    # These directories contain the complete math implementation and generated metrics.
    # The immutable SHA prevents new upstream files from silently expanding this closure.
    set(_sources)
    foreach(_directory IN ITEMS atom box core fonts utils res/builtin res/font res/parser res/reg res/sym)
        file(GLOB _directory_sources "${_source}/src/${_directory}/*.cpp")
        list(APPEND _sources ${_directory_sources})
    endforeach()
    list(APPEND _sources "${_source}/src/latex.cpp" "${_source}/src/render.cpp"
        "${_source}/src/platform/qt/graphic_qt.cpp" "${_source}/src/preview.cpp"
        "${_source}/src/tables.cpp")
    add_library(snapx_microtex STATIC ${_sources})
    set_property(TARGET snapx_microtex PROPERTY SNOW_MICROTEX_UPSTREAM_SOURCE
        "${snow_microtex_source_SOURCE_DIR}")
    target_include_directories(snapx_microtex SYSTEM PUBLIC "${_source}/src")
    target_compile_features(snapx_microtex PUBLIC cxx_std_20)
    target_compile_definitions(snapx_microtex PRIVATE BUILD_QT)
    target_link_libraries(snapx_microtex PUBLIC Qt6::Gui tinyxml2::tinyxml2)
    if(MSVC)
        # /W0 alone does not override the parent directory's individually enabled
        # diagnostics. Disable those upstream-only warnings explicitly as well.
        target_compile_options(snapx_microtex PRIVATE /W0 /WX- /utf-8
            /wd4242 /wd4254 /wd4263 /wd4265 /wd4287 /wd4289 /wd4296 /wd4311
            /wd4545 /wd4546 /wd4547 /wd4549 /wd4555 /wd4619 /wd4640 /wd4826
            /wd4905 /wd4906 /wd4928)
        # MSBuild places inherited /w1NNNN options after DisableSpecificWarnings,
        # re-enabling them despite /W0 and /wdNNNN. Remove only explicit warning
        # enables from this dependency; application targets retain strict checks.
        get_target_property(_microtex_options snapx_microtex COMPILE_OPTIONS)
        list(FILTER _microtex_options EXCLUDE REGEX "^/(w[1-4]|we)[0-9]+$")
        set_property(TARGET snapx_microtex PROPERTY COMPILE_OPTIONS "${_microtex_options}")
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(snapx_microtex PRIVATE -w)
    endif()
    set_target_properties(snapx_microtex PROPERTIES
        AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_CLANG_TIDY "")

    set(_qrc "<RCC>\n  <qresource prefix=\"/snapx/microtex\">\n")
    file(GLOB_RECURSE _font_files RELATIVE "${snow_microtex_source_SOURCE_DIR}/res"
        "${snow_microtex_source_SOURCE_DIR}/res/*.ttf")
    file(GLOB _unicode_xml RELATIVE "${snow_microtex_source_SOURCE_DIR}/res"
        "${snow_microtex_source_SOURCE_DIR}/res/greek/*.xml"
        "${snow_microtex_source_SOURCE_DIR}/res/cyrillic/*.xml")
    list(APPEND _font_files ${_unicode_xml})
    list(SORT _font_files)
    foreach(_resource IN LISTS _font_files)
        string(APPEND _qrc "    <file alias=\"${_resource}\">${snow_microtex_source_SOURCE_DIR}/res/${_resource}</file>\n")
    endforeach()
    string(APPEND _qrc "  </qresource>\n</RCC>\n")
    set(_qrc_path "${CMAKE_CURRENT_BINARY_DIR}/snapx_microtex.qrc")
    file(CONFIGURE OUTPUT "${_qrc_path}" CONTENT "${_qrc}" @ONLY)
    qt_add_resources(_resource_sources "${_qrc_path}")
    target_sources(snapx_microtex PRIVATE ${_resource_sources})

    # FetchContent is outside vcpkg's license collector. Keep original notices in the repository
    # so every Windows/macOS package collector can include them without locating a build tree.
    set(_repo "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/..")
    add_library(snapx_latex_renderer STATIC
        "${_repo}/snapx/include/snapx/presentation/screenshotlatexrenderer.h"
        "${_repo}/snapx/src/presentation/ocr/screenshotlatexrenderer.cpp")
    target_include_directories(snapx_latex_renderer PUBLIC "${_repo}/snapx/include")
    target_compile_features(snapx_latex_renderer PUBLIC cxx_std_20)
    target_compile_definitions(snapx_latex_renderer PRIVATE BUILD_QT)
    target_link_libraries(snapx_latex_renderer PUBLIC Qt6::Core Qt6::Gui PRIVATE snapx_microtex)
    set_target_properties(snapx_latex_renderer PROPERTIES AUTOMOC ON AUTOUIC OFF AUTORCC OFF)
    if(COMMAND snow_apply_strict_warnings)
        snow_apply_strict_warnings(snapx_latex_renderer)
    endif()
endfunction()
