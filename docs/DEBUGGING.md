# Test runs and debugging

## Test runs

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
(its first comment says how, and what it knows of the game), and tap Cross
through the menus between scenes; `DRAKENGARD2_BOT_MENUS=0` leaves those to a
pad script. With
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

### Starting elsewhere in the story

A save holds where the story stands in one word of the game's state, at
`0x005792b4` once it is loaded. Its top byte is a set of flags the game
reads as it leaves the load screen: `0x11` (the first save, made after
Verse 1) goes on to Verse 2, none goes on to the scene before Verse 3.
Held at another value while the save is being read, it sends the game
elsewhere, with no save from that place needed:

```sh
# Chapter 1, Verse 4: the scene after the first flight, then the dragon low
# over the district ("Incinerate the rampaging monsters!").
MC=work/saves/c1v1_done PAD=tools/scripts/load_game.pad tools/run_test.sh 150 \
    DRAKENGARD2_POKE=005792b4=31020000@45.4-47.4 PS2X_FRAME_DUMP_EVERY=10

# The Junction Screen of a free expedition, and its mission: the Grand
# Shrine, on foot against the undead. The bot plays it.
MC=work/saves/c1v1_done PAD=tools/scripts/junction_start.pad tools/run_test.sh 420 \
    DRAKENGARD2_POKE=005792b4=21020000@45.4-47.4 DRAKENGARD2_BOT=1 DRAKENGARD2_BOT_HEALTH=1 \
    PS2X_FRAME_DUMP_EVERY=20
```

Those three values are all that were found: every other top byte from
`0x00` to `0xF3` either falls back to the scene before Verse 3 or leaves
the screen black. The four words at `0x005792f8` (1, 1 and the verse's
number twice) are what the load screen shows, and choose nothing: the
scene that plays sets them. "Return to world map" on that Junction Screen
is greyed out with a save this early, so the missions of later chapters
still need a save from there. A save's file cannot be edited to make one:
its body is enciphered in 8-byte blocks under a key of its own, with a
hash over it, and the game calls a changed one corrupted.

### Achievements

A test run keeps no unlocks: its settings file is the null device, and the
runtime then writes no `achievements.json` (`PS2X_ACHIEVEMENTS_FILE=<file>`
names one to see what a run would write). Every run the bot, a pad script or
a poke drives is a casual one. What happens is in the log:

```
[achievements] Drakengard 2 (USA, SLUS-21373): 141 rules checked, 0 of 141 entries unlocked before (0 of 835 points), 163 listed; unlocks are not kept in this run
[achievements] unlocks are casual ones from here on: test
[achievements] t=45.51s a save was loaded: the rules start over
[achievements] t=513.03s unlocked 100 "Before the First Verse" (5 points), casual: test
```

The first run of "The bot, and a save to start from" unlocks 100 at 513 s,
when the results screen of the opening mission has been left; the second
unlocks 101 at 576 s, after the two scenes that close Verse 1; a run that
loads either save unlocks nothing as it loads.

| Variable | Effect |
|---|---|
| `DRAKENGARD2_ACHIEVEMENT_WATCH=1` | says each change of the words the rules read, as `[watch] t=<s> <what> <before> -> <after>`: the story's step table (`step[row][column]`), route words and chapter byte, the endings, the party, each character's level, each weapon's record, the kills, the mission that runs, a jump of the play time, each call of the save's loader. `=2` adds what changes all through a fight: the mission's kills, a fall of the health gauge, the mission's clock starting again |
| `DRAKENGARD2_ACHIEVEMENT_LOADS=0` | the save's loader is not hooked, to see that the rules' own guard keeps a load from unlocking anything |
| `PS2X_ACHIEVEMENTS_ALL=1` | every entry of the list is on, those not yet seen to fire too |
| `PS2X_ACHIEVEMENT_LIST=<file>` | that list in the place of the program's: `tools/make_achievements.py --proof <file>` writes one with every entry on and a few test entries, rules of the same kinds with numbers Chapter 1 reaches |
| `PS2X_ACHIEVEMENT_PREVIEW=<id>[c][@<s>]` | the pop-up of that entry at that time (with a `c` after the id, as a casual one), with nothing unlocked; with `PS2X_WINDOW_DUMP=1` and `PS2X_FRAME_DUMP_AT` a few seconds later it is in `w_<time>.png` |

An entry is turned on in `tools/make_achievements.py` (`KINDS`) once a run
has shown its kind of rule firing at the right moment, once, and a load of a
save past that moment unlocking nothing; [ACHIEVEMENTS.md](ACHIEVEMENTS.md)
says which are. The launcher's panel opens for a test with
`DRAKENGARD2_LAUNCHER_OPEN=achievements`.

## The launcher and the setup

Both open hidden for a test, so that nothing appears on the screen, and save
what they draw. The switches are the runtime fork's
(`PS2Recomp/ps2xLauncher/Readme.md` has the whole list):

```sh
export DRAKENGARD2_INSTALL_BASE=$PWD/work/install   # a folder of its own: never the tree's game/ and settings.ini
export DRAKENGARD2_WINDOW_HIDDEN=1 DRAKENGARD2_UPDATE_CHECK=0
DRAKENGARD2_SETUP_ADD="$PWD/<your disc>.iso" DRAKENGARD2_SETUP_AUTO=3 DRAKENGARD2_SETUP_GRAB=$PWD/work/setup build/drakengard2
DRAKENGARD2_LAUNCHER_OPEN=settings:0 DRAKENGARD2_LAUNCHER_GRAB=$PWD/work/launcher DRAKENGARD2_LAUNCHER_AUTO=quit build/drakengard2
```

The paths are whole ones: the program goes into the install's folder before
it reads them. The first line installs from the disc image and stays on the
Installed page (end it there), a PNG of each page in `work/setup_<n>.png`;
the second opens the launcher's Settings and saves `work/launcher_0.png`.
Both are in the system's language where there is a translation for it:
`PS2X_UI_LANGUAGE=en` (or `ru`, `es`, `fr`) in the environment says which,
and `DRAKENGARD2_LAUNCHER_OPEN=language` shows the page that asks a player
at the first start, which a hidden or driven window is otherwise spared. A
build copies the catalogues beside the program (`lang/ps2x`,
`lang/drakengard2`) when it links; to try an edit to them without building,
`PS2X_LANG_DIR="$PWD/lang;$PWD/PS2Recomp/lang"` (a colon between them on a
Mac) has it read the catalogues of the two trees.
`DRAKENGARD2_LAUNCHER_KEYS=Down,Down,Right` presses keys in it, and
`DRAKENGARD2_LAUNCHER_AUTO=play` presses Play: with `PS2X_EXIT_AT=<s>`,
`PS2X_TURBO=1` and `PS2X_VOLUME=0` in the environment the game it starts runs
that long, unpaced and silent, and the whole comes back with its exit status.

## The runtime's own tests

The fork's test suite builds and runs the same way as the game (keep the recompiler on,
the tests include its headers, and leave `CMAKE_CXX_FLAGS` alone: overriding
it drops MSVC's `/EHsc`, and the scheduler tests then fail because
destructors do not run when its transfer exception unwinds):

```sh
cmake -S PS2Recomp -B build-tests -G Ninja -DCMAKE_BUILD_TYPE=Release -DPS2X_BUILD_TEST=ON -DPS2X_BUILD_STUDIO=OFF
cmake --build build-tests --target ps2x_tests
(cd PS2Recomp && ../build-tests/ps2xTest/ps2x_tests.exe)
```

`PS2X_TEST_FILTER=<part of a name>` runs only the tests whose suite or name
has it.

## Native bodies

The runtime's harness (`PS2Recomp/ps2xRuntime/src/lib/ps2_native.cpp`) puts
hand-written code in the place of generated functions, and is how such code
is proved: [TECHNICAL.md](TECHNICAL.md) says what it is for and where the
bodies are. Its switches, all read when the game starts:

- `DRAKENGARD2_NATIVE=off|on|check|time`. `on` runs the bodies, and is what
  a program that has any does when nothing is said. `off` puts nothing in:
  the game as it was generated, for telling whether a fault is a body's.
  `time` runs the originals and times them as `on`
  times the bodies, for comparing two runs. `check` runs each call twice:
  the body first with emulated time standing still, then, from the same
  start, the original for real; what the two leave is compared (the whole
  context, the parts of main memory the function says it writes, the
  scratchpad, VU0's code and data memory, the VIF0 and I/O registers, the
  cycles let go by, and whether the call ended through the scheduler). The
  game goes on from what the original did, so a `check` run is the run
  without it, frame for frame. Functions that call functions are checked
  too: a body may call guest code, which then runs on the body's side with
  the scheduler's clock standing still as well; the original is followed to
  the end of its call, through the scheduler where it returns that way (a
  function that calls itself); a function called inside a call that is
  checked is checked in its own right.
- `DRAKENGARD2_NATIVE_SKIP=<addr>[,<addr>...]` (hex) leaves those functions
  to their originals.
- `DRAKENGARD2_NATIVE_CHECK_EVERY=<n>` checks every nth call of a function
  (1), and `DRAKENGARD2_NATIVE_DEEP=<n>` has every nth checked call compare
  all of main memory, which finds a write outside what the function says it
  writes, by the body or by the original (32 MB copied and compared: keep n
  in the hundreds).
- `DRAKENGARD2_NATIVE_YIELD=<n>`: every nth checked call, the body is also
  made to leave at one of its checkpoints, at a cycle of the call chosen by
  chance (a call's 8 cycles too, so places at a call are tested), and the
  original goes on from there as the scheduler would take it on, through
  every function it returns through; the end has to be what the original
  alone came to, and the original made to leave at the same cycle has to
  leave at the same place and come to the end in as many cycles. These runs
  let no time go by for real either, so a run with this is the run without
  it.
- `DRAKENGARD2_NATIVE_RECORD=<folder>` writes calls out for tests that run
  a body without the game: the machine before the call and after the
  original ran. Main memory goes as one image (`base_<n>.bin`, 32 MB) and,
  for each call, the pages that differ from it, so calls are taken a few
  frames at a time: `DRAKENGARD2_NATIVE_RECORD_CALLS` of each function (6)
  every `DRAKENGARD2_NATIVE_RECORD_EVERY` emulated seconds (20) from
  `DRAKENGARD2_NATIVE_RECORD_FROM` on, at most
  `DRAKENGARD2_NATIVE_RECORD_BURSTS` times (8).
  `DRAKENGARD2_NATIVE_RECORD_ADDR=<addr>[,...]` records functions that have
  no body yet. A call that is recorded runs the original. With a folder
  given, a mismatch found by `check` is written there too
  (`<address>_mismatch<n>.rec`). Recordings are game data and stay in
  `work/`. The original is followed to the end of its call; a call recorded
  inside another that is recorded is written too, each with its own state
  before. A record's flags word has bit 0 for a call the original left in
  the middle, bit 1 for one that ended through the scheduler, and bit 2
  (with bit 0) for one the scheduler took over between two of its entries.
- `DRAKENGARD2_NATIVE_IDENTITY=<addr>[,...]` gives each of those functions
  a stand-in (in the place of its body, if it has one), which runs the
  generated function itself the way a body runs guest code. With `check`,
  each call checked is compared over all of main memory (32 MB copied three times and compared:
  `DRAKENGARD2_NATIVE_IDENTITY_EVERY=<n>` checks only every nth call of a
  stand-in); nothing may differ. With `on` the run has to be the run
  without it, frame for frame. It tests the harness, not a body: on
  functions that call functions, call themselves or leave inside a callee.
  `DRAKENGARD2_NATIVE_IDENTITY_PLANT=register|memory|cycles|end` has the
  stand-in then change one thing (v1's lowest bit, a byte under the stack,
  one cycle more, the way the call ends), which `check` has to find in
  every call it checks.
- `DRAKENGARD2_NATIVE_REPORT=<secs>` prints the counts below every so many
  emulated seconds; they are printed in any case half a second before
  `PS2X_EXIT_AT`, and when the program exits by itself.
- `DRAKENGARD2_NATIVE_ON=<addr>[,...]`: with `check`, those functions'
  bodies run as with `on`, for real and not checked (their line says
  "run as with on, not checked"). For a proven body that is the only way to
  another one: 0x1AC974 is reached past the function table by the generated
  dispatcher 0x1AF5E4, and only the dispatcher's body sends that jump
  through the table, so `DRAKENGARD2_NATIVE_ON=1af5e4` with `check` checks
  0x1AC974 in its own right. Prove such a body first by a check without it.
- `DRAKENGARD2_NATIVE_TIME_EVERY=<n>`: with `on`, one call in n (a power
  of two, 16 when not said) is timed, so that the bodies' own path reads
  no clock on the others; 1 times every call. `check` and `time` time
  every call they run, as before.

The lines, all starting `[native]`: one a function with its calls, the
host time spent in the body and in the original (calls, milliseconds,
nanoseconds a call; in `check` both are timed on the same calls; with `on`
the time a call is the mean of the calls timed, and the milliseconds are
that times all the calls), and in
`check` the calls compared whole, the calls the original left at a
checkpoint (compared there: the body is run again and made to leave at the
same one), the leave tests (and those dropped because a side did not
leave or did not come to the end, with why on a line after), the deep
checks and the mismatches. `declined`
counts calls a body gave back to the original untouched, with its reasons
on the lines after; `left at a checkpoint` counts calls a body handed over
to the original in the middle because the scheduler wanted the thread;
`ended through the scheduler` counts calls whose callers went back to the
scheduler at their end (a body's that said so, or an original's followed
there); `handed to the scheduler between entries` counts originals followed
there that the scheduler took over where it would have entered them again,
because it had something else to do first (they are compared there like
those left at a checkpoint). The first four mismatches of a function are printed in full
(`DRAKENGARD2_NATIVE_SHOWN=<n>` for another number): what differs, the
body's value and the original's.

```sh
# The knights' fight with every body checked, and all of memory every 1,000th call:
# the save made after Verse 1, with the story's word held while it loads.
MC=work/saves/c1v1_done PAD=tools/scripts/load_game.pad LOG=work/kn.log \
    tools/run_test.sh 421 PS2X_VOLUME=0 DRAKENGARD2_BOT=1 DRAKENGARD2_BOT_HEALTH=1 \
    DRAKENGARD2_POKE=005792b4=11020000@45.4-47.4 \
    DRAKENGARD2_NATIVE=check DRAKENGARD2_NATIVE_DEEP=1000 PS2X_FRAME_DUMP_AT=270,300,330,360,400
grep -a '\[native\]' work/kn.log
```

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
  `PS2X_GIF_TRACE=<secs>[:<count>]` (from then, primitives whose vertices
  fly off across the GS's space, with the packet's address, 16 of them
  unless told; and up to 48 packets whose last tag needs more data than
  they hold, "[gif] short packet"), `PS2X_VU1_TRACE=<secs>`
  (the VU1 programs started, with `PS2X_VU1_DUMP_CODE=<prefix>` their code
  for `tools/vu_disasm.py`), `PS2X_GS_PROBE=<x>,<y>[:<s>[:<count>]]` (what is
  drawn at one pixel), `PS2_VU_EXECUTION=interpreter` (no compiled microcode).
- `tools/class_tables.py` lists the game's classes with their virtual tables
  (from the executable's RTTI strings), and `tools/find_objects.py <ram dump>`
  finds their objects in a dump of memory (`DRAKENGARD2_RAMDUMP`).
- `PS2X_DEBUG_PANEL=0` starts with the runtime debugger hidden (F1 toggles).
- `PS2X_WATCH=<hex address>[:bytes[:reports[:hex value]]]` reports guest
  stores into a range with the pc that made them.
- `PS2X_CALL_HISTORY=1` keeps the last few thousand calls, jumps and returns
  and prints the last 400 when the guest ends up at an address that is not
  code.
- `DRAKENGARD2_SPIN=1` turns off the two hooks that change how the game
  runs, the job thread's wait and the movie player's (`src/waits.cpp`; Speed in
  [HISTORY.md](HISTORY.md)).
- `DRAKENGARD2_SKIP_INTRO=1` is the Skip Intro setting for one run
  (`src/intro.cpp`), and says each step in the log as `[intro] ...`: the
  logos passed over, the opening movie skipped, the title screen.
  `DRAKENGARD2_SKIP_INTRO=taps` gets to the title by pressing START for
  the player and writes nothing of the game's, to tell which of the two
  ways is at fault should one be. The pad scripts are timed for a start
  with the logos and the movie, and do not fit a run with either.
- In `src/debug/` and `src/view.cpp`, all off unless set:
  - `DRAKENGARD2_TRACE=1` logs calls to a table of SDK routines (CD, SIF
    RPC, MPEG, memory card, DMA) with their arguments and results;
    `DRAKENGARD2_TRACE_FROM=<secs>` keeps it silent until then and
    `DRAKENGARD2_TRACE_AFTER=<secs>` resets the per-function caps once.
    `DRAKENGARD2_DMADUMP_AFTER=<secs>` prints the next 24 DMA chains sent.
    These three count real seconds from the first call they see, not the
    emulated clock, so in an unpaced run they come early.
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
    call up to n lines, and with it `DRAKENGARD2_SCRIPT_FROM=<s>` only from
    then; the sample of calls is logged from the start).
  - `DRAKENGARD2_RAMDUMP=<s>[,<s>...]` writes the EE's memory to
    `work/ram_<s>.bin` at those times; `tools/ram_diff.py <first>-<last>
    <dump> <dump>... [--float]` lists the words that differ.
  - `DRAKENGARD2_POKE=<addr>=<value>@<s>[-<s>][,...]` writes a 32-bit word
    (both hex) into the EE's memory at that time; with a second time it is
    written again whenever the game changes it, until then. See "Starting
    elsewhere in the story" above for what it is for.
  - `DRAKENGARD2_VIEW_LOG=1` prints each different set of numbers the
    game hands to `sceVu0ViewScreenMatrix`, with who asked, and each change
    of the picture's shape between the wider one and 4:3.
  - `DRAKENGARD2_STRIPS=1` prints each different table of strips the game
    hands to its two strip helpers (`FUN_00101c10`, `FUN_00101ccc`): who
    asked, the texture, the blend, and the corners of the first and last
    strip in pixels and texels and as the words sent. The copy of a frame
    to the display buffer and the copy of a movie frame go through them.
- Rebuild with `-DPS2X_ENABLE_AGRESSIVE_LOGS=ON` for per-function tracing.

## A crash

A program that dies ends its log with a report, lines that begin with
`[crash]` (the runtime fork's: `PS2Recomp/ps2xRuntime/Readme.md`, "Crash
report"): what happened (an access violation and the address read or written,
an illegal instruction, a stack overflow, a corrupted heap, an exception
nothing caught, `abort()`), the thread by name (`GameThread` runs the game's
code, `GS` and `VU1` the graphics), the stack as `drakengard2.exe+0x<offset>`,
and `guest pc`, `ra` and `sp`, where the emulated CPU was:
`tools/guest_disasm.py` and `recompiled/` say what the game was doing there.
The offsets are named from the map of the same build,
`python PS2Recomp/tools/resolve_crash.py build/drakengard2.map drakengard2.log`
(the report's time stamp is the map's "Timestamp is"). `tools/package_win.sh`
puts each package's map beside its zip in `dist/`: keep it with the release.

`PS2X_CRASH_TEST=<emulated seconds>[:null|terminate|overflow|abort]` crashes
the game thread on purpose at that time, to see a report:
`tools/run_test.sh 30 PS2X_CRASH_TEST=5`. `PS2X_CRASH_REPORT=0` turns the
report off, for a debugger that is to be asked in when the game crashes: with
the report on, the game ends at once and Windows asks nobody.
