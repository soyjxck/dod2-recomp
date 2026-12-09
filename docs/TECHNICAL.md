# How the port works

What each part of the port is and where it lives. [HISTORY.md](HISTORY.md)
has how each was found, with the numbers measured on the way;
[BUILDING.md](BUILDING.md) the build, and [DEBUGGING.md](DEBUGGING.md) the
test runs and the switches.

## The program

`drakengard2` is three things linked into one executable: the game's code as
C++ (`recompiled/`, made from the disc's `SLUS_213.73`), the runtime that
stands in for the console (`PS2Recomp/ps2xRuntime`), and what this
repository adds in `src/`.

Its entry point, `src/main.cpp`, only describes the game to the fork's
launcher library (`PS2Recomp/ps2xLauncher`: its `Readme.md` has the whole of
it), which does the rest:

```sh
drakengard2                      # the setup while the game is not installed, else the launcher, then the game
drakengard2 --play               # the installed game at once
drakengard2 --launcher           # the launcher, whatever the settings say
drakengard2 --setup              # the setup again (install over a damaged copy)
drakengard2 --install <disc>     # the same install from the command line
drakengard2 game/SLUS_213.73     # the runtime on that file, as it is: what the tools here do
```

- **The setup** takes the player's own disc, as an `.iso` (read natively,
  ISO 9660, nothing is mounted) or as a folder of its files. It is accepted
  only if `SYSTEM.CNF` boots `SLUS_213.73` and that file has the SHA-1 of the
  release this was recompiled from (`drakengard2 --check <disc>` says what
  that check makes of a disc, and installs nothing). The files are copied
  into `game/setup.partial` and moved into place once whole, the executable
  last. The memory cards (`game/mc0`, `game/mc1`) are never touched.
- **The undub** is a variant of the disc the setup knows
  (`Game::discVariants` in `src/main.cpp`): the US disc with the four
  archives taken from the Japanese release, the executable and the modules
  byte for byte the US ones, so the recompiled code is the same for both.
  Its four archives, by their sizes, tell an image or a folder of it apart;
  their SHA-1s are checked as they are installed. The setup takes it as a
  disc, or as the US image and the undub's patch (`.xdelta`), which it
  applies itself: the fork's `ps2xLauncher/src/install/vcdiff.cpp` decodes
  VCDIFF as xdelta3 writes it, LZMA sections and all (XZ Embedded, in the
  fork's `ps2xRuntime/third_party`), and of the image the patch makes only
  the four archives are written, found by that image's folders as its first
  bytes come. They go into `game/undub` beside the English ones, or in their
  place. The patch is known by its size and the SHA-1 of its first megabyte,
  the image by its size (Redump's); each window of the patch carries the
  Adler-32 of what it makes, which is checked. The launcher library's
  `Readme.md` has the whole of it, and `drakengard2 --patch <patch> <iso>
  <result>` applies any such patch to a file. Nothing of the undub is in the
  repository or a release.
- **The launcher** opens at each start after that: Play, Settings (the lines
  of the game's own settings menu, the keyboard's keys, and a page of its
  own), Game Files (the setup) and, when the repository has a newer release,
  Update, which replaces the program's files in place and never the installed
  game or `settings.ini`. `[launcher] show = off` starts the game at once.
- **Another launcher** can do the setup's and the updater's work.
  `recomplauncher.json` tells RecompLauncher and Quiver Launcher what the
  port needs: the disc they ask the player for, the step that installs it
  (`drakengard2 --prepare --game=<disc>`: the setup with no window, its
  progress as lines on stdout), the lines of `settings.ini` their Settings
  tab changes, and the memory cards as the saves. A player set up that way
  starts with `[launcher] show = off`, and a launcher started by one of them
  (`RECOMPLAUNCHER=1`) makes no update check. A package carries the file,
  and no `settings.ini`, which an update unpacked over the folder would put
  in the place of the player's.
- **The language** of the setup, the launcher and the settings menu in the
  game is the player's where there is a translation: gettext catalogues,
  read from the `lang` folder beside the program, with the English of the
  source as the key and as what shows where a catalogue has no line. The
  mechanism is the fork's (`runtime/ps2_lang.h`); the library's catalogues
  are `PS2Recomp/lang/<code>.po`, the game's own text (the lines of
  `src/settings_rows.cpp`, the credits of `src/main.cpp`) is marked there
  and translated in `lang/<code>.po` here, and a package carries the two as
  `lang/ps2x` and `lang/drakengard2`. The first window a player sees asks
  which language, and `[launcher] language` keeps the answer.
  [TRANSLATING.md](TRANSLATING.md) is the translators' page, and says how
  the lists are kept in step with the source.
- **The picture** behind both is a frame of the opening movie, decoded from
  the player's `game/D_MOVIE.BIN` as the window opens (`keyArt` in
  `src/main.cpp`). Nothing of the game ships with the port. The archive is a
  "dpk": `dpk\0`, its count of entries at +0x10, and from +0x20 32 bytes for
  each, a 16-byte hash of the movie's name, its size twice and where it
  starts. The opening movie is the entry with the hash
  `60774be1a4029013c62584b68634046b` (the 30th in both, at 0x5D840000 in the
  US archive and 0x4F7C0000 in the undub's, whose movies are laid out
  anew), and the picture is 0xEDB800 bytes into it.
- **The game** then runs in a process of its own (`drakengard2 --play`),
  which the launcher's process waits for, so that the runtime opens the first
  window of its process.

The install goes to the folder of the executable (in a Mac `.app`, to
`~/Library/Application Support/Drakengard 2 Recompiled`), or to
`DRAKENGARD2_INSTALL_BASE`: `DRAKENGARD2_INSTALL_BASE=. build/drakengard2`
runs a build on the `game/` and the `settings.ini` of this tree. Started this
way the game runs with the install as its working directory, and with the
runtime's debugger hidden until F1, as `tools/game_env.sh` has it.

On Windows `drakengard2.exe` is a windowed program, so a double click opens
no console. What it prints goes where a parent redirects it (the logs of the
tools here), else to the terminal that started it, else to `drakengard2.log`
in the install, the run before it kept as `drakengard2.prev.log`; the game
started by the launcher prints into the same place. `-DDRAKENGARD2_CONSOLE=ON`
links a console program again. Its icon is `src/res/app.ico`, an original
drawing made by `tools/make_icon.py`; `src/res/app.rc` carries it and the
version block.

## Settings

`settings.ini`, in the directory the game is started from, is read when it
starts:

```ini
[display]
aspect = 16:9        ; 4:3, 16:10, 21:9, 32:9; auto (the window's shape); or native
widescreen = on      ; wider than 4:3 shows more of the scene; off stretches the 4:3 picture
hud = fit            ; with the wider scene: gauges and text the shape they were made; or stretch
fov = 100            ; field of view, percent of the game's own (50 to 200)
fields = whole       ; or double: the interlaced half pictures, their lines doubled
renderer = gpu       ; or software; hybrid has both draw, to check one against the other
api = opengl         ; or on Windows d3d12, vulkan: what the picture is drawn through
resolution = 3       ; times the game's own 640x448, 1 to 8 (3 is 1920x1080, 6 3840x2160); or a size, 3840x2160
window = 1280x720
fullscreen = off     ; borderless, exclusive; F11 switches while the game runs
filter = linear      ; or nearest
vsync = off          ; on waits for the screen's refresh
perf_overlay = off   ; on shows the frames a second and the game's speed

[input]              ; the keys bound to each button, and
mouse_look = on      ; the mouse as the right stick
mouse_sensitivity = 1.0
deadzone = 0         ; a stick's dead zone, percent of its travel
prompts = auto       ; whose buttons the game shows: playstation, xbox, switch, keyboard

[audio]
volume = 100

[game]
skip_intro = off     ; on starts at the title screen, past the logos and the opening movie
voices = english     ; or japanese: the undub's, kept beside the English ones in game/undub

[system]
unfocused = run      ; with another window in front: or mute, or pause

[achievements]
popups = on          ; off shows no note when an achievement is unlocked

[launcher]
show = on            ; off starts the game at once
updates = on         ; off never asks GitHub for a newer release
language =           ; auto, en, ru, es, fr: the launcher's, the setup's and the settings menu's; empty asks

[cheats]
infinite_health = off ; on puts the player's health back as it falls
```

Each has an environment variable that wins over the file (`PS2X_ASPECT`,
`PS2X_GS_FIELDS`, `PS2X_GS_SCALE`, `PS2X_WINDOW`, `PS2X_FULLSCREEN`,
`PS2X_FILTER`, `PS2X_GS_RENDERER`, `PS2X_GRAPHICS_API`, `PS2X_VSYNC`,
`PS2X_PERF_OVERLAY`, `PS2X_DEADZONE`, `PS2X_VOLUME`, `PS2X_UNFOCUSED`;
`PS2X_SETTINGS` names another file). Most are the runtime's, for any game.
`widescreen`, `hud`, `fov` and `prompts` are this game's
(`DRAKENGARD2_WIDESCREEN`, which also takes a ratio, `DRAKENGARD2_HUD`,
`DRAKENGARD2_FOV`, `DRAKENGARD2_PROMPTS`), and so are `[game]`
(`DRAKENGARD2_SKIP_INTRO`, `DRAKENGARD2_VOICES`) and `[cheats]`
(`DRAKENGARD2_CHEAT_HEALTH`); `[launcher]` is the launcher's
(`DRAKENGARD2_LAUNCHER`, `DRAKENGARD2_UPDATE_CHECK`, and `PS2X_UI_LANGUAGE`
for `language`, which the settings menu in the game goes by as well), and
`[achievements]` the runtime's (`PS2X_ACHIEVEMENT_POPUPS`).

`api` is read when the window is made, so a change waits for the next start.
OpenGL draws in raylib's window as it always did. Direct3D 12 and Vulkan
cannot present into a window OpenGL has taken, so they draw into a child
window laid over it that takes neither keys nor the mouse: input, the full
screen and the window's size stay raylib's. The GS renderer decides what is
drawn once, for all three (the runtime's `gs_gpu_renderer.cpp`), and each API
has only the calls. Vulkan's frames are OpenGL's pixel for pixel in this
game's test scenes; Direct3D 12's differ in a few pixels of a frame by 2 of
255.

Three things show and change them, from one table: F2 in the game (the
runtime's settings menu, over the picture), the launcher's Settings, and the
file itself. The game's own lines are `src/settings_rows.cpp`; what they
change while the game runs is `src/game_settings.h`. A change is written to
the key's own line, with every comment and every other line left as it was.
Restore Defaults goes back to the values of the `settings.ini` the build was
made with (the committed one), which is in the program for that.

Test runs (`tools/run_test.sh`) do not read the file, so they are 4:3 unless
told: `SETTINGS=settings.ini` to try it in one, or
`DRAKENGARD2_WIDESCREEN=16:9`.

## What the port adds to the game

Each is a file of `src/`, put into the game when it starts: by
`src/overrides.cpp`, but for the button prompts and the settings' lines,
which put themselves in. The comment at the head of each file is the full account; this is
the short one.

- **A wider picture, the field of view, the HUD** (`src/view.cpp`). The
  game's scene camera keeps the size of its screen at one distance; made
  wider before the game builds the view from it, more is seen to the sides,
  and the game culls by the wider view by itself. The picture comes out
  squeezed into the game's 640 pixels and is shown stretched back out. What
  the game draws flat over a scene (gauges, map, text) is laid out for 4:3,
  so the GS draws that layer narrower by as much (the runtime's flat layer):
  what starts in the corners' areas about that edge (the gauges, the map,
  the emblem and the words beside them), the pause menu by a layout of its
  own (its buttons on the left edge, its bar spread across), the rest about
  its own place or the middle. Movies, menus and screens of text are left
  4:3: a scene is on while the game sets up its view for the frame, and the
  game's own screens (CFnResultTask and the others, each drawn while a word
  of the task is set) make the picture 4:3 in the frame they come up in.
  The field of view is the same done in both directions. `aspect = auto`
  is the window's shape, looked at once a vertical blank: the scenes are
  made for it as it changes, up to 32:9.
- **The two waits** (`src/waits.cpp`). The game waits in two places by going
  round a loop: a job thread with nothing to do, and the movie player
  watching a timer. Each turn cost the host what real work costs, so the
  loops let emulated time pass in larger steps while there is nothing for
  them to see. The opening movie went from 0.9 of its speed to several times
  it, with the same pictures and sound to the byte.
- **Button prompts** (`src/prompts.cpp`). The game uploads each button's
  picture afresh every time it draws it, from a copy in memory. The copies
  are found by a hash of their pixels and overwritten with pictures drawn
  here for an Xbox pad, a Switch pad or the keys bound, by the device in
  use. None of the game's art is in the port.
- **Japanese voices** (`src/voices.cpp`), if `[game] voices` asks for
  them and the undub is installed beside the English archives. Then
  `game/undub` is the runtime's disc overlay (the fork's
  `runtime/ps2_disc_overlay.h`), set at the game's entry point before it
  reads anything: each of its files is given to the game in the place of the
  disc's own of the same name, whatever the way it is asked for. The game
  finds its archives by name (`sceCdSearchFile`), and the search gives the
  overlay's file sector numbers of its own, which the reads that follow
  (`sceCdRead`, `sceCdStRead` for the movies) read; a `cdrom0:` path through
  the file system and the IOP's own disc go through it too. The log says
  once for each file what it was given (`[disc] d_voice.bin: the overlay's
  ...`). Nothing else changes: the undub's movies are laid out anew in their
  archive, and the game finds them there by its own table.
- **Skip Intro** (`src/intro.cpp`), if `[game] skip_intro` asks. The start
  of the game is three of its tasks in turn: the logos, the opening movie,
  the title. The logo task is sent to its own last step as soon as its
  file is loaded, so that none of the four screens is drawn; the movie is
  skipped by the flag START sets, as soon as the game would look at the
  pad; and both stop for good the first time the title task runs.
- **Cheats** (`src/cheats.cpp`), each off unless `[cheats]` turns it on.
  Infinite Health puts the health of the player on foot (an integer of a
  static object) back, once a vertical blank, to the most it has been in
  the scene. The player of the missions in the air is another object, not
  looked into yet.
- **Achievements** (`src/achievements.cpp`). The list is
  `achievements/list.json`, written by `tools/make_achievements.py` and put
  into the program by the build, as `settings.ini` is; `src/main.cpp` gives
  its text to the launcher, for its Achievements panel, and to the game.
  Each entry has a rule on the game's memory in RetroAchievements' syntax,
  and the runtime checks the rules once a vertical blank with rcheevos,
  keeps what is unlocked in `achievements.json` beside `settings.ini` and
  shows the pop-up (the fork's `runtime/ps2_achievements.h` and its Readme
  have the whole of that). What the rules read is the game's own
  bookkeeping: the story scripts' table of steps (a verse is done when its
  route's step moves on), the party's block (levels, each weapon's record,
  the kills), the name of the mission that runs. The game's side is the
  call from its vertical blank, the load of a save, and the cheats. A save
  goes into memory in one function, `FUN_0034b870`: the rules are not
  checked while it runs and start over when it returns, and each rule
  besides carries a guard on the play time, which a load moves in the same
  call, so a loaded save unlocks nothing by either. An unlock made with a
  cheat on, or in a run a test's switch drives, is kept as a casual one.
  [ACHIEVEMENTS.md](ACHIEVEMENTS.md) is the list as a table, with which
  entries are on: only those whose kind of rule has been seen to fire in
  the running game.
- **The settings' lines** (`src/settings_rows.cpp`), above.
- **A bot** (`src/bot.cpp`): a player for test runs, off unless
  `DRAKENGARD2_BOT=1`. [DEBUGGING.md](DEBUGGING.md) has what it can do.
- **Native bodies** (the runtime's `ps2_native.cpp` and
  `runtime/ps2_native.h`). The generated code
  is the game's instructions one by one, and where the game drives hardware
  (VU0 microcode, DMA transfers) every step goes through the runtime's
  model of it. A native body is that function written by hand as what it
  comes to, leaving the same bits behind: the results, every register, the
  hardware's state, and the same emulated time, so that the game after it
  is the same game. The harness puts bodies in over the generated functions
  when the game starts, checks each against the original while the game
  runs, times both and records calls for tests. The bodies are the game's
  own code written again and are not in this repository: the build takes
  them from a folder beside it when there is one
  ([BUILDING.md](BUILDING.md)). They run unless `DRAKENGARD2_NATIVE=off`
  ([DEBUGGING.md](DEBUGGING.md)); off, nothing is put in. A body that meets
  a case it was not written for leaves the call to the original.

## The vector units' microcode

The game's models are transformed by microcode on the PS2's two vector
units. Interpreted, it is several times too slow, so it is compiled ahead of
time, and what to compile comes from two places:

- **Recordings.** `tools/record_vu_programs.sh` and
  `tools/record_vu_blocks.sh` run the game unattended into the first mission
  and record the VU1 programs and the VU0 blocks it ran; the build compiles
  them into the runtime.
- **The executable.** The game keeps every VU1 program in its executable, as
  the packets that upload them (41 of them, one program twice: 34 behind ref
  tags, 7 inline). The fork's `tools/find_vu_programs.py` writes the 31 no
  recording holds, and the build compiles those too, so a scene nobody
  recorded still runs compiled VU1 code. VU0's blocks are only recorded.

Recordings are game code and stay in `work/`. A scene that runs microcode
that was neither recorded nor found falls back to the interpreter and is
slower until a recording that includes it is made.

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
