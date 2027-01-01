<div align="center">

<img src=".github/project-header.svg" width="100%" alt="Drakengard 2 — Static Recompilation">

**A native port of the PlayStation 2 game Drakengard 2.**

[![Status: experimental](https://img.shields.io/badge/status-experimental-orange)](#status)
[![Latest version](https://img.shields.io/github/v/release/soyjxck/dod2-recomp?include_prereleases&sort=date&label=version&color=3875bf&labelColor=282C34)](https://github.com/soyjxck/dod2-recomp/releases)
[![Total release asset downloads](https://img.shields.io/github/downloads/soyjxck/dod2-recomp/total?label=downloads&color=2278c4&labelColor=282C34)](https://github.com/soyjxck/dod2-recomp/releases)
[![GitHub stars](https://img.shields.io/github/stars/soyjxck/dod2-recomp?style=flat&label=stars&color=e7ac3b&labelColor=282C34)](https://github.com/soyjxck/dod2-recomp/stargazers)
[![Open issues](https://img.shields.io/github/issues/soyjxck/dod2-recomp?label=issues&color=8658bb&labelColor=282C34)](https://github.com/soyjxck/dod2-recomp/issues)
[![source license MIT](https://img.shields.io/badge/source%20license-MIT-298168?labelColor=282C34)](LICENSE)
[![Last commit](https://img.shields.io/github/last-commit/soyjxck/dod2-recomp?label=last%20commit&labelColor=282C34)](https://github.com/soyjxck/dod2-recomp/commits/main)

![Windows x64](https://img.shields.io/badge/Windows-x64-0078D6)
![macOS arm64](https://img.shields.io/badge/macOS-arm64-000000?logo=apple&logoColor=white)

![OpenGL 3.3](https://img.shields.io/badge/OpenGL-3.3-5586A4?logo=opengl&logoColor=white)
![Direct3D 12](https://img.shields.io/badge/Direct3D-12-0078D6)
![Vulkan 1.3](https://img.shields.io/badge/Vulkan-1.3-AC162C?logo=vulkan&logoColor=white)

<!-- platform-downloads -->
<p align="center">
  <strong>Downloads</strong> &nbsp; <a href="https://github.com/soyjxck/dod2-recomp/releases/tag/v0.1.1-alpha">v0.1.1-alpha</a> &nbsp; · &nbsp; <a href="https://github.com/soyjxck/dod2-recomp/releases">All releases</a>
</p>

<p align="center">
  <a href="https://github.com/soyjxck/dod2-recomp/releases/download/v0.1.1-alpha/dod2-recomp-v0.1.1-alpha-win64.zip"><img src=".github/buttons/download.svg" height="42" alt="Download for Windows x64"></a>
</p>
<!-- /platform-downloads -->

<p align="center">
  <a href="https://ko-fi.com/soyjack"><img src=".github/buttons/kofi.svg" height="42" alt="Support on Ko-fi"></a>
  &nbsp;
  <a href="https://buymeacoffee.com/soyjack"><img src=".github/buttons/coffee.svg" height="42" alt="Buy Me a Coffee"></a>
</p>

[Installing](#installing) · [Playing guide](docs/PLAYING.md)

[Report an issue](https://github.com/soyjxck/dod2-recomp/issues) · [Build from source](#building) · [Technical notes](docs/TECHNICAL.md)

</div>

> [!WARNING]
> **Experimental and early.** This port is an alpha, at its first release.
> Only the first verses of Chapter 1 have been played through; the rest of
> the game is untested and may run slowly, draw wrongly, crash or hang.
> Expect faults and changes from one release to the next, and copy your
> saves (the `game\mc0` and `game\mc1` folders) before you update. What
> you find is welcome in the [issues](https://github.com/soyjxck/dod2-recomp/issues).

## Contents

- [About](#about)
- [Installing](#installing)
- [Building](#building)
- [Status](#status)
- [How it fits together](#how-it-fits-together)
- [Legal](#legal)
- [Credits](#credits)

## About

A native PC port of **Drakengard 2** (Drag-On Dragoon 2, PlayStation 2, US
release, `SLUS-21373`), made by static recompilation of the game's code with
[PS2Recomp](https://github.com/ran-j/PS2Recomp). Its sibling is
[Drakengard Recompiled](https://github.com/soyjxck/dod-recomp), the first
game, made the same way on the same runtime.

The game's MIPS code is translated to C++ ahead of time and built into a
normal executable. No PS2 emulator and no BIOS is needed to play, and the
game's code is not recompiled as it runs. The console around that code is not
there, though, and what stands in for it works as the high-level side of an
emulator does:

- **The system.** The PS2's kernel, its libraries and the sound processor's
  side are the runtime's own implementations: our fork of PS2Recomp's, the
  `PS2Recomp/` submodule.
- **The graphics.** The game still writes display lists for the PS2's
  graphics chip, the GS. They are drawn by the graphics card, through OpenGL
  or on Windows Direct3D 12 or Vulkan, at up to eight times the game's
  resolution, or by a software renderer that draws what the console drew.
- **The vector units.** The microcode the game runs on the PS2's two vector
  units is compiled ahead of time as well, from recordings of what it runs
  and from the programs found in its executable. What is not compiled goes
  through an interpreter.

What the port adds to the game:

- a setup that installs it from your own disc, and a launcher it opens on:
  Play, every setting, the keyboard's keys, and updates installed in place;
- a picture wider than 4:3 that shows more of the scene (16:9, 16:10, 21:9,
  32:9, or the shape of the window as it is), with the gauges, the map and
  the text kept in their shape;
- a field of view setting;
- whole frames where the console showed interlaced fields, at up to eight
  times the game's resolution;
- any controller, or keyboard and mouse with the mouse as the camera's stick;
- button prompts that follow the device in use;
- a settings menu in the game (F2);
- the launcher, the setup and that menu in English, Russian, Spanish and
  French, with more languages a text file away
  ([docs/TRANSLATING.md](docs/TRANSLATING.md));
- a setting that starts the game at its title screen, past the logos and
  the opening movie;
- the Japanese voices of the community's undub: the setup applies its patch
  to your disc's image itself and keeps both voice sets, and a setting
  chooses ([docs/PLAYING.md](docs/PLAYING.md#japanese-voices));
- cheats for those who want them, off until turned on: infinite health.

[docs/TECHNICAL.md](docs/TECHNICAL.md) has how each part works, and
[docs/HISTORY.md](docs/HISTORY.md) how it was found.

**None of the game's data is in this repository or in a release:** no
textures, models, sound, text or movies. You need your own copy of the
Drakengard 2 disc, and the setup takes the game from there. (The picture
behind the launcher is a frame of the opening movie, read from your installed
copy as it opens.) What a release does carry of the game is its program code,
as the translation described above; the repository carries not even that
(`recompiled/` is made from your disc when you build).

## Installing

What you need:

- A PC with Windows 10 or 11 (64-bit), a CPU with AVX2 (Intel Haswell / AMD
  Zen or newer) and a graphics card with OpenGL 3.3. About 3.5 GB of free
  disk space.
- Your Drakengard 2 disc, US release (`SLUS-21373`), as an `.iso` image made
  from it or as a folder holding the disc's files. Other regions are
  refused.

Windows:

1. Download `dod2-recomp-<version>-win64.zip` from the
   [releases](https://github.com/soyjxck/dod2-recomp/releases) and unzip it
   anywhere (not inside Program Files).
2. Run `drakengard2.exe`. SmartScreen may warn the first time, as the program
   is not signed: "More info", then "Run anyway".
3. In the setup that opens, add your disc (the `.iso`, or the folder) with
   Add File / Add Folder, or drop it onto the window, then Install. The
   game's files are copied into the `game` folder next to `drakengard2.exe`
   (a minute or two).
4. Play. From then on `drakengard2.exe` opens on its launcher.

macOS and Linux have no package yet: [build from source](#building).

RecompLauncher and Quiver Launcher can install, set up and update the port
as well: a release carries the `recomplauncher.json` they read, and
[docs/PLAYING.md](docs/PLAYING.md) says what they do with it.

[docs/PLAYING.md](docs/PLAYING.md) is the player's guide: the launcher, the
controls, the settings, where the saves are. A release ships it as its
README. [docs/TRANSLATING.md](docs/TRANSLATING.md) is for translators: how
to correct the Russian, the Spanish or the French of the launcher, the
setup and the settings menu, which are first versions, or to add a language.

## Building

You need your own disc for this too: the build translates its executable.
In short, on Windows from Git Bash (`source tools/msvc_env.sh` first) or on
macOS:

1. `git clone --recurse-submodules https://github.com/soyjxck/dod2-recomp.git`
2. `tools/extract_iso.sh "<your disc>.iso"` (Windows:
   `powershell -File tools/extract_iso.ps1 "<your disc>.iso"`): the disc's
   files into `game/`.
3. `tools/build_tools.sh`, `tools/identify_sdk.py`, `tools/recompile.sh`:
   the recompiler, then the game's code into `recompiled/`.
4. `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release` and
   `cmake --build build --target drakengard2`.
5. `tools/record_vu_programs.sh` and `tools/record_vu_blocks.sh`: the vector
   units' microcode recorded from a scripted run and compiled in. Without
   this step 3D scenes run several times slower.
6. `tools/play.sh`.

[docs/BUILDING.md](docs/BUILDING.md) has the requirements and each step in
full, [docs/DEBUGGING.md](docs/DEBUGGING.md) the test runs and the switches
that show what the game is doing, and [CONTRIBUTING.md](CONTRIBUTING.md) how
the repository and the runtime fork fit together.

## Status

Experimental and early: an alpha, not yet a port to play the whole game
on. The game boots, plays its movies with sound, saves and loads, and
the first verses of Chapter 1 have been played: on foot, the royal duel, the
fight with the knights, and the first flight on the dragon. What comes after
is untested.

| Platform | State |
|---|---|
| Windows x64 | What a release is built for: MSVC, the vector units' code with clang-cl. |
| macOS arm64 | The game builds from source and plays; the setup installs it from the disc image and the launcher starts it. No package yet. |
| Linux x64 | The runtime builds under GCC and Clang; the game itself is untested there. |

The port has achievements: a list of its own, rules on the game's memory, a
pop-up and a panel in the launcher. The entries whose kind of rule has been
seen to fire in the game are on, the story's verses and the weapons' levels
among them; the others wait for a run that tries them
([docs/ACHIEVEMENTS.md](docs/ACHIEVEMENTS.md)).

Known issues:

- Only the US release is accepted.
- Past the first verses of Chapter 1 nothing has been checked. A scene that
  runs vector-unit microcode no recording holds is slower until it is
  recorded ([docs/BUILDING.md](docs/BUILDING.md)).
- With the wider view on, movies, menus and screens of text stay 4:3; and a
  scene the game holds still as it ends (a defeat, before GAME OVER) is shown
  squeezed for a second or two.
- With button prompts for an Xbox or a Switch pad or the keyboard, the few
  lines that name a button in words ("Press the START button to skip.")
  stay as the game has them.
- The game runs at its own frame rate; there is no higher one.
- With the software renderer, 3D scenes run at about real time and no
  faster.

## How it fits together

```
your disc: SLUS_213.73 ──(ps2_recomp)──> recompiled/   the game's code as C++
src/                                                   what the port adds
PS2Recomp/ps2xRuntime                                  the console around the code
PS2Recomp/ps2xLauncher                                 the setup, the launcher, the program
                 └──────────────── all linked ────────────────────> drakengard2
```

The runtime is a submodule: [soyjxck/PS2Recomp](https://github.com/soyjxck/PS2Recomp),
our fork of [ran-j/PS2Recomp](https://github.com/ran-j/PS2Recomp), shared
with Drakengard Recompiled. Faults of the console's side are fixed there, and
so is everything the two games have in common: the setup and the launcher are
one library that each game describes itself to. `src/` holds only what is
Drakengard 2's own: the hooks into the game's code, its settings, and the
test tooling.

## Legal

This project is not affiliated with or endorsed by Square Enix or Sony
Interactive Entertainment. Drakengard is a trademark of Square Enix.

The code in this repository is under the [MIT licence](LICENSE). The runtime
it links, PS2Recomp, is under the GNU General Public License version 3, so a
built program as a whole is distributed under that licence; its sources are
this repository and the fork at the commit the submodule names. The game's
own code and data belong to their owners: none of it is in the repository,
and a release holds the game's code only in translated form, which the tools
here make again from your own disc. [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)
lists the other software a release contains.

## Credits

- [PS2Recomp](https://github.com/ran-j/PS2Recomp) by ran-j and its
  contributors: the recompiler and the runtime this is built on.
- [DQ8-Recompiled](https://github.com/Sinan-Karakaya/DQ8-Recompiled), whose
  fork of PS2Recomp the ahead-of-time compiler for VU1 programs and several
  recompiler fixes came from.
- [PCSX2](https://github.com/PCSX2/pcsx2), the reference for how the
  hardware behaves.
- [Ghidra](https://github.com/NationalSecurityAgency/ghidra) with
  [ghidra-emotionengine-reloaded](https://github.com/chaoticgd/ghidra-emotionengine-reloaded),
  which the map of the game's functions comes from.
- [raylib](https://www.raylib.com) with [GLFW](https://www.glfw.org),
  [Dear ImGui](https://github.com/ocornut/imgui),
  [rlImGui](https://github.com/raylib-extras/rlImGui),
  [FFmpeg](https://ffmpeg.org) and the [Inter](https://rsms.me/inter) typeface.
- [Vulkan-Headers](https://github.com/KhronosGroup/Vulkan-Headers) and
  [volk](https://github.com/zeux/volk), for drawing through Vulkan.
- [rcheevos](https://github.com/RetroAchievements/rcheevos), RetroAchievements'
  library, which checks the achievements' rules; seven of the achievements'
  titles are those of RetroAchievements' unofficial set for the game.
- [XZ Embedded](https://tukaani.org/xz/embedded.html), which reads the
  undub's patch as the setup applies it.
- swosho, whose [undub](https://archive.org/details/drakengard_2_undub_patch)
  gives the game its Japanese voices.
- [Octicons](https://github.com/primer/octicons) and
  [Simple Icons](https://github.com/simple-icons/simple-icons): the icons of
  the launcher's links to GitHub and Ko-fi.
