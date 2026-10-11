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
# several times slower. The recording is game code and stays in work/.
if(NOT PS2X_VU_PROGRAM_PROFILES AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/work/vu_profile/entries.txt")
    set(PS2X_VU_PROGRAM_PROFILES "${CMAKE_CURRENT_SOURCE_DIR}/work/vu_profile" CACHE STRING "" FORCE)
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
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

add_executable(drakengard2
    ${DRAKENGARD2_RECOMPILED_SOURCES}
    ${DRAKENGARD2_SOURCES}
    "${PS2X_RUNTIME_DIR}/src/main.cpp"
)

# Hand-written sources stay out of the unity batches of generated code.
set_source_files_properties(${DRAKENGARD2_SOURCES} PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)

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
