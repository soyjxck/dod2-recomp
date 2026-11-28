cmake_minimum_required(VERSION 3.21)
project(dod2-recomp CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Pull in the PS2Recomp toolchain + runtime from the submodule.
# The recompiler tool is built standalone (tools/build_tools.sh): its CMake
# uses CMAKE_SOURCE_DIR and cannot be nested.
set(PS2X_BUILD_RECOMP   OFF CACHE BOOL "" FORCE)
set(PS2X_BUILD_ANALYZER OFF CACHE BOOL "" FORCE)
set(PS2X_BUILD_TEST     OFF CACHE BOOL "" FORCE)
set(PS2X_BUILD_STUDIO   OFF CACHE BOOL "" FORCE)
# Per-function enter/exit tracing writes and flushes ps2_log.txt on every guest
# call (~15 MB/s). Re-enable with -DPS2X_ENABLE_AGRESSIVE_LOGS=ON when needed.
set(PS2X_ENABLE_AGRESSIVE_LOGS OFF CACHE BOOL "Enable very verbose/agressive PS2 runtime logs")
# VU1 microprograms recorded from the game (tools/record_vu_programs.sh) are
# compiled into the runtime; without a recording VU1 runs on the interpreter,
# several times slower. The fork's tools/find_vu_programs.py adds the ones no
# recording holds from the game's executable. Both are game code and stay in
# work/.
set(DOD2_VU_RECORDED "${CMAKE_CURRENT_SOURCE_DIR}/work/vu_profile")
set(DOD2_VU_FOUND "${CMAKE_CURRENT_SOURCE_DIR}/work/vu_profile_found")
set(DOD2_VU_PROFILES)
foreach(PROFILE "${DOD2_VU_RECORDED}" "${DOD2_VU_FOUND}")
    if(EXISTS "${PROFILE}/entries.txt")
        list(APPEND DOD2_VU_PROFILES "${PROFILE}")
    endif()
endforeach()
# Kept up to date unless set to something else by hand.
if(NOT PS2X_VU_PROGRAM_PROFILES OR PS2X_VU_PROGRAM_PROFILES STREQUAL "${DOD2_VU_RECORDED}"
   OR PS2X_VU_PROGRAM_PROFILES STREQUAL "${DOD2_VU_FOUND}"
   OR PS2X_VU_PROGRAM_PROFILES STREQUAL "${DOD2_VU_RECORDED};${DOD2_VU_FOUND}")
    set(PS2X_VU_PROGRAM_PROFILES "${DOD2_VU_PROFILES}" CACHE STRING "" FORCE)
endif()
# The VU0 microprograms (the game skins every character with them) are
# compiled a block of instruction pairs at a time from the blocks a run
# executed: PS2_VU_AOT_PROFILE=$PWD/work/vu_blocks.txt while playing through
# a fight. Without it VU0 runs on the interpreter, which in a fight is more
# than half of the EE thread.
if(NOT PS2X_VU_AOT_IMAGES AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/work/vu_blocks.txt")
    set(PS2X_VU_AOT_IMAGES "${CMAKE_CURRENT_SOURCE_DIR}/work/vu_blocks.txt" CACHE STRING "" FORCE)
endif()
add_subdirectory(PS2Recomp)

set(DRAKENGARD2_RECOMPILED_DIR "${CMAKE_CURRENT_SOURCE_DIR}/recompiled")
set(PS2X_RUNTIME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/PS2Recomp/ps2xRuntime")

if(NOT EXISTS "${DRAKENGARD2_RECOMPILED_DIR}/register_functions.cpp")
    message(FATAL_ERROR
        "recompiled/ is empty. Run tools/recompile.sh first (see README).")
endif()

file(GLOB DRAKENGARD2_RECOMPILED_SOURCES CONFIGURE_DEPENDS
    "${DRAKENGARD2_RECOMPILED_DIR}/*.cpp")
file(GLOB DRAKENGARD2_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/debug/*.cpp")

# The installer (src/install) and its setup window (src/ui): the game copied
# from the player's own disc on first run. src/main.cpp starts it, then the
# runtime, whose own entry point is compiled under another name for that.
set(DRAKENGARD2_SETUP_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/install/sha1.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/install/iso.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/install/install.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/wizard.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/pick_win.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/pick_posix.cpp")

add_executable(drakengard2
    ${DRAKENGARD2_RECOMPILED_SOURCES}
    ${DRAKENGARD2_SOURCES}
    ${DRAKENGARD2_SETUP_SOURCES}
    "${PS2X_RUNTIME_DIR}/src/main.cpp"
)

# Hand-written sources stay out of the unity batches of generated code.
set_source_files_properties(${DRAKENGARD2_SOURCES} ${DRAKENGARD2_SETUP_SOURCES} "${PS2X_RUNTIME_DIR}/src/main.cpp"
    PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
# The setup uses none of the runtime's headers, and <windows.h> does not go in
# one file with raylib's, which the precompiled header brings.
set_source_files_properties(${DRAKENGARD2_SETUP_SOURCES} "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp"
    "${PS2X_RUNTIME_DIR}/src/main.cpp" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
set_source_files_properties("${PS2X_RUNTIME_DIR}/src/main.cpp" PROPERTIES
    COMPILE_DEFINITIONS "PS2X_RUNTIME_MAIN=ps2x_runtime_main")

# The version the setup window shows: -DDRAKENGARD2_VERSION=v0.1.0 for a
# release, else what git calls this tree.
set(DRAKENGARD2_VERSION "" CACHE STRING "Version label shown by the setup window (default: git describe)")
set(DRAKENGARD2_SHOWN_VERSION "${DRAKENGARD2_VERSION}")
if(NOT DRAKENGARD2_SHOWN_VERSION)
    execute_process(COMMAND git describe --tags --always --dirty
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        OUTPUT_VARIABLE DRAKENGARD2_SHOWN_VERSION OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
endif()
if(NOT DRAKENGARD2_SHOWN_VERSION)
    set(DRAKENGARD2_SHOWN_VERSION "dev")
endif()
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/wizard.cpp" APPEND PROPERTY
    COMPILE_DEFINITIONS "DRAKENGARD2_VERSION_STRING=\"${DRAKENGARD2_SHOWN_VERSION}\"")
# The same version for the Windows resources (src/res/app.rc): the numbers of
# a vX.Y.Z label, zeros for an untagged tree.
string(REGEX MATCH "^v?([0-9]+)\\.([0-9]+)\\.([0-9]+)" DRAKENGARD2_VERSION_NUMBERS "${DRAKENGARD2_SHOWN_VERSION}")
if(DRAKENGARD2_VERSION_NUMBERS)
    set(DRAKENGARD2_VER_MAJOR "${CMAKE_MATCH_1}")
    set(DRAKENGARD2_VER_MINOR "${CMAKE_MATCH_2}")
    set(DRAKENGARD2_VER_PATCH "${CMAKE_MATCH_3}")
else()
    set(DRAKENGARD2_VER_MAJOR 0)
    set(DRAKENGARD2_VER_MINOR 0)
    set(DRAKENGARD2_VER_PATCH 0)
endif()
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/gen/app_version.h" CONTENT
"/* Generated from CMakeLists.txt: the port's own version. */
#define DRAKENGARD2_VER_MAJOR ${DRAKENGARD2_VER_MAJOR}
#define DRAKENGARD2_VER_MINOR ${DRAKENGARD2_VER_MINOR}
#define DRAKENGARD2_VER_PATCH ${DRAKENGARD2_VER_PATCH}
#define DRAKENGARD2_VERSION_STRING \"${DRAKENGARD2_SHOWN_VERSION}\"
")
if(WIN32)
    # The icon (an original drawing, tools/make_icon.py) and the version block.
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/src/res/app.rc" PROPERTIES
        INCLUDE_DIRECTORIES "${CMAKE_BINARY_DIR}/gen;${CMAKE_CURRENT_SOURCE_DIR}/src/res")
    target_sources(drakengard2 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/res/app.rc")
endif()
if(MSVC)
    # A windowed program, so a double click opens no console. Its output
    # still goes wherever a parent redirects it (the tools' logs), else to the
    # terminal that started it, else to drakengard2.log (src/main.cpp,
    # routeOutput). -DDRAKENGARD2_CONSOLE=ON links a console program again.
    option(DRAKENGARD2_CONSOLE "Link drakengard2.exe as a console program" OFF)
    if(NOT DRAKENGARD2_CONSOLE)
        target_link_options(drakengard2 PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
    endif()
    # getenv and freopen as the rest of the code base uses them.
    set_property(SOURCE ${DRAKENGARD2_SETUP_SOURCES} "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp" APPEND PROPERTY
        COMPILE_DEFINITIONS _CRT_SECURE_NO_WARNINGS)
endif()

target_include_directories(drakengard2 PRIVATE
    "${DRAKENGARD2_RECOMPILED_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(drakengard2 PRIVATE ps2_runtime)

# PS2Recomp maps SSE onto NEON via sse2neon on ARM, but only for targets under
# its own directory; mirror that for ours.
if(CMAKE_SYSTEM_PROCESSOR MATCHES "arm64|aarch64|ARM64|^arm")
    include(FetchContent)
    FetchContent_GetProperties(sse2neon)
    target_include_directories(drakengard2 PRIVATE "${sse2neon_SOURCE_DIR}")
    target_compile_definitions(drakengard2 PRIVATE USE_SSE2NEON)
endif()

# ~54k generated translation units: batch them and precompile the runtime headers.
set_target_properties(drakengard2 PROPERTIES
    UNITY_BUILD ON
    UNITY_BUILD_BATCH_SIZE 64)
target_precompile_headers(drakengard2 PRIVATE
    "${PS2X_RUNTIME_DIR}/include/ps2_runtime_macros.h"
    "${PS2X_RUNTIME_DIR}/include/ps2_runtime.h"
    "${DRAKENGARD2_RECOMPILED_DIR}/ps2_recompiled_functions.h"
    "${DRAKENGARD2_RECOMPILED_DIR}/ps2_recompiled_stubs.h"
    "${PS2X_RUNTIME_DIR}/include/ps2_syscalls.h"
    "${PS2X_RUNTIME_DIR}/include/ps2_stubs.h")

if(PS2X_ENABLE_DEBUG_UI)
    # The debugger panel and the settings menu (F2) are drawn with imgui, which
    # the runtime library does not link: the game builds both sources.
    target_sources(drakengard2 PRIVATE "${PS2X_RUNTIME_DIR}/src/lib/ps2_debug_panel.cpp"
        "${PS2X_RUNTIME_DIR}/src/lib/ps2_settings_menu_ui.cpp")
    set_source_files_properties("${PS2X_RUNTIME_DIR}/src/lib/ps2_settings_menu_ui.cpp" PROPERTIES
        SKIP_UNITY_BUILD_INCLUSION ON SKIP_PRECOMPILE_HEADERS ON)
    target_link_libraries(drakengard2 PRIVATE rlImGui imgui)
    target_compile_definitions(drakengard2 PRIVATE PS2X_ENABLE_DEBUG_UI=1)
    # The setup window is drawn with the same libraries; without them the
    # game installs from the command line only.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/wizard.cpp" APPEND PROPERTY
        COMPILE_DEFINITIONS DRAKENGARD2_SETUP_UI=1)
endif()
if(WIN32)
    target_link_libraries(drakengard2 PRIVATE ole32 shell32 uuid)   # the setup's file pickers
endif()

# No LTO here: whole-program optimisation over ~54k generated functions makes
# link times impractical. The runtime library itself still gets release flags.

if(MSVC)
    # Unity batches of generated code exceed the COFF section limit, and
    # raylib's CloseWindow clashes with the WinAPI import (same workaround as
    # upstream's ps2EntryRunner).
    target_compile_options(drakengard2 PRIVATE /bigobj)
    target_link_options(drakengard2 PRIVATE /FORCE:MULTIPLE)
endif()
if(COMMAND ps2x_stage_ffmpeg_runtime_dlls)
    ps2x_stage_ffmpeg_runtime_dlls(drakengard2)   # Windows: FFmpeg DLLs beside the exe
endif()
