# dod2-recomp

Static recompilation of **Drakengard 2** / Drag-On Dragoon 2 (PS2, USA,
`SLUS-21373`) to a native macOS/PC executable, built on
[PS2Recomp](https://github.com/ran-j/PS2Recomp). It is made the same way as
[dod-recomp](https://github.com/soyjxck/dod-recomp) (the first game) and on
the same fork, [soyjxck/PS2Recomp](https://github.com/soyjxck/PS2Recomp)
(upstream + our runtime fixes), included as the `PS2Recomp/` submodule.

Status: **in progress** - boots through the logos, the opening movie, the
title screen and the menus into a new game; the first scene, its dialogue
and the tutorial of Chapter 1 play, with the pad and with sound (see the
status log).

No game data is included. You need your own copy of the disc.

## Installing

`drakengard2` installs the game itself. Started without arguments, it looks
for the game in the `game` folder beside the executable; when it is not there
a setup window opens (Welcome, Game disc, Install), in which the player adds
their own disc: the `.iso`, or a folder holding the disc's files, picked or
dropped onto the window. The disc is read natively (ISO 9660, nothing is
mounted), accepted only if `SYSTEM.CNF` boots `SLUS_213.73` and that file has
the SHA-1 of the release this was recompiled from, copied into
`game/setup.partial` and moved into place once it is whole. The memory cards
(`game/mc0`, `game/mc1`) are never touched. The game then starts, as it does
directly from then on.

```sh
drakengard2                      # the game; the setup first if it is not installed
drakengard2 --setup              # the setup again (install over a damaged copy)
drakengard2 --install <disc>     # the same install from the command line
drakengard2 game/SLUS_213.73     # the runtime on that file, as before: what the tools here do
```

The install goes to the folder of the executable (in a Mac `.app`, to
`~/Library/Application Support/Drakengard 2 Recompiled`), or to
`DRAKENGARD2_INSTALL_BASE`: `DRAKENGARD2_INSTALL_BASE=. build/drakengard2` runs
a build on the `game/` of this tree. Started this way the game runs with the
install as its working directory, so `settings.ini` and the saves are found
there, and with the defaults of `tools/game_env.sh`.

On Windows `drakengard2.exe` is a windowed program, so a double click opens
no console. What it prints goes where a parent redirects it (the logs of
the tools here), else to the terminal that started it, else to
`drakengard2.log` in the install, the run before it kept as
`drakengard2.prev.log`. `-DDRAKENGARD2_CONSOLE=ON` links a console program
again. Its icon is `src/res/app.ico`, an original drawing made by
`tools/make_icon.py`; `src/res/app.rc` carries it and the version block.

Tried on Windows and, by the arm64 session, on macOS: `--install` from the
`.iso` and from a folder of the disc's files (on the Mac the result is the
same, file for file, as what `tools/extract_iso.sh` makes), every page of
the setup window driven by `DRAKENGARD2_SETUP_AUTO`, `_ADD` and `_GRAB`
(on a retina display too), Start Game handing over to the game, and in a
Mac bundle the install under Application Support with nothing written
inside the bundle. Not tried on either: the file pickers and dropping a
file on the window, which need a person.

The code is `src/main.cpp` (the entry point, in front of the runtime's),
`src/install/` (the disc reader and the install) and `src/ui/` (the window:
Dear ImGui in a raylib window, the libraries of the runtime's debug panel).
For players the steps are in [docs/PLAYING.md](docs/PLAYING.md), which a
package ships as its README.

## Layout

| Path | What |
|---|---|
| `PS2Recomp/` | Submodule (our fork): recompiler (`ps2xRecomp`), runtime (`ps2xRuntime`), IOP emulator (`ps2xIOP`) |
| `config/drakengard2.toml` | Recompiler config (stubs, patches, Ghidra function map) |
| `config/functions.csv` | Function boundaries exported from Ghidra (raw) |
| `config/entry_points.toml` | *(generated)* Extra entry points Ghidra missed |
| `config/sdk_stubs.toml` | *(generated)* SDK functions found by ps2_analyzer's SCE signature DB, bound to runtime HLE |
| `src/` | Game-specific code - linked into `drakengard2`: `main.cpp` (the entry point: the setup, then the runtime), `install/` and `ui/` (the installer and its window), `overrides.cpp` (hooks, the wider view, debugging aids), `prompts.cpp` (the button pictures by the device in use), `bot.cpp` (a player for test runs), `settings_rows.cpp` (this game's lines in the F2 menu), `game_settings.h` (what those lines change) |
| `docs/PLAYING.md` | The player's guide, which a package ships as its README |
| `tools/` | Helper scripts |
| `game/` | *(ignored)* Extracted disc contents; also the runtime's `cdrom0:` root |
| `recompiled/` | *(ignored)* Generated C++ (~54k files) |
| `work/` | *(ignored)* Everything else that is made from the disc: merged configs, recordings, frame dumps, the Ghidra project |

## Building (macOS, Apple Silicon)

Requirements: CMake ≥ 3.21, Ninja, Xcode clang. For regenerating the function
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

The two recording steps are as in dod-recomp. Each runs the game
unattended into the tutorial of the first mission, records the microcode
it used (`work/vu_profile` for VU1's programs, `work/vu_blocks.txt` for
VU0's) and rebuilds the runtime with it compiled. Parts of the game that
run other microcode fall back to the interpreter until a recording that
includes them is made: run the scripts again with a longer time or
another pad script, or play with `PS2_VU_PROGRAM_PROFILE=work/vu_profile`
and `PS2_VU_AOT_PROFILE=$PWD/work/vu_blocks.new.txt` set and then run
`tools/record_vu_blocks.sh 0`. Recordings are game code and stay in
`work/`.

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

## Building (Windows, x64)

Requirements: Visual Studio 2022 or newer with the C++ workload, CMake ≥ 3.21,
Ninja, Python ≥ 3.11 and Git for Windows; the scripts run from Git Bash, where
`python3` must resolve to a real Python (disable the Microsoft Store
app-execution alias or add a shim). Source `tools/msvc_env.sh` once per shell
to import the MSVC x64 environment; the steps are then the same as on macOS.
The runtime is compiled for AVX2 and FMA (any Intel CPU from Haswell, any
AMD from Zen); on an older processor `drakengard2.exe` says so and exits.
`-DPS2X_X86_AVX2=OFF` at configure time builds for those, at a large cost
in speed.

Install clang-cl as well: Visual Studio's "C++ Clang tools for Windows"
component, or LLVM's own installer. Where the build finds it, the recorded
VU blocks (and nothing else) are compiled by it and linked with what MSVC
makes of the rest, and a fight takes a third less of the game thread than
with MSVC's blocks (Speed in the status log). The configure step says which it
is: "VU AOT sources: compiled with ...clang-cl.exe", or that clang-cl was
not found. `-DPS2X_VU_AOT_CLANG_CL=OFF` leaves them to MSVC.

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

The fork's test suite builds and runs the same way (keep the recompiler on,
the tests include its headers, and leave `CMAKE_CXX_FLAGS` alone: overriding
it drops MSVC's `/EHsc`, and the scheduler tests then fail because
destructors do not run when its transfer exception unwinds):

```sh
cmake -S PS2Recomp -B build-tests -G Ninja -DCMAKE_BUILD_TYPE=Release -DPS2X_BUILD_TEST=ON -DPS2X_BUILD_STUDIO=OFF
cmake --build build-tests --target ps2x_tests
(cd PS2Recomp && ../build-tests/ps2xTest/ps2x_tests.exe)
```

### Packaging (Windows)

```sh
source tools/msvc_env.sh
cmake -S . -B build -DDRAKENGARD2_VERSION=v0.1.0      # the version the setup window shows
cmake --build build --target drakengard2 -- -j8
tools/package_win.sh v0.1.0                          # -> dist/dod2-recomp-v0.1.0-win64.zip
```

The package is `drakengard2.exe`, the FFmpeg DLLs it loads, the Visual C++
runtime, `settings.ini`, the player's guide and the licences. It holds no
game data; the executable is the recompiled game with whatever VU recordings
the build was configured with, so make them first (above). Unzipped anywhere,
`drakengard2.exe` opens the setup. Tried once, with a build that has
clang-cl's VU blocks in it: a package of 62 MB, from whose folder
`drakengard2.exe --install` took the game from a folder of the disc's
files and the game then started to its title.

There is no script for a Mac package yet. What one has to see to, from the
arm64 session's run of the game in a bundle: `settings.ini` is not put in
the Application Support folder the game runs from, so it starts with the
runtime's defaults (a 4:3 window of 960 by 720) and not the 16:9, card
and 3x this file ships; the executable links Homebrew's FFmpeg by absolute
path (five libav and libsw dylibs), which the package has to carry; and
the runtime leaves `imgui.ini` and empty `mc0`, `mc1` folders beside
`game/`.

## Runtime fork

`PS2Recomp/` tracks `main` of our fork, the one dod-recomp uses. Inside the
submodule, `origin` is the fork and `upstream` is `ran-j/PS2Recomp`; `main`
is upstream's `main` with our fixes rebased on top. Runtime bugs get fixed
there, never patched around in this repo, and a fix made for one game has to
leave the other's test runs as they were.

The commits made for this game (see the status log: boot path, libpad2,
the MPEG callback, VF0 on a thread the game starts, the flat layer for a
HUD, the scheduler's visit for events, the VU blocks by clang-cl in an
MSVC build) are on the fork's
`main`, and the submodule follows it. Each was run against Drakengard by
dod-recomp's own session before it went there. The fix for a movie's
ADPCM sound reached `main` from the Xenosaga session, which needed the
same; the test made here went with it. Since then `main` has also taken
the Xenosaga session's commits (overlays and names kept as guest code in
the recompiler, a disc image, calls between the IOP and the EE, VCALLMSR
and more) and dod-recomp's Windows session's cut of compiled VU pairs for
MSVC, after each of the three games had been run on the candidate; for
this game that regenerate changes one file. The fork's suite passes 528
tests on x64. The fork has one branch, `main`, and all work on it goes there; its
`dod2-pin-*` tags only hold the commits that earlier states of this
repository pin, where a rebase left them off `main`.

```sh
cd PS2Recomp
git remote add upstream https://github.com/ran-j/PS2Recomp.git   # once per clone
git fetch upstream && git rebase upstream/main                   # pick up upstream
git push --force-with-lease origin main
cd .. && git add PS2Recomp && git commit -m "Bump runtime"
```

## What the two games share

Both are cavia's engine, linked against the same SDK (the library idents in
both ELFs say 2.8), and a good deal of what was worked out for Drakengard
has a twin here at another address.

| | Drakengard (`SLUS_207.32`) | Drakengard 2 (`SLUS_213.73`) |
|---|---|---|
| `.text` | 2.0 MB at `0x120000` | 3.1 MB at `0x100000` |
| Functions / labels (Ghidra) | 6,923 / 32,180 | 9,257 / 42,618 |
| Class names | in the names of `.gnu.linkonce` sections | RTTI strings only |
| Pad | libpad (`padman.irx`) | libpad2, libvib and libdbc (`dbcman.irx`, `ds2o.irx`) |
| Disc | `IMAGE`, `FACE`, `MOVIE0/1`, `SNDIMG`, `VOICE` `.BIN` | `D_IMAGE`, `D_MOVIE`, `D_BGM`, `D_VOICE` `.BIN` |

`tools/match_functions.py <other ELF> <its functions.csv>` finds the
functions of one ELF in the other: two match when their instructions are
equal once everything the linker fills in is masked. Against Drakengard it
finds 1,103 of its 6,923 functions here (the SDK's, and the parts of the
engine that were not touched), which is how the SDK routines Drakengard
binds by hand were found for `config/drakengard2.toml`:

```sh
tools/match_functions.py ../dod-recomp/game/SLUS_207.32 ../dod-recomp/work/functions.csv          # -> work/matches.csv
tools/match_functions.py ../dod-recomp/game/SLUS_207.32 ../dod-recomp/work/functions.csv 2FCFD0   # one address
```

## Function map pipeline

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

## Status log

- **2026-10-11: set up, and into the first mission.** The function map
  came from a headless Ghidra run (86 s of analysis: 9,257 functions,
  42,618 labels), `ps2_analyzer` named 263 SDK functions the runtime has
  handlers for, and the recompiler turned the ELF into 53,783 files with no
  instruction left unhandled. The six SDK routines Drakengard binds by hand
  (`sceCdSearchFile`, the two `sceSifFree...` and three libmpeg accessors)
  were found here by matching them against this ELF. Built as it was, the
  game loaded its eleven IOP modules and stopped. What it took from there,
  each a commit in the runtime fork:
  - *The boot path.* The game compares `argv[0]` with `"cdrom0:"` to tell
    a disc from a development host, and the runtime's `SetupThread` never
    filled the block the kernel leaves a program's arguments in. With
    `argc` 0 the game went for `host0:` files and stopped in `sceGetstat`,
    which the runtime does not have. `argv[0]` is now
    `cdrom0:\SLUS_213.73;1`, as on a console.
  - *The pad.* Drakengard reads its controllers with libpad, which the
    runtime answers; this game uses libpad2 (with libdbc, libvib and
    `dbcman.irx`), which it did not. The game needs little of it: a socket
    per controller, its state, and `scePad2Read`, whose 16 bytes it copies
    behind `{ 0, 0x79 }` to carry on as a libpad game. Those calls are
    handlers in the runtime now, on the same pad state as libpad's, so the
    keyboard, a gamepad and pad scripts all work. `ps2_analyzer` already
    knew their signatures; nothing is bound by address.
  - *The opening movie.* The main thread waited for ever in
    `sceMpegGetPicture`. The library, out of bitstream, calls the
    program's "no data" callback, and this game reads its stream and
    demultiplexes it only from there; the runtime waited for another
    thread to do it. It calls the callback now, and inside it the stream
    callbacks run before the demultiplexer returns, which the game's read
    loop depends on.
  - *A black column every 64 pixels, and bars over every 3D scene.* The
    game copies its frame to the display buffer in ten strips, each drawn
    from `x` to `x + 63.5` with texels from `+0.5`: the way to sample
    texel centres on a GS. Both sprite rasterisers dropped the sixteenths,
    so a strip was 63 pixels wide. Found with `PS2X_GS_PROBE`, which showed
    the pixel right in the frame and never drawn in the display buffer,
    and `DRAKENGARD2_GSLOG`, which showed the copy to be 3 x 10 sprites.
    The same rule fixed the 3D scenes: their glow halves the picture again
    and again in strips 15.75 pixels wide, which lost a column in sixteen
    each time. This is the engine of Drakengard doing what it does there,
    and dod-recomp has since made its own fix to the same code, one that
    also keeps the picture sharp when the two fields are shown as a whole
    frame (the half-line offset of the copy's second pass). Its rule
    replaced this one, on the fork's `main`, once the two sessions had
    settled the last case, the copy's third pass, which this game has and
    Drakengard does not: it is sent from row -0.5, which the GS reads as
    4095.5, and must draw nothing.
  - *The scenery.* Walls and floors were missing from every 3D scene: one
    flat tone, with the characters, doors, torches and effects drawn right
    in front of it. `PS2X_GS_PROBE` on a wall pixel reported no primitive,
    and `PS2X_VU1_TRACE` showed why: the VU1 routine that draws those
    models sent every vertex to one point, having read a matrix of zeros.
    `PS2X_VIF1_TRACE`, a memory dump and `PS2X_WATCH` led back from there:
    the packet with that matrix is built by `FUN_002b3c90` from the
    camera's matrices and the model's own, and the model's own were zeros.
    They are made by `FUN_002e1308`, which starts from a unit matrix built
    out of VF0, the VU0 register that reads (0, 0, 0, 1) whatever is
    written to it. The game runs that routine on a thread it starts, and
    the runtime gave a started thread a context of zeros, VF0 included;
    only the main thread's context had the constant. Every context starts
    with it now.
  - *Sound.* The game was silent, and so was Drakengard: cavia's sound
    driver (`EZSOUND.IRX`, with `LIBSD.IRX` and `SDRDRV.IRX`) runs on the
    emulated IOP and programs the SPU2, and nothing stood behind those
    registers. dod-recomp's session put an SPU2 there and played what it
    mixes. Two things were this game's to do. Its libsdr was bound to
    stubs of the runtime's that play nothing: `sceSdRemote`,
    `sceSdRemoteInit` and `sceSdTransToIOP` are the game's own code now
    (`sdk_exclude`), and reach `SDRDRV.IRX`. And its movies carry SPU
    ADPCM where Drakengard's carry PCM: the game registers its sound
    callback as stream type 3, which the MPEG stub did not know (it had
    PCM as 1 and ADPCM as 2, the library has 2 and 3), so a movie's sound
    was dropped. With both, the opening movie's sound in
    `PS2X_AUDIO_DUMP` is the track on the disc: correlation 0.99 on both
    channels over 49 s against the ADPCM decoded from `D_MOVIE.BIN`,
    drifting by 52 parts in a million, which is the pitch register's
    rounding of 44100/48000. Logos have their jingles, menus their
    blips, the first scene its voices and the tutorial its music. Sound
    also changed the boot: a fourth logo, cavia's, shows at 14 s that
    never appeared before, and everything after it is 4 s later.

  The game now boots through the loading screen, the Ubisoft, Square Enix
  and Project Dragonsphere logos, the opening movie with its subtitles and
  the title screen; NEW GAME takes the settings and difficulty prompts,
  shows "CHAPTER 1 Premonition", plays the first scene with its dialogue,
  and the tutorial of Verse 1 plays with the pad: Nowe runs, swings (the
  combos name themselves), sparks and sword trails draw, the target
  marker, the radar and the bars are there. The pause menu, the mission
  screen and the options screen work as well.
- **Speed**, unpaced on a 32-core desktop. The microcode of the tutorial
  is recorded and compiled (21 VU1 routines from 13 code images, 527 VU0
  blocks, recorded again once the scenery was drawn; all VU0 pairs run
  native), its frames equal pixel for pixel to the interpreted run's.
  - *Without rasterising* (frames drawn only around the ones saved) the
    logos and menus run at 13-19x, the first scene at 1.8x and the
    tutorial at 1.3x. The EE thread is busy all the time there: about a
    third of it is VU0 (140-170 thousand instruction pairs a frame), the
    rest the game's own code in a long tail. Most of that third is one
    thing on Windows: a compiled block runs each pair through lambdas that
    clang and GCC are told to inline, which folds the pair's constant
    instruction words into its own code, and MSVC is told nothing, so
    every pair of every block calls the same four bodies and they read the
    words as they run (23% of the EE thread). Telling MSVC as well
    (`[[msvc::forceinline]]`, which it accepts there) does not build: it
    inlines the whole executor into each of 2,100 pairs before it folds
    anything, 9 GB and no end for one generated file, with or without
    whole-program optimisation. dod-recomp's Windows session did it
    another way, one small function per distinct pair of words with its
    bookkeeping folded and the general executors called from it: the game
    thread uses 8-17% less CPU for the same thirty seconds of the
    tutorial, frames unchanged, and a full build takes 26-33 minutes
    where it took 48.
  - *The job thread.* One of the threads the game starts runs jobs
    posted to it and, with no job, reads its table again and again:
    seven instructions at `0x2D3230`, whenever nothing else has work,
    which is while the main thread waits for the vertical blank.
    Every turn was charged 32 cycles and cost the host about as long as
    real work: 8% of the EE thread in the tutorial, most of it on a menu.
    A hook in `src/overrides.cpp` lets that wait pass 4,096 cycles at a
    time. Frames are the same pixel for pixel; menus went from 6-9x to
    13-19x and the tutorial from 1.1-1.2x to 1.3x.
    `DRAKENGARD2_SPIN=1` runs the loop as the game has it.
  - *Movies.* The movie player waits for its clock (the EE's second
    timer, which the game has count the lines of the picture) the same
    way, going round a loop at `0x19C9EC` that feeds the decoder and reads
    the count until 375 lines have gone by: a million turns in a second of
    a movie, each about a microsecond of the host's time, nearly all of it
    the runtime's (two guest calls a turn, and the loop comes out of the
    recompiler in two pieces that go back to the scheduler between them,
    which took a lock and the heap at each visit: `tools/sample_threads.py
    --stacks` showed whose they were). The EE thread was busy all through
    a movie, and the opening movie ran at 0.8-1.0x unpaced, so at its own
    pace it could not keep up. A second hook reads the count for that loop
    and lets the time pass first, 512 cycles at a go, until the count is
    there or something else is due. The first 56 seconds from boot (the
    logos and the opening movie) give the same pictures and the same
    sound, to the byte (`PS2X_AUDIO_DUMP`); the opening movie runs at 7-9x
    unpaced, and the first 50 seconds from boot take 6 seconds of the
    host's time where they took 22.
    `DRAKENGARD2_SPIN=1` turns this off as well.
  - *Fights.* The game skins every character with VU0: for each one
    `FUN_001b4e50` goes round its parts, sends them to VU0's memory by
    VIF0 and calls the microprogram at 0 over and over (`FUN_001aea74`,
    `FUN_001af040`), 35 million instruction pairs in a second of the
    royal duel and more with two dozen knights. In that duel 70% of the
    game thread was `executeVU0Microprogram`, all of it in blocks already
    compiled (99.8% of pairs), and the fight ran at 0.7-0.8x unpaced with
    nothing drawn: too slow to play. Two things were wrong with it, both
    Windows':
    - MSVC's blocks call the general executors for every pair (see
      *Without rasterising* above; `VU1Interpreter::execUpper` alone was
      15% of the thread). The fork's build now has clang-cl compile the
      blocks when it is installed, as clang does on a Mac, and links
      them with MSVC's code: 0.82-0.88 s of the game thread for an
      emulated second where it was 1.23-1.38.
    - A tenth of the thread went on copying each DMA chain into a
      buffer made for it; the Xenosaga session's changes to the fork
      (a kept buffer, a GIF packet straight to the GS) took that to
      0.65-0.67.
    The duel now runs at 1.4-1.5x unpaced with nothing drawn and at 1.0x
    with every frame drawn in software. Fourteen frames of it and the
    bot's position and health at the end are the same with either
    compiler's blocks.
  - *Scenes nobody recorded.* A scene whose VU1 programs no recording
    holds runs them on the interpreter: the fight with the knights after
    the royal duel ran at half speed and the flight of Verse 3 at a fifth
    until they were recorded, and the sound broke up with them. The
    executable has every VU1 program as a DMA packet that uploads it (41
    of them, one program twice: 34 behind ref tags, 7 inline), and
    every pair in micro memory in the scenes played so far comes from
    one of them. The fork's `tools/find_vu_programs.py` writes the 31
    that no recording holds for the build to compile, entered where the
    recorded ones of their kind are (24 at 0x1000, 5 at 0) or at the
    branches of their jump table (2), and adds 8 jump table entries no
    run took: 58 routines where there were 25. Checked by putting each
    found program into program starts captured from the knights' fight
    (`PS2_VU_CAPTURE_DIR`) and replaying them compiled and interpreted
    in the fork's tests: 500 starts, none differ. The regression sets
    and the knights' fight draw the same frames as before and take the
    same time. Whether a later chapter enters one of them somewhere else
    is not known until it is played; such an entry runs on the
    interpreter as before, and VU0's blocks are still only recorded.
  - *With every frame rasterised* the tutorial runs at 0.6-1.2x depending
    on the view, and at its own pace it holds 1.0x only some of the time
    (0.74-1.24x over five-second windows). `PS2X_GS_STATS=2` counts about
    nine screens of pixels a frame. A quarter of the rasterisers' time
    goes to the scenery's triangles at 47 ns a pixel, twice what a
    texture with a decoded copy costs: the game uploads its 4- and 8-bit
    textures as 32-bit images (a 256x256 4-bit texture as 128x64 CT32),
    and the rasteriser knows a texture's copy by the format it was
    uploaded in, so these are sampled from VRAM pixel by pixel. That is
    for the fork.
  - *The graphics card* (`renderer = gpu`, the fork's renderer made for
    Drakengard) is the one to use, and the default in `settings.ini`. It
    took three repairs to get there, all in the fork, all found with this
    game. While text is up over a dimmed scene (the first scene, its
    dialogue, a tutorial prompt) the game moves green into alpha: it sets
    page 0x136 as a 16-bit frame, reads its own 32-bit frame as a 16-bit
    texture, and copies forty columns 8 wide and 960 tall, the low half of
    every pixel into the high half; then it halves the frame and adds 0x40
    times that alpha back. The card left 16-bit frames to the software
    path, 30 read-backs a frame; it does the shuffle itself now. The
    chapter card, six seconds while the game loads the first scene, took
    88 s: the font is a glyph at a time in a texture named 1024 by 1024,
    and every letter decoded a million texels; a texture is decoded where
    it is reached now. And that change had every wrapped primitive decode
    a texture the card already held whole, twenty times the decodes, which
    was fixed the same day. With all three, every frame drawn, unpaced, on
    the 32-thread desktop: the chapter card 8x, the first scene 1.9x, the
    tutorial 1.6x at the game's own resolution, and 1.3-1.5x at three
    times it; software at the game's own does 0.6-1.2x. On an M1 Pro the
    card does the tutorial at 1.7-2.5x. Its picture differs from
    software's by a few hundred pixels a frame, along edges. A fourth
    repair came later, found on the Mac: the white trail of the sword's
    swing was missing on the card (120 s of `mission1_play.pad`), its
    palette taken from VRAM where it was stale; the fork's 97ac721 takes
    a palette's place from its own texels, and the card draws the trail
    as software does. And a fifth, found here: the picture the card
    hands the window was read before the card had finished drawing it.
    The renderer's thread drew into a texture, flushed, and said it was
    ready; the window's thread, in its own context, read the texture at
    once and on an idle Windows machine always got what it held before,
    the picture of two presentations earlier (on a busy machine it read
    later and got the right one). In play that is a picture shown late;
    in a test run the card's saved frame was a game frame behind
    software's, or level with it, by the machine's load. The fork's
    25ae348 has the window wait on a fence the renderer leaves with the
    picture: with it the card's frames are the same in quiet runs and
    under 32 busy processes, they differ from software's at the same
    moment by 0.4-0.8 levels a channel where a frame behind differed by
    3 to 17, and the duel on the card at three times the resolution
    runs as fast as before (1.70-1.73x against 1.67-1.76x).
  - *The same pixels on both machines.* Software frames from the arm64
    Mac build and from this x64 MSVC build are identical since the fork's
    d604d60, which stops Clang and GCC making one fused operation of a
    product and a sum: eleven frames of `to_mission1.pad` to 94 s
    (`PS2X_FRAME_DUMP_EVERY=3`) have the same SHA-256 on both. A
    software reference frame taken on one serves the other, on the same
    fork commit.
- **A wider picture.** `aspect = 16:9` (or 16:10, 21:9) with `widescreen
  = on`, as `settings.ini` comes, shows more of a scene to the sides
  instead of stretching the 4:3 picture.
  - *The camera.* A scene's camera is a block of numbers (`0x4CF400`)
    that `FUN_002a10a4` turns into a projection (through
    `sceVu0ViewScreenMatrix`, `0x382BE8` here), an angle of view across
    and the planes the scene is culled by. One of the numbers is the
    width of the screen, 1.3333 for a height of 1; the override makes it
    the wider picture's before the game reads it, and everything follows.
    The number is changed, and not what `FUN_002a10a4` builds from it,
    because two more routines read it for themselves (`FUN_0028f0e0`,
    `FUN_0028f348`). What is drawn goes through a second block, the view
    (`0x560E80`), which keeps the picture's width and height in pixels,
    640 and 480, and `FUN_002d2b3c` works its angle across out from them;
    the width goes on to the camera things are drawn with (`0x532080`),
    which decides by it what is in view at all. So that width is changed
    the same way, to 853.3 for 16:9. A first version corrected only the
    angle: the tutorial's rooms were whole, but walls were missing at the
    sides of the first scene's hall at 21:9 (taken then, wrongly, for
    rooms built no wider than a 4:3 picture needs) and the royal duel's
    arena lost squares of its ground at both sides. With `widescreen =
    off`, or a 4:3 picture, nothing of the game's is touched, and frames
    are the same to the pixel as before any of this.
  - *What stays 4:3.* The movies, the menus, the title and the chapter
    cards are drawn for 4:3 and shown 4:3, with bars at the sides. A
    scene is on while `FUN_002d2b3c` is being called, which the game does
    for every frame it draws one in, speech and the tutorial's prompts
    included (the camera rests then, and going by the camera had the
    picture drop to 4:3 under every prompt). Twelve vertical blanks
    without a call and the picture is 4:3 again.
  - *The HUD.* What is drawn flat over a scene would be stretched with
    it. `hud = fit` has the runtime draw it narrower by as much
    (`ps2x::setFlatLayer`): the gauges, the map, the weapon's emblem and
    a speaker's portrait keep to their corners, and text closes up about
    the middle. The map and the emblem hang a few pixels over the frame's
    edge, so the corners' boxes reach past it. The game draws the buttons
    it sets in its lines of text ("Press L2 to reset the camera") before
    any of the text, and they were left where they were when the line
    closed up; the fork's flat layer has a rule for that now
    (`FlatLayer::pictures`).
  - *Checked* at 16:9 and 21:9, on the card and in software: the first
    scene, the tutorial, and (16:9, the card) the scene and the fight of
    the royal duel that follow it; and in the window with `settings.ini`
    as it comes. The results, equipment, save and load screens and GAME
    OVER are shown 4:3. Also at 16:9 on the card, from the save after
    Verse 2: the fight with two dozen knights that ends that verse (the
    ground is whole to the picture's edges, and the gauge over each
    soldier stays over him), the scene on the dragon's back and the
    first minute and a half of the flight in Verse 3 (the mountains
    reach the picture's edges, the sight is round and on the dragon, the
    rings and gauges on two enemies are on them, the map and the gauges
    keep their corners). Not checked: later chapters, and changing the
    lines in the F2 menu while a scene is up.
- **Button prompts.** The pictures of buttons the game shows follow the
  device in use (`src/prompts.cpp`; `[input] prompts`,
  `DRAKENGARD2_PROMPTS`, and a line in the F2 menu): the game's own for a
  PlayStation pad, A B X Y, LB, RB, LT, RT, LS and RS for an Xbox pad, the
  bound keys and mouse buttons for the keyboard and mouse, changing as the
  device does. It is dod-recomp's file, and its README has how it works:
  the icons are finished GS uploads of sixteen colours in the interface
  pack, uploaded again each time they are drawn, so pixels and a palette
  written over the copy in memory show on the next frame; they are found
  by a hash of the game's own pixels, which are kept to put back, and
  what is put there is drawn by the file. This game has the same pack:
  circle, triangle, square, cross, START, the directional buttons and
  their four red marks are Drakengard's to the pixel (the same hashes),
  SELECT is drawn anew, and L1, L2, R1, R2, L3 and R3 are added (48x30:
  a bar over columns 1 to 44, a stick with its name over 0 to 36).
  Checked from a copy of memory taken in the tutorial with each kind
  asked for (all seventeen uploads rewritten; with `xbox` the directions
  and their marks stay the game's) and in its frames ("Continue" with a
  green A, with the space bar); with nothing asked for a test run's
  frames are the same to the pixel as before.
- **Known issues.**
  - With button prompts for an Xbox pad or the keyboard, the few lines
    that name a button in words are as the game has them: "Press the
    START button to skip." (four forms of it) and the tutorial's two
    about the analog sticks. The strings are in packs like Drakengard's
    (`KPS_2004/02/04A`, nineteen of them in memory in the tutorial) but
    with other codes between the words (0x12, 0x17, 0x18 where that
    game has 0x14 and 0x15), and dod-recomp's rewriting of them has not
    been brought over.
  - With the wider picture, a scene that the game holds still as it ends
    (the moment of a defeat, before GAME OVER) is shown 4:3 for a second
    or two, squeezed: its view is no longer being set up, which is how
    the override tells a scene from a menu.
  - With `renderer = software` the 3D scenes run at about real time and
    no faster (see Speed). The card has been checked against software up
    to the tutorial only.
  - `tools/kicks_report.py` is still written for Drakengard's packets and
    misreads this game's.
  - A frame saved in the first seconds (the loading screen at 3.9 s, a
    logo at 7.9 s) is now and then the other field of the picture (447
    rows for 448). Later frames are the same on every run up to about
    100 s; past that, two runs of one build can differ in what the game
    does.
  - The opening movie plays below real time (0.6-1.2x unpaced). The game
    reads its stream and demultiplexes as fast as the drive delivers,
    several thousand `sceMpegDemuxPss` calls in the first three seconds:
    the runtime takes every byte at once where the game's own video
    buffer would have filled and stopped it.
  - Sound has been measured, not heard: the movie's against the disc,
    the rest only as being there (loudness second by second in a dump).
    Whether voices and music are right in pitch, balance and timing wants
    ears.
  - Two test runs in a row ended in an exception, one of them "bad
    allocation", while other builds were using the machine; neither has
    happened again in the same runs since.
  - Saving and loading work as far as they have been tried: the bot
    (see Testing) saves after Chapter 1, Verse 1 and the card then holds
    `BASLUS-21373` with its three files and its icon; LOAD GAME shows the
    save (chapter, level, money, play time, the portrait) and loads it
    into the next verse. One save, one load, of the first file only.
  - `DRAKENGARD2_THREADDUMP` together with `PS2X_SKIP_DRAW_UNTIL` ended a
    run early once; without the latter it works.

## Settings

`settings.ini`, in the directory the game is started from, is read when it
starts:

```ini
[display]
aspect = 16:9        ; 4:3, 16:10, 21:9; or native
widescreen = on      ; wider than 4:3 shows more of the scene; off stretches the 4:3 picture
hud = fit            ; with the wider scene: gauges and text the shape they were made; or stretch
fov = 100            ; field of view, percent of the game's own (50 to 200)
fields = whole       ; or double
renderer = gpu       ; or software
resolution = 3       ; 1 is the game's own; 2 to 8 that many times as large (6 for 4K on a strong card)
window = 1280x720
fullscreen = off     ; borderless, exclusive; F11 switches while the game runs
filter = linear      ; or nearest
```

Each has an environment variable that wins over the file (`PS2X_ASPECT`,
`PS2X_GS_FIELDS`, `PS2X_GS_SCALE`, `PS2X_WINDOW`, `PS2X_FULLSCREEN`,
`PS2X_FILTER`, `PS2X_GS_RENDERER`; `PS2X_SETTINGS` names another file), and
F2 opens the runtime's settings menu over the picture. These are the runtime's,
for any game; see dod-recomp's README for what each does. `widescreen`,
`hud` and `fov` are this game's (`DRAKENGARD2_WIDESCREEN`, which also takes
a ratio, `DRAKENGARD2_HUD` and `DRAKENGARD2_FOV`; A wider picture in the
status log has how they work), and the menu has a line for each. The
file's `[input]` has the keys
bound to each button, the mouse, and `prompts` (auto, playstation, xbox,
keyboard; `DRAKENGARD2_PROMPTS`), which is this game's as well; `[audio]`
has the volume. Test runs (`tools/run_test.sh`) do
not read the file, so they are 4:3 unless told: `SETTINGS=settings.ini` to
try it in one, or `DRAKENGARD2_WIDESCREEN=16:9`.

## Testing

Test runs are timed on the **emulated clock** (seconds since boot, counted in
vblanks), so they give the same result at any host speed, and they run unpaced:

```sh
PAD=tools/scripts/to_mission1.pad tools/run_test.sh 90 PS2X_FRAME_DUMP_EVERY=3
tools/contact_sheet.py            # work/frames/*.png -> work/sheet.png
```

`run_test.sh <exit-at>` returns when the game exits by itself and prints the
emulated-vs-wall speed. The emulation stops at a tick whose frame is to be
saved until it has been, so a dump is the same picture on every run. Knobs
(all in the runtime fork):

| Variable | Effect |
|---|---|
| `PS2X_PAD_SCRIPT="left@3,cross@3.5"` | tap buttons at emulated times (`PAD=file` reads a `.pad` script) |
| `PS2X_FRAME_DUMP_EVERY=<s>`, `PS2X_FRAME_DUMP_AT=<t1,t2>` | save presented frames to `work/frames/` |
| `PS2X_EXIT_AT=<s>` | save a last frame and exit (set by `run_test.sh`) |
| `PS2X_TURBO=1` | no real-time pacing (set by `run_test.sh`) |
| `PS2X_DRAW_NEAR_DUMPS=1` | only rasterise around saved frames (`FAST=0` turns it off) |
| `PS2X_SKIP_DRAW_UNTIL=<s>` | no rasterising at all before that time |
| `PS2X_GS_REFERENCE=1` | the original per-pixel rasteriser, for A/B comparison of frames |
| `PS2X_GS_THREAD=0`, `PS2X_GS_THREADS=<n>`, `PS2X_VU_THREAD=0` | GS worker off; raster pool size (1 = draw on the GS thread); VU1 worker off |
| `PS2X_GS_STATS=1` | GS thread load, batches and waits, uploads skipped, texture lookups |
| `PS2X_PERF_LOG=<s>` | print emulated-vs-wall speed every so often |
| `PS2X_MC_ROOT=<dir>` | keep the memory card there instead of `game/mc0` (set by `run_test.sh`) |
| `PS2X_AUDIO_DUMP=<file.wav>` | write everything the SPU2 mixed (an unpaced run plays nothing, the dump has it all) |
| `PS2X_AUDIO_STATS=1` | how the sound device kept up: seconds made, times it ran dry or skipped ahead |

Timeline with `to_mission1.pad`: 2 s loading screen, 6 s Ubisoft, 10 s
Square Enix, 14 s cavia, 18 s Project Dragonsphere, 22 s the opening movie
(Start at 26 s skips it), 30 s title, 34 s main menu, 37-51 s the settings
and difficulty prompts, 60 s the chapter card, 66 s the first scene, 76 s
its dialogue, 84 s the tutorial of Chapter 1, Verse 1. `new_game.pad` is
its first 51 seconds. `mission1_play.pad` carries on to 154 s: Cross for
the tutorial's prompts, the left stick held forward with a turn now and
then, and Square twice a second. With no script the opening movie plays
from 22 s.

A test run has its own memory card, `work/mc_test`, empty unless `MC=<dir>`
names one to start from (it is copied); the player's card, `game/mc0`, is
never touched. Sticks in a pad script are `lup`, `ldown`, `lleft`, `lright`
and `rup`...

On Windows keep the game's window on screen during a test run: minimised, the
window library stops presenting, and frame dumps and `PS2X_EXIT_AT` wait with
it.

### The bot, and a save to start from

`DRAKENGARD2_BOT=1` has `src/bot.cpp` play wherever a scene is being drawn
(its first comment says how, and what it knows of the game). With
`bot_start.pad` for the menus before the first scene it plays Chapter 1,
Verse 1 through: the training course, the fight with the knight, the
lesson on spheres; the verse ends at 506 emulated seconds, on arm64 as on
x64. `DRAKENGARD2_BOT_THEN` gives it the buttons for the screens after a
scene has ended, a list for each ending, in seconds from then. This run goes
on through the results and the equipment menu and saves to the first file:

```sh
PAD=tools/scripts/bot_start.pad tools/run_test.sh 545 DRAKENGARD2_BOT=1 \
    "DRAKENGARD2_BOT_THEN=cross@99;cross@1,cross@3.5,cross@5.5,triangle@10,cross@16,up@19.5,cross@20.5"
cp -R work/mc_test work/saves/c1v1_done
```

(The first list is for the load between the first scene and the mission,
which needs nothing. After the mission: Cross for the results' Confirm
and Exit and for "The Knights of the Seal have restocked your items",
Triangle to leave the equipment menu, Cross on Data 1, Up to Yes, where
"Do you want to save?" opens on No, and Cross.) From then on a run can
begin at the next verse, 48 seconds after boot:

```sh
MC=work/saves/c1v1_done PAD=tools/scripts/load_game.pad tools/run_test.sh 150 DRAKENGARD2_BOT=1
```

That is the royal duel against General Gismor, which the bot does not
win: it is a fighter of the plainest kind, and loses its health there in a
minute. `DRAKENGARD2_BOT_HEALTH=1` gets it past such a fight: the player's
health (the integer at +0x2F0 of the player, which the gauge is made from)
is put back every frame to the most it has been in the scene. With it the
bot wins the duel in 200 seconds and the fight with the knights after it,
the verse ends at 502 s, two scenes of the story follow, and the same
buttons as before answer the save's questions:

```sh
MC=work/saves/c1v1_done PAD=tools/scripts/load_game.pad tools/run_test.sh 600 DRAKENGARD2_BOT=1 \
    DRAKENGARD2_BOT_HEALTH=1 "DRAKENGARD2_BOT_THEN=cross@99;cross@1,cross@3.5,cross@5.5,triangle@10,cross@16,up@19.5,cross@20.5"
cp -R work/mc_test work/saves/c1v2_done
```

A run from that card (`MC=work/saves/c1v2_done`, `load_game.pad`) opens
on the movie before Verse 3 (55 s to 125 s), then the scene on the
dragon's back, whose speech the bot skips, and the flight: from 135 s
with the bot, from 215 s without. The bot does not fly: it takes a
mission in the air for a scene of the story, and its Start opens the
pause menu there.

## Debugging

- `tools/play.sh` runs the game normally; `tools/capture_window.sh out.png`
  screenshots just the game window (`powershell -File tools/capture_window.ps1 out.png`
  on Windows).
- `tools/profile.sh [secs]` (macOS) samples the running game and prints self
  time per symbol; `tools/profile_threads.py <report>` breaks the same report
  down per thread. `tools/sample_threads.py --secs 12 --pdb-dir build-prof`
  is the Windows sampler; it needs a second build tree with debug info
  (`"-DCMAKE_CXX_FLAGS=-DWIN32 -D_WINDOWS -EHsc -Zi"
  "-DCMAKE_EXE_LINKER_FLAGS=-machine:x64 -DEBUG"`, with dashes: Git Bash
  turns `/DWIN32` into a path), run with `BIN=build-prof/drakengard2`.
  `-DEBUG` at the link alone is enough for the names of functions. With
  `--stacks 16` it also walks the game thread's stack at every sample
  (`--stack-thread` for another) and adds what each function costs with
  all it calls, and the commonest chains of callers: that is how to tell
  whose a lock or an allocation is. `--pid` picks the process when two
  copies of the game are running.
- `tools/compare_frames.py <dir-a> <dir-b>` compares the frame dumps of two
  test runs.
- `tools/guest_disasm.py <start> <end>` prints guest instructions for an
  address range (from the comments in `recompiled/`).
- `tools/find_refs.py <address>...` lists the code that builds an address
  with `lui`/`addiu` (who uses this string, table or global);
  `tools/find_calls.py <address>...` lists the `jal`/`j` to a function.
- Graphics, all on the emulated clock and all in the runtime:
  `PS2X_GIF_TRACE`, `PS2X_VU1_TRACE` (with `tools/kicks_report.py` and
  `tools/vu_disasm.py`), `PS2X_GS_PROBE=<x>,<y>[:<s>[:<count>]]` (what is
  drawn at one pixel), `PS2_VU_EXECUTION=interpreter`; dod-recomp's README
  describes each.
- `PS2X_DEBUG_PANEL=0` starts with the runtime debugger hidden (F1 toggles).
- `PS2X_WATCH=<hex address>[:bytes[:reports[:hex value]]]` reports guest
  stores into a range with the pc that made them.
- `PS2X_CALL_HISTORY=1` keeps the last few thousand calls, jumps and returns
  and prints the last 400 when the guest ends up at an address that is not
  code.
- `DRAKENGARD2_SPIN=1` turns off the two hooks that change how the game
  runs, the job thread's wait and the movie player's (see Speed in the
  status log).
- In `src/overrides.cpp`, all off unless set:
  - `DRAKENGARD2_TRACE=1` logs calls to a table of SDK routines (CD, SIF
    RPC, MPEG, memory card, DMA) with their arguments and results;
    `DRAKENGARD2_TRACE_FROM=<secs>` keeps it silent until then and
    `DRAKENGARD2_TRACE_AFTER=<secs>` resets the per-function caps once.
    `DRAKENGARD2_DMADUMP_AFTER=<secs>` prints the next 24 DMA chains sent.
  - `DRAKENGARD2_THREADDUMP=<s>`: every five emulated seconds from then,
    the EE threads and what each waits on, the GS registers, draws by
    primitive type and the draws that cover most of the screen, and the IOP's
    counters. `DRAKENGARD2_PEEK=<addr>:<words>[,...]` adds words of guest
    memory to it, and `DRAKENGARD2_GSLOG=1` writes the GS events it read
    (a few frames of them, with gaps) to `work/gslog.txt`: every register
    with the value written, every transfer, every presentation. That is
    how to see which buffer a frame is drawn into and how it gets to the
    one that is shown.
  - `DRAKENGARD2_SCRIPT=<first>-<last>[,...]` logs calls to the functions
    that start in those address ranges (`DRAKENGARD2_SCRIPT_ALL=<n>` every
    call up to n lines, `DRAKENGARD2_SCRIPT_FROM=<s>` only from then).
  - `DRAKENGARD2_RAMDUMP=<s>[,<s>...]` writes the EE's memory to
    `work/ram_<s>.bin` at those times; `tools/ram_diff.py <first>-<last>
    <dump> <dump>... [--float]` lists the words that differ.
  - `DRAKENGARD2_VIEW_LOG=1` prints each different set of numbers the
    game hands to `sceVu0ViewScreenMatrix`, with who asked, and each change
    of the picture's shape between the wider one and 4:3.
  - `DRAKENGARD2_STRIPS=1` prints each different table of strips the game
    hands to its two strip helpers (`FUN_00101c10`, `FUN_00101ccc`): who
    asked, the texture, the blend, and the corners of the first and last
    strip in pixels and texels and as the words sent. The copy of a frame
    to the display buffer and the copy of a movie frame go through them.
- Rebuild with `-DPS2X_ENABLE_AGRESSIVE_LOGS=ON` for per-function tracing.
