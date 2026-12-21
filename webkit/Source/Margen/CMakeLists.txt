# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors

# Margen: the embedding library, tools and tests.
# Only configured in MARGEN mode (see Source/CMakeLists.txt and Source/cmake/OptionsGTK.cmake).

set(margen_FRAMEWORKS
    WebCore
    PAL
    WTF
    bmalloc
)

# cmakeconfig.h (included by config.h) lives in the build directory root. Our own directory comes before
# WebCore's include list so that our config.h is the one found; WebCore's list covers the internal headers
# that its exported headers include.
set(margen_PRIVATE_INCLUDE_DIRECTORIES
    ${CMAKE_BINARY_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/snapshot
    $<TARGET_PROPERTY:WebCore,INCLUDE_DIRECTORIES>
)

# Sources shared by the tools. The interaction runtime (editing key bindings, clipboard) is `full` only.
set(margen_COMMON_SOURCES
    Engine.cpp
    FileProvider.cpp
    MargenClients.cpp
    MargenLoaderStrategy.cpp
    MargenPlatformStrategies.cpp
    RenderPage.cpp
    WebKitDefaults.cpp
    snapshot/SnapshotCapture.cpp
    snapshot/SnapshotSerialize.cpp
)
if (NOT MARGEN_PROFILE_CORE)
    list(APPEND margen_COMMON_SOURCES
        MargenEditing.cpp
        MargenPasteboardStrategy.cpp
    )
endif ()

# Link check: proves the pieces link and run.
set(margen_smoke_SOURCES smoke.cpp)
set(margen_smoke_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_smoke_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_smoke)
WEBKIT_EXECUTABLE(margen_smoke)

# margen_render (PNG writer, libpng) and margen_reftest (pixel comparison) are `full` only.
if (NOT MARGEN_PROFILE_CORE)
    # HTML file in, PNG out.
    set(margen_render_SOURCES render.cpp PngWriter.cpp ${margen_COMMON_SOURCES})
    set(margen_render_FRAMEWORKS ${margen_FRAMEWORKS})
    set(margen_render_LIBRARIES PNG::PNG)
    set(margen_render_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
    WEBKIT_EXECUTABLE_DECLARE(margen_render)
    WEBKIT_EXECUTABLE(margen_render)
endif ()

if (NOT MARGEN_PROFILE_CORE)
    # Batch reftest comparison (M3).
    set(margen_reftest_SOURCES reftest.cpp ${margen_COMMON_SOURCES})
    set(margen_reftest_FRAMEWORKS ${margen_FRAMEWORKS})
    set(margen_reftest_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
    WEBKIT_EXECUTABLE_DECLARE(margen_reftest)
    WEBKIT_EXECUTABLE(margen_reftest)
endif ()

# Snapshot printer.
set(margen_snapshot_SOURCES snapshot_tool.cpp ${margen_COMMON_SOURCES})
set(margen_snapshot_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_snapshot_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_snapshot)
WEBKIT_EXECUTABLE(margen_snapshot)

# Feature tests (docs/PHASE1-GOAL.md F01 to F28), written against the public API.
set(margen_features_SOURCES features.cpp ${margen_COMMON_SOURCES})
set(margen_features_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_features_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_features)
WEBKIT_EXECUTABLE(margen_features)

if (NOT MARGEN_PROFILE_CORE)
    # Scriptable driver for poking at a page (development tool).
    set(margen_drive_SOURCES drive.cpp ${margen_COMMON_SOURCES})
    set(margen_drive_FRAMEWORKS ${margen_FRAMEWORKS})
    set(margen_drive_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
    WEBKIT_EXECUTABLE_DECLARE(margen_drive)
    WEBKIT_EXECUTABLE(margen_drive)

    # Demo viewer (Margen View layer): optional, needs SDL2 (Ubuntu: libsdl2-dev). The engine does not depend on it.
    find_package(PkgConfig QUIET)
    if (PKG_CONFIG_FOUND)
        pkg_check_modules(MARGEN_SDL2 QUIET IMPORTED_TARGET sdl2)
    endif ()
    if (MARGEN_SDL2_FOUND)
        set(margen_view_SOURCES view.cpp view_support.cpp popups.cpp popup_color.cpp popup_datetime.cpp popup_file.cpp PngWriter.cpp ${margen_COMMON_SOURCES})
        set(margen_view_FRAMEWORKS ${margen_FRAMEWORKS})
        set(margen_view_LIBRARIES PNG::PNG PkgConfig::MARGEN_SDL2)
        set(margen_view_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
        WEBKIT_EXECUTABLE_DECLARE(margen_view)
        WEBKIT_EXECUTABLE(margen_view)
        set_target_properties(margen_view PROPERTIES OUTPUT_NAME margen-view)
        target_compile_options(margen_view PRIVATE -Wall -Wextra -Werror)
    else ()
        message(STATUS "SDL2 not found: margen-view (the demo viewer) is not built")
    endif ()
endif ()

# libFuzzer harnesses (D9): only in a sanitizer tree configured with -DMARGEN_FUZZ=ON (scripts/configure.sh --sanitize --fuzz).
option(MARGEN_FUZZ "Build the libFuzzer harnesses" OFF)
if (MARGEN_FUZZ)
    foreach (_fuzz html css)
        set(margen_fuzz_${_fuzz}_SOURCES fuzz_html.cpp ${margen_COMMON_SOURCES})
        set(margen_fuzz_${_fuzz}_FRAMEWORKS ${margen_FRAMEWORKS})
        set(margen_fuzz_${_fuzz}_LIBRARIES PNG::PNG)
        set(margen_fuzz_${_fuzz}_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
        WEBKIT_EXECUTABLE_DECLARE(margen_fuzz_${_fuzz})
        WEBKIT_EXECUTABLE(margen_fuzz_${_fuzz})
        target_compile_options(margen_fuzz_${_fuzz} PRIVATE -fsanitize=fuzzer-no-link)
        target_link_options(margen_fuzz_${_fuzz} PRIVATE -fsanitize=fuzzer)
    endforeach ()
    target_compile_definitions(margen_fuzz_css PRIVATE MARGEN_FUZZ_CSS=1)
endif ()

# Our own code builds warning-clean (PHASE1-GOAL D1).
target_compile_options(margen_features PRIVATE -Wall -Wextra -Werror)
target_compile_options(margen_snapshot PRIVATE -Wall -Wextra -Werror)
target_compile_options(margen_smoke PRIVATE -Wall -Wextra -Werror)
if (NOT MARGEN_PROFILE_CORE)
    target_compile_options(margen_render PRIVATE -Wall -Wextra -Werror)
    target_compile_options(margen_drive PRIVATE -Wall -Wextra -Werror)
    target_compile_options(margen_reftest PRIVATE -Wall -Wextra -Werror)
endif ()

if (MARGEN_PROFILE_CORE)
    set(domcore_LIBRARY_TYPE SHARED)
    set(domcore_FRAMEWORKS ${margen_FRAMEWORKS})
    set(domcore_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
    set(bridge ${CMAKE_CURRENT_SOURCE_DIR}/../../../native/margen)
    list(APPEND domcore_PRIVATE_INCLUDE_DIRECTORIES ${bridge}/generated
        ${bridge}/generated/glue ${bridge}/include)
    file(GLOB webapi_sources CONFIGURE_DEPENDS "${bridge}/generated/glue/*.cpp")
    set(domcore_SOURCES ${webapi_sources} ${bridge}/cxx/abi.cpp Engine.cpp MargenClients.cpp MargenLoaderStrategy.cpp
        MargenPlatformStrategies.cpp WebKitDefaults.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../native/xpath.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../native/resolve.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../native/domcore.cpp)
    set(host "${CMAKE_CURRENT_SOURCE_DIR}/../../../native")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${host}/generate-dispatch.py" "${host}/domcore.h")
    execute_process(COMMAND python3 "${host}/generate-dispatch.py" "${CMAKE_CURRENT_BINARY_DIR}"
        COMMAND_ERROR_IS_FATAL ANY)
    set_source_files_properties(${webapi_sources} ${bridge}/cxx/abi.cpp
        ${host}/xpath.cpp ${host}/resolve.cpp ${host}/domcore.cpp
        PROPERTIES COMPILE_OPTIONS "-include;${CMAKE_CURRENT_BINARY_DIR}/rename-domcore.h")
    list(APPEND domcore_SOURCES ${host}/dispatch.cpp ${CMAKE_CURRENT_BINARY_DIR}/entrypoints.cpp)
    list(APPEND domcore_PRIVATE_INCLUDE_DIRECTORIES ${host})
    set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/entrypoints.cpp
        PROPERTIES COMPILE_OPTIONS "-O1;-Wno-missing-prototypes")
    WEBKIT_LIBRARY_DECLARE(domcore)
    WEBKIT_LIBRARY(domcore)
    target_link_libraries(domcore PRIVATE LibXml2::LibXml2)
    target_compile_options(domcore PRIVATE -ffunction-sections -fdata-sections -fvisibility=hidden)
    target_link_options(domcore PRIVATE -Wl,-z,nodelete -Wl,--gc-sections -Wl,--no-undefined
        -Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/../../../native/exports.map)
    if (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_BUILD_TYPE MATCHES "^(Release|MinSizeRel)$")
        # Keep public ABI exports and unwind metadata. Fold only safe identical
        # sections. RELR needs glibc >= 2.36, so keep it optional for older targets.
        option(DOMCORE_RELR "Use RELR on modern glibc" ON)
        target_link_options(domcore PRIVATE -Wl,--as-needed,--icf=safe,--strip-all)
        if (DOMCORE_RELR)
            target_link_options(domcore PRIVATE -Wl,-z,pack-relative-relocs)
        endif ()
    endif ()
    set_target_properties(domcore PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/sdk")
endif ()
