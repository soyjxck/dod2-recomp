# Building

You need your own disc of Drakengard 2, US release (`SLUS-21373`): the build
translates its executable, and nothing of the game is in the repository.

## macOS (Apple Silicon)

For a local app bundle, disk image and Mac tests, see [Mac packaging](MACOS.md).

Requirements: CMake ≥ 3.21, Ninja, Xcode clang, Python ≥ 3.11 (with Pillow
for the tools that make pictures), and FFmpeg with pkg-config (Homebrew's
`ffmpeg` and `pkgconf`): the runtime plays the game's movies with it. For regenerating the function
map: Ghidra 11.3 or newer with [ghidra-emotionengine-reloaded](https://github.com/chaoticgd/ghidra-emotionengine-reloaded)
and `openjdk@21`.

```sh
git clone --recurse-submodules https://github.com/soyjxck/dod2-recomp.git
tools/extract_iso.sh "/path/to/Drakengard 2 (USA).iso" # -> game/
tools/build_tools.sh                                   # ps2_recomp -> build-tools/
tools/identify_sdk.py                                  # SDK signature scan -> config/sdk_stubs.toml
tools/recompile.sh                                     # game/SLUS_213.73 -> recompiled/
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target drakengard2
tools/record_vu_programs.sh                            # record VU1 microcode, rebuild with it compiled in
tools/record_vu_blocks.sh                              # the same for VU0
tools/play.sh                                          # or: build/drakengard2 game/SLUS_213.73
```

Each of the two recording steps runs the game
unattended into the tutorial of the first mission, records the microcode
it used (`work/vu_profile` for VU1's programs, `work/vu_blocks.txt` for
VU0's) and rebuilds the runtime with it compiled. Parts of the game that
run other microcode fall back to the interpreter until a recording that
includes them is made: run the scripts again with a longer time or
another pad script, or play with `PS2_VU_PROGRAM_PROFILE=$PWD/work/vu_profile`
and `PS2_VU_AOT_PROFILE=$PWD/work/vu_blocks.new.txt` set and then run
`tools/record_vu_programs.sh 0` and `tools/record_vu_blocks.sh 0`, which take
in what was recorded and rebuild. Recordings are game code and stay in
`work/`.

One pass is not always all of it. Where a VU1 program is entered a second
time shows only once its first entry runs compiled, so after the rebuild
record the same scene again, and stop when a run records nothing. Chapter 1,
Verse 4 took two passes: eight programs entered at 0x50, and then the same
eight at 0x1000.

VU1's programs do not all wait for a recording. The game keeps every one
of them in its executable, and the fork's `tools/find_vu_programs.py`
(run by the first recording step, or by hand as that step runs it)
writes those no recording holds to `work/vu_profile_found`; the build
compiles them with the recorded ones. A found program is entered where
the recorded programs of its kind are, so it helps most once the first
recording is made. VU0's blocks are still only recorded.

Optional, only when the function map needs refreshing:

```sh
tools/ghidra_export.sh        # headless Ghidra -> config/ghidra.toml + config/functions.csv
```

`config/drakengard2.toml` is derived from `config/ghidra.toml` with
repo-relative paths; edit the former by hand (stubs/patches) and keep it in
git.

## Windows (x64)

Requirements: Visual Studio 2022 or newer with the C++ workload, CMake ≥ 3.21,
Ninja, Python ≥ 3.11 and Git for Windows; the scripts run from Git Bash, where
`python3` must resolve to a real Python (disable the Microsoft Store
app-execution alias or add a shim). Source `tools/msvc_env.sh` once per shell
to import the MSVC x64 environment; the steps are then the same as on macOS.
The runtime is compiled for AVX2 and FMA (any Intel CPU from Haswell, any
AMD from Zen); on an older processor `drakengard2.exe` does not run (its
log says why when it gets that far). `-DPS2X_X86_AVX2=OFF` at configure
time builds for those, at a large cost in speed (Packaging, below, has that
build made beside the usual one).

Install clang-cl as well: Visual Studio's "C++ Clang tools for Windows"
component, or LLVM's own installer. Where the build finds it, in a Release
build made with Ninja, the vector units' compiled code (the recorded VU0
blocks and the VU1 routines, recorded and found) is compiled by it and
linked with what MSVC makes of the rest, and a fight takes a third less of
the game thread than with MSVC's blocks (Speed in [HISTORY.md](HISTORY.md)).
The configure step says which it is: "VU AOT sources: compiled with
...clang-cl.exe" and "VU1 routines: compiled with ...clang-cl.exe", or
that MSVC compiles them. `-DPS2X_VU_AOT_CLANG_CL=OFF` leaves the VU0 blocks
to MSVC, `-DPS2X_VU_PROGRAM_CLANG_CL=OFF` the VU1 routines.

```sh
source tools/msvc_env.sh
powershell -File tools/extract_iso.ps1 "X:\path\Drakengard 2 (USA).iso"   # -> game/
tools/build_tools.sh && tools/identify_sdk.py && tools/recompile.sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target drakengard2 -j 8
JOBS=8 tools/record_vu_programs.sh && JOBS=8 tools/record_vu_blocks.sh
build/drakengard2 game/SLUS_213.73
```

`recompile.sh` syncs the output with `tools/sync_tree.py` where rsync is
missing. The runtime's FFmpeg DLLs are downloaded at build time and staged
next to `drakengard2.exe`. Cap the jobs: MSVC already spreads each of the
~840 batches of generated code over several cores, and a 32-way build
exhausts 32 GB. `tools/ghidra_export.sh` runs from Git Bash too
(`GHIDRA_HOME`, or a Ghidra under `C:\ghidra`).

While a tree is being worked on, `-DDRAKENGARD2_EXE=drakengard2_dev` links the
program under another name, beside the `drakengard2.exe` that is played from
the same build folder.

`-DDRAKENGARD2_DECOMP_DIR=<folder>` (by default `../dod2-decomp`, beside this
repository) names a folder of native bodies for the game's functions (the
runtime's `runtime/ps2_native.h` is what they are written against): its
`src/*.cpp` are compiled into the program when the folder is there, and the
program builds as ever when it is not, only slower in fights. That folder is
not public (the bodies are the game's own code written again); a build from
this repository alone is complete, and the releases are built with that
folder. Its bodies are compiled for AVX2 and FMA whatever `PS2X_X86_AVX2`
says (For processors without AVX2, below). They run unless
`DRAKENGARD2_NATIVE=off` ([DEBUGGING.md](DEBUGGING.md)). A package's
`BUILD.txt` says whether its program has them.

Bodies that are written but not yet proven in the game are in that folder too,
with their registration behind switches of their own (its `queue.md` lists
them). `-DDRAKENGARD2_BODIES_UNPROVEN=ON` builds them all in, for the program
that proves them; `tools/package_win.sh` refuses a build that has it.

## The function map

`tools/recompile.sh` runs `tools/prepare_function_map.py` before the recompiler:

1. **Clamp non-contiguous functions.** `ExportPS2Functions.java` writes
   `End = body.getMaxAddress() + 1`; for a function with a far tail-call
   chunk this spans everything in between. Each function is clamped to the
   next function start.
2. **Seed missing entry points.** Ghidra only makes functions of what it
   reaches through direct calls. Entry points are added for code pointers
   in data (1,412 of them: virtual tables, and `.ctors`/`.dtors`, which in
   this ELF sit in the executable segment after `.text` and `.vutext`),
   `lui`/`addiu` pairs, J/JAL targets, orphan Ghidra labels and the first
   instruction of every gap. PS2Recomp synthesizes a standalone function for
   each (2,045 here).
3. **Bind SDK functions.** The ELF is stripped, but `ps2_analyzer` matches
   Sony SDK library code by signature. `tools/merge_config.py` binds the
   ones the runtime has handlers for; list names in `[general] sdk_exclude`
   to keep one recompiled.

## Packaging (Windows)

```sh
source tools/msvc_env.sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DDRAKENGARD2_VERSION=v0.1.0-alpha                    # the version the launcher shows
cmake --build build --target drakengard2 -- -j8
tools/package_win.sh v0.1.0-alpha                        # -> dist/dod2-recomp-v0.1.0-alpha-win64.zip
```

The package is `drakengard2.exe`, the FFmpeg DLLs it loads, the Visual C++
runtime, the settings as the repository has them (`settings.default.ini`),
the controller mappings (`gamecontrollerdb.txt`, kept in
`third_party/gamecontrollerdb`), `recomplauncher.json` (what RecompLauncher
and Quiver Launcher read to set the port up), the translations of the
launcher, the setup and the settings menu (`lang/ps2x` from
`PS2Recomp/lang`, `lang/drakengard2` from `lang`; the script first checks
that they are in step with the sources, [TRANSLATING.md](TRANSLATING.md)),
the player's guide and the licences. It holds none of the game's data; the
executable is the recompiled
game with the VU recordings the build was configured with, so make them
first (above). The script refuses a build without them, one configured for
another version, one that is not a Release build or links the program
under another name, one with the bodies not yet proven in it, a program
older than its configuration, a tree or `PS2Recomp` with changes not
committed (but for `settings.ini`), and translations out of step;
`ANY_BUILD=1` packages it all the same, for a try. Unzipped anywhere,
`drakengard2.exe` opens the setup.

There is no `settings.ini` in it, so that a release unzipped over an older
one leaves the player's own alone. The program writes the file where there
is none, from the copy of the committed `settings.ini` the build holds
(`CMakeLists.txt` puts it in at configure time), and the script refuses a
build that holds another. `settings.default.ini` is the same text for a
player to read; nothing reads it.

### For processors without AVX2

The runtime is compiled for AVX2 and FMA unless told otherwise, and a
release can carry a second zip for the processors that have neither:

```sh
source tools/msvc_env.sh
cmake -S . -B build-noavx2 -G Ninja -DCMAKE_BUILD_TYPE=Release -DPS2X_X86_AVX2=OFF \
    -DDRAKENGARD2_VERSION=v0.1.0-alpha -DDRAKENGARD2_DECOMP_DIR=none
cmake --build build-noavx2 --target drakengard2 -- -j8
tools/package_win.sh v0.1.0-alpha build-noavx2   # -> dist/dod2-recomp-v0.1.0-alpha-win64-NoAVX2.zip
```

It is a build folder of its own beside `build`, and a whole build in it;
the VU recordings in `work/` serve both. The native bodies are left out
(`DRAKENGARD2_DECOMP_DIR` names no folder): they are compiled for AVX2 and
FMA, which such a processor cannot run. The script reads `PS2X_X86_AVX2`
from the folder's `CMakeCache.txt` and names the package by it. The program
of such a build shows "(NoAVX2)" after its version and does not look for
updates (`src/main.cpp`): the launcher's update takes the `-win64.zip`,
which holds a program that processor cannot run. It is much slower: the
vector units' fast paths need FMA.

A release is the zip attached to a GitHub release whose tag is the version
(`v0.1.0-alpha`), with a `-win64.zip` name: that is what the launcher of an
installed copy looks for when it checks for updates, and GitHub's SHA-256 of
the file is what it checks the download against. A `-win64-NoAVX2.zip`
beside it does not end that way, and is never taken for it.

There is no script for a Mac package yet. What one has to see to: the
executable links Homebrew's FFmpeg by absolute path (five libav and libsw
dylibs), which the package has to carry, and the runtime leaves empty `mc0`
and `mc1` folders beside `game/`.
