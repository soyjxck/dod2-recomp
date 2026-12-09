# Contributing

Start with [docs/BUILDING.md](docs/BUILDING.md) to get a build, then
[docs/TECHNICAL.md](docs/TECHNICAL.md) for how the port works and
[docs/DEBUGGING.md](docs/DEBUGGING.md) for the test runs and the switches.
[docs/HISTORY.md](docs/HISTORY.md) is the log of how each part was found.

## The two repositories

- This repository holds the port: `src/`, `config/`, `tools/`, the docs.
- `PS2Recomp/` is a submodule: the [soyjxck/PS2Recomp](https://github.com/soyjxck/PS2Recomp)
  fork (branch `main`) of [ran-j/PS2Recomp](https://github.com/ran-j/PS2Recomp),
  where the recompiler, the runtime, the IOP's side and the launcher library
  live. A fault of the console's side is fixed there, never patched around
  here, and so is anything this game shares with
  [Drakengard Recompiled](https://github.com/soyjxck/dod-recomp): a fix made
  for one game has to leave the other's test runs as they were.
- The fork has one branch that matters, `main`, and other ports pin it too:
  its history is not rewritten. Work goes on top of `main`; what comes from
  upstream is merged in.
- A change that spans both: commit and push the fork first, then commit the
  new submodule pointer here together with the port's change.

## The tree

| Path | What is in it |
|---|---|
| `src/main.cpp` | the program's entry point: the game described to the fork's launcher library (`PS2Recomp/ps2xLauncher`), which is the setup, the launcher and the start of the runtime |
| `src/overrides.cpp` | where the port's parts are put into the game, in order (the button prompts and the settings' lines put themselves in), and what runs once a vertical blank |
| `src/game.h` | what the parts share: `hook`, the emulated clock, each part's installer |
| `src/voices.cpp` | the Japanese voices: the undub's archives given to the game through the runtime's disc overlay, if the settings ask |
| `src/view.cpp` | the wider picture, the field of view, the HUD over a wider scene |
| `src/waits.cpp` | the two loops the game waits in, so that waiting costs little |
| `src/prompts.cpp` | button pictures for the device in use |
| `src/intro.cpp` | Skip Intro: past the logos and the opening movie to the title screen |
| `src/cheats.cpp` | the cheats of the settings' Cheats page |
| `src/achievements.cpp` | achievements: the list handed to the runtime, which checks its rules; a save's load and the cheats told to it |
| `src/settings_rows.cpp`, `src/game_settings.h` | the game's own lines of the settings menu, and what they set |
| `src/bot.cpp`, `src/bot.h` | a player for test runs (`DRAKENGARD2_BOT`) |
| `src/debug/` | most of the `DRAKENGARD2_*` debugging tools ([docs/DEBUGGING.md](docs/DEBUGGING.md) says where each is) |
| `src/res/` | the Windows resources: the icon (drawn by `tools/make_icon.py`) and the version block |
| `config/drakengard2.toml` | the recompiler's configuration: stubs, patches, the map of functions |
| `config/functions.csv` | function boundaries as Ghidra exports them |
| `config/entry_points.toml`, `config/sdk_stubs.toml` | made by `tools/recompile.sh` and `tools/identify_sdk.py`, kept in git so a build does not need Ghidra |
| `settings.ini` | the settings a release starts with: the build puts it into the program, which writes it where a player has none and goes back to it for Restore Defaults; a package carries it as `settings.default.ini` |
| `achievements/list.json` | the list of achievements, written by `tools/make_achievements.py` (change that, not the list): the build puts it into the program; `docs/ACHIEVEMENTS.md` is the same list as a table |
| `recomplauncher.json` | what RecompLauncher and Quiver Launcher read to set the port up, start it and change its settings; a package carries it |
| `lang/` | the game's own text in the launcher, the setup and the settings menu, for translators: `drakengard2.pot`, the list of its strings (made by `PS2Recomp/tools/lang.py update --game .` from the `TR_NOOP` marks in `src/`), and a catalogue for each language. The library's own strings and catalogues are in `PS2Recomp/lang/`. A package carries both ([docs/TRANSLATING.md](docs/TRANSLATING.md)) |
| `tools/` | build, record, package, test and debugging scripts; `tools/scripts/*.pad` are button scripts for test runs |
| `docs/` | the player's guide, building, technical notes, debugging, history |
| `licenses/`, `THIRD_PARTY_NOTICES.md` | what a package has to carry for the software it contains |
| `third_party/gamecontrollerdb/` | the community's controller mappings (SDL_GameControllerDB) and their licence: a package ships the list beside the program |
| `game/`, `recompiled/`, `work/`, `build*/` | your disc's files, the generated code, recordings and test output, build trees: not in git |

A new part of the port gets a file of its own, an installer declared in
`src/game.h`, and a line in `src/overrides.cpp`. A function of the game's is
replaced with `drakengard2::hook`, and the replacement does its own work only
when `ctx->pc` is the function's address: a function is entered again where it
left off after a wait.

## One branch for every platform

Windows and macOS are built from the same `main`, with MSVC, clang-cl and
Apple clang; GCC should take it too. Keep platform code behind `#ifdef
_WIN32` / `__APPLE__`, include what a file uses, and do not put a header of
the port's into the precompiled set or a definition onto the whole target: a
change to either rebuilds the 54 thousand generated files.

Say in the commit message when a change needs the game's code generated
again on other machines (`tools/recompile.sh`: a change to `config/` or to
the recompiler) or the recordings made again.

## Before committing

Verify. A change to how the game runs or is drawn: the scripted runs of
[docs/DEBUGGING.md](docs/DEBUGGING.md), whose saved frames must match the
ones made before the change, on the software renderer and on the card. A
change to the fork: its tests as well, and the same runs in the other game.
A change to the launcher or the setup: a saved frame of each page it touches
(the hidden test window of [docs/DEBUGGING.md](docs/DEBUGGING.md)). A change
to a sentence a player reads, in the fork or in `src/settings_rows.cpp` and
`src/main.cpp`: `python PS2Recomp/tools/lang.py update` (with `--game .` for
the game's own), so that the translators' lists follow, and `check`. Record
what you measured in the commit message: a performance change without
numbers is a guess, and a change that was measured as no gain is worth a line
too, so nobody repeats it.

Commit messages: a subject that says what is different now, then a body
that says why and gives what was checked.

## Style

C++20. Four spaces, braces on their own lines, `camelCase` functions,
`kConstants`, `g_globals`, `//` comments. Each file keeps what only it uses
in an unnamed namespace and defines its part of `namespace drakengard2` after
it.

Comments describe the code as it is and why it is that way, with the game's
addresses where they explain it. The history of how something was found
belongs in the commit message, or in `docs/HISTORY.md`.

Shell scripts are bash, and run under Git Bash on Windows as well as on
macOS; Python tools take a shebang and a docstring that gives the usage.

## What not to commit

Nothing from the game or the PlayStation 2: no executables or disc images,
no captures of the game's frames or memory, no recordings of its microcode
(`work/`), none of the generated code (`recompiled/`), nor files derived
from them that contain its data. `.gitignore` covers the usual ones; when in
doubt, leave it out.
