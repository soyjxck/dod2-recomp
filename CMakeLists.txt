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
# The setup that installs the game from the player's own disc, the launcher it
# opens on, and the program around the runtime (PS2Recomp/ps2xLauncher):
# src/main.cpp describes the game to it.
set(PS2X_BUILD_LAUNCHER ON CACHE BOOL "" FORCE)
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

# Hand-written bodies for the game's hottest functions (the runtime's
# runtime/ps2_native.h is what they are written against) are the
# game's own code written again, and are not in this repository: a folder
# beside it (src/*.cpp there), taken into the program when it is there. The
# program builds as before when it is not.
set(DRAKENGARD2_DECOMP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../dod2-decomp" CACHE PATH
    "Folder of native bodies for the game's functions, if any (its src/*.cpp)")
set(DRAKENGARD2_DECOMP_SOURCES)
if(EXISTS "${DRAKENGARD2_DECOMP_DIR}/src")
    file(GLOB DRAKENGARD2_DECOMP_SOURCES CONFIGURE_DEPENDS "${DRAKENGARD2_DECOMP_DIR}/src/*.cpp")
endif()

add_executable(drakengard2
    ${DRAKENGARD2_RECOMPILED_SOURCES}
    ${DRAKENGARD2_SOURCES}
    ${DRAKENGARD2_DECOMP_SOURCES}
    "${PS2X_RUNTIME_DIR}/src/main.cpp"
)

# The program's file name. A tree being worked on can link under another one
# (-DDRAKENGARD2_EXE=drakengard2_dev) and leave the program that is played
# from this build folder as it is.
set(DRAKENGARD2_EXE "drakengard2" CACHE STRING "File name of the program, without its extension")
set_target_properties(drakengard2 PROPERTIES OUTPUT_NAME "${DRAKENGARD2_EXE}")

# Hand-written sources stay out of the unity batches of generated code.
set_source_files_properties(${DRAKENGARD2_SOURCES} "${PS2X_RUNTIME_DIR}/src/main.cpp"
    PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
# The native bodies do the arithmetic of the runtime's VU0, which is built
# for processors with FMA: they are compiled for the same, each by itself.
if(DRAKENGARD2_DECOMP_SOURCES)
    set_source_files_properties(${DRAKENGARD2_DECOMP_SOURCES} PROPERTIES
        SKIP_UNITY_BUILD_INCLUSION ON SKIP_PRECOMPILE_HEADERS ON)
    if(MSVC)
        set_source_files_properties(${DRAKENGARD2_DECOMP_SOURCES} PROPERTIES COMPILE_OPTIONS "/arch:AVX2")
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64")
        set_source_files_properties(${DRAKENGARD2_DECOMP_SOURCES} PROPERTIES COMPILE_OPTIONS "-mavx2;-mfma")
    endif()
endif()
# Bodies that are written but not yet proven in the game keep their
# registration behind switches of their own (BODIES_UNPROVEN, and the emitters'
# BODIES_EMIT_*). DRAKENGARD2_BODIES_UNPROVEN=ON turns them all on, for the
# program that proves them (DRAKENGARD2_NATIVE=check and the rest, docs/DEBUGGING.md);
# a release never has it (tools/package_win.sh refuses one).
option(DRAKENGARD2_BODIES_UNPROVEN "Build the native bodies not yet proven in the game, for the runs that prove them" OFF)
if(DRAKENGARD2_DECOMP_SOURCES AND DRAKENGARD2_BODIES_UNPROVEN)
    set_property(SOURCE ${DRAKENGARD2_DECOMP_SOURCES} APPEND PROPERTY COMPILE_DEFINITIONS
        BODIES_UNPROVEN=1 BODIES_EMIT_COLOUR=1 BODIES_EMIT_COLOUR_ENV=1 BODIES_EMIT_DISPATCH=1)
endif()
# src/main.cpp describes the game to the launcher library, which starts the
# runtime by its entry point, compiled under another name for that. Neither
# takes the precompiled header; and the library's header and the generated
# ones go to that one source, not onto every unit's command line.
set(DRAKENGARD2_MAIN "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp")
set_source_files_properties("${DRAKENGARD2_MAIN}" "${PS2X_RUNTIME_DIR}/src/main.cpp" PROPERTIES
    SKIP_PRECOMPILE_HEADERS ON)
set_source_files_properties("${PS2X_RUNTIME_DIR}/src/main.cpp" PROPERTIES
    COMPILE_DEFINITIONS "PS2X_RUNTIME_MAIN=ps2x_runtime_main")
set_property(SOURCE "${DRAKENGARD2_MAIN}" APPEND PROPERTY INCLUDE_DIRECTORIES
    "${PS2X_LAUNCHER_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/gen")
# A build for processors without AVX2 (-DPS2X_X86_AVX2=OFF, the fork's option)
# is released as another zip than the one the launcher's update asks for
# (tools/package_win.sh names it). src/main.cpp is told, and that source
# alone, so that such a program says what it is and does not update itself
# into the other.
if(DEFINED PS2X_X86_AVX2 AND NOT PS2X_X86_AVX2)
    set_property(SOURCE "${DRAKENGARD2_MAIN}" APPEND PROPERTY COMPILE_DEFINITIONS DRAKENGARD2_NOAVX2=1)
endif()

# The version the launcher and the setup show: -DDRAKENGARD2_VERSION=v0.1.0
# for a release, else what git calls this tree.
set(DRAKENGARD2_VERSION "" CACHE STRING "Version label shown by the launcher (default: git describe)")
set(DRAKENGARD2_SHOWN_VERSION "${DRAKENGARD2_VERSION}")
if(NOT DRAKENGARD2_SHOWN_VERSION)
    execute_process(COMMAND git describe --tags --always --dirty
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        OUTPUT_VARIABLE DRAKENGARD2_SHOWN_VERSION OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
endif()
if(NOT DRAKENGARD2_SHOWN_VERSION)
    set(DRAKENGARD2_SHOWN_VERSION "dev")
endif()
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
# settings.ini as the port ships it, for the launcher: what it writes where a
# player has none, and what Restore Defaults goes back to. The committed file,
# not the working copy, which may hold the choices of whoever builds.
execute_process(COMMAND git show HEAD:settings.ini
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    OUTPUT_VARIABLE DRAKENGARD2_DEFAULT_SETTINGS RESULT_VARIABLE DRAKENGARD2_NO_GIT ERROR_QUIET)
if(DRAKENGARD2_NO_GIT)
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/settings.ini" DRAKENGARD2_DEFAULT_SETTINGS)
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/settings.ini")
# Only the first launch writes these defaults. Keep existing player choices.
if(CMAKE_SYSTEM_NAME STREQUAL "Darwin" AND TARGET ps2_video_ui)
    string(REPLACE "api = opengl" "api = metal" DRAKENGARD2_DEFAULT_SETTINGS "${DRAKENGARD2_DEFAULT_SETTINGS}")
endif()
string(HEX "${DRAKENGARD2_DEFAULT_SETTINGS}" DRAKENGARD2_DEFAULT_SETTINGS)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," DRAKENGARD2_DEFAULT_SETTINGS "${DRAKENGARD2_DEFAULT_SETTINGS}")
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/gen/default_settings.h" CONTENT
"/* Generated from settings.ini by CMakeLists.txt. */
static const char kDefaultSettings[] = {${DRAKENGARD2_DEFAULT_SETTINGS}0};
" @ONLY)
# The list of achievements (achievements/list.json, which
# tools/make_achievements.py writes), as its text: src/main.cpp gives it to
# the launcher, for its Achievements panel, and to the game's own side of them
# (src/achievements.cpp).
set(DRAKENGARD2_ACHIEVEMENT_LIST "${CMAKE_CURRENT_SOURCE_DIR}/achievements/list.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${DRAKENGARD2_ACHIEVEMENT_LIST}")
file(READ "${DRAKENGARD2_ACHIEVEMENT_LIST}" DRAKENGARD2_ACHIEVEMENTS HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," DRAKENGARD2_ACHIEVEMENTS "${DRAKENGARD2_ACHIEVEMENTS}")
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/gen/achievement_list.h" CONTENT
"/* Generated from achievements/list.json by CMakeLists.txt. */
static const char kAchievementList[] = {${DRAKENGARD2_ACHIEVEMENTS}0};
" @ONLY)
if(WIN32)
    # The icon (an original drawing, tools/make_icon.py) and the version block.
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/src/res/app.rc" PROPERTIES
        INCLUDE_DIRECTORIES "${CMAKE_BINARY_DIR}/gen;${CMAKE_CURRENT_SOURCE_DIR}/src/res")
    target_sources(drakengard2 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/res/app.rc")
endif()
if(MSVC)
    # A windowed program, so a double click opens no console. Its output
    # still goes wherever a parent redirects it (the tools' logs), else to the
    # terminal that started it, else to drakengard2.log (the launcher
    # library's routeOutput). -DDRAKENGARD2_CONSOLE=ON links a console
    # program again.
    option(DRAKENGARD2_CONSOLE "Link drakengard2.exe as a console program" OFF)
    if(NOT DRAKENGARD2_CONSOLE)
        target_link_options(drakengard2 PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
    endif()
    # The linker's map of the program, <program>.map beside it: the lines
    # "drakengard2.exe+0x<offset>" of a crash report are named from it
    # (PS2Recomp/tools/resolve_crash.py, docs/DEBUGGING.md). A package keeps
    # it beside the zip, not in it.
    target_link_options(drakengard2 PRIVATE /MAP)
endif()

target_include_directories(drakengard2 PRIVATE
    "${DRAKENGARD2_RECOMPILED_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(drakengard2 PRIVATE ps2_runtime ps2_launcher)

# The translations of the launcher, the setup and the settings menu
# (docs/TRANSLATING.md) beside the built program, as a package has them:
# lang/ps2x from the library's catalogues, lang/drakengard2 from the game's
# own. A build played from its folder then has the languages a release has.
# They are copied each time the program is linked; the tools' runs read the
# two trees' folders themselves (tools/game_env.sh).
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/PS2Recomp/lang" AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/lang")
    add_custom_command(TARGET drakengard2 POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_directory
                "${CMAKE_CURRENT_SOURCE_DIR}/PS2Recomp/lang" "$<TARGET_FILE_DIR:drakengard2>/lang/ps2x"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory
                "${CMAKE_CURRENT_SOURCE_DIR}/lang" "$<TARGET_FILE_DIR:drakengard2>/lang/drakengard2"
        VERBATIM)
endif()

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
