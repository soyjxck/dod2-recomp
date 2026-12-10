# How the port was brought up

The log of the work, in the order it was done: what the game needed of the
runtime to boot, where its time went, how the wider picture and the button
prompts work, and what was measured on the way. It is kept as it was written;
numbers are of the day they were taken. [TECHNICAL.md](TECHNICAL.md) says how
things stand now.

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
    replaced this one, on the fork's `main`, once the last case was
    settled, the copy's third pass, which this game has and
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
    registers. The fork got an SPU2 there, made for Drakengard, which plays what it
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
    whole-program optimisation. It was done
    another way for Drakengard, one small function per distinct pair of words with its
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
    A hook (now `src/waits.cpp`) lets that wait pass 4,096 cycles at a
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
      buffer made for it; changes to the fork made for another game's port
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
    repair came later, found on macOS: the white trail of the sword's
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
  device does. It is dod-recomp's file, whose technical notes have how it works:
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
- **2026-10-17: the field of view, and a higher resolution.** `[display]
  fov` (50 to 200 percent of the game's own, and a line in the F2 menu) is
  the wider picture's change made in both directions: the camera's screen
  that many times as wide and as high before `FUN_002a10a4` builds the
  scene from it, and the view's picture as much larger before
  `FUN_002d2b3c`, which works the distance to the screen out again from the
  wider angle, so the game culls by the wider view by itself. At 100 every
  frame is as before. The fork's resolution went up to eight times the
  game's (5120 by 3584); the card drew the tutorial at six and eight times
  at 1.9x and 1.7x unpaced. The same day the sound that broke up in the
  knights' fight was traced to VU1 programs no recording held (*Scenes
  nobody recorded*, above).
- **2026-11-28: a setup and a launcher.** They are the fork's library
  `ps2xLauncher`, shared with Drakengard Recompiled and made in the look of
  Drakengard 3 Recompiled's launcher; `src/main.cpp` is this game described
  to it (its names, the disc's serial and SHA-1, the settings' lines, where
  the releases are). The setup installs the game from the player's own disc,
  an `.iso` or a folder; the launcher it then opens on has Play (the game in
  a process of its own), the settings (the F2 menu's lines, the keys, a
  System page), Game Files, and updates from the repository's releases,
  installed in place. The picture behind it is a frame of the opening movie,
  decoded from the player's own `D_MOVIE.BIN` as the window opens. Restore
  Defaults goes back to the `settings.ini` the build was made with, which is
  built into the program. The same day the README became a page for a
  reader, the rest of it moved into `docs/`, and the repository got its
  licence (MIT) and a script that packages a release.
- **2026-11-29: Direct3D 12 and Vulkan.** The fork draws the window and the
  GS through Direct3D 12 or Vulkan as well as OpenGL, on Windows (`[display]
  api`, read when the game starts). It was Drakengard Recompiled's work,
  tested on this game: on an RTX 4090 Vulkan's frames are OpenGL's pixel for
  pixel (45 frames, the shipped settings among them), and Direct3D 12's are
  too but for 9 of the 45, with 1 to 14 pixels that differ by 2 of 255. The
  royal duel, paced at three times the resolution, holds full speed under all
  three. Three faults of the window were fixed with it, among them a magenta
  first frame at every start, an old one.
- **2026-11-30: further into the story, and microcode nobody had
  recorded.** No save past the first verses was at hand, and a save of
  this game is enciphered with a key of its own and hashed, so an edited
  one reads as corrupted. The story's place is a word of memory, though
  (`0x005792b4`; its top byte is a step and a phase), and
  `DRAKENGARD2_POKE` writes a word, or holds it, at a moment of the emulated
  clock ([DEBUGGING.md](DEBUGGING.md)). Held while the first save is read, it
  sends the game on to Chapter 1, Verse 4 (a flight low over the district)
  or to the Junction Screen of a free expedition and its mission in the
  Grand Shrine; every other value tried falls back to Verse 3 or a black
  screen. Verse 4 ran eight VU1 programs and 73 VU0 blocks that nothing had
  compiled: a compiled program is matched by the packets it was built from,
  so each mission's mix of the executable's packets is a program of its own,
  which the finder cannot foresee. Recorded and rebuilt, the flight then
  entered the same eight programs at a second address, which shows only once
  the first entry runs compiled. It took two passes, and
  [BUILDING.md](BUILDING.md) says to record until a run records nothing;
  after them the flight records nothing and draws the same frames.
- **2026-12-05 to 12-07: the costliest code, written by hand.** In the
  knights' fight 56% of the game thread was the skinning path: a dispatcher
  and five functions, the only ones that use `VCALLMS`, each uploading a VU0
  program of about ninety pairs and running it over batches of vertices. The
  game's own code beside it was a flat spread of 478 functions. A *native
  body* is such a function written by hand as what it comes to
  ([TECHNICAL.md](TECHNICAL.md)). The harness that runs them went into the
  runtime, as Drakengard Recompiled has the same routines: it puts bodies in
  over the generated functions, runs a call twice from the same start in its
  check mode and compares everything the call leaves behind, and records
  calls for tests that need no game.
  - *The first two*, two of the skinning functions, passed some 620,000
    calls without a mismatch and took the knights' fight from 1.5x to 2.3x
    unpaced, the Grand Shrine from 1.4x to 2.4x and Verse 4 from 1.8x to
    2.4x.
  - *More in the next two days*: alpha tests, a bone matrix, the samplers,
    the text, a texture's upload, one of the SDK's matrix routines, the
    collision walkers' root calls. The harness learned to let a body call
    guest functions, follow calls that come back through the scheduler and
    check calls inside calls. The runtime stopped copying display lists on
    the game thread (about 6% less of it in the knights' fight).
  - *A final pass* checked every body in the knights' fight, the Grand
    Shrine, Verse 4 and the royal duel. Only the dispatcher's check did not
    come out clean (the harness counted its callees twice): it stays off,
    with two bodies not yet proven. The release's program does the knights'
    fight at 4.8x unpaced.

  The bodies are the game's code written again and are kept out of the
  repository; a build without them is the same game, slower in fights.
- **2026-12-05: the rest of what the first release brought.** The settings
  got Quit to Desktop, When Unfocused, V-Sync, Stick Dead Zone and a
  Performance Overlay; the picture 32:9 and Automatic (the window's shape);
  a Cheats page with Infinite Health; Skip Intro; a Switch pad's prompts. A
  crash prints where the program stopped, which the fork's
  `tools/resolve_crash.py` names with the linker's map a package keeps. The
  launcher, the setup and the menu came in Russian, Spanish and French. And
  achievements: RetroAchievements has no published set for the game, so the
  port has a list of its own, 163 entries (seven titles are those of
  RetroAchievements' unofficial set), with rules on the game's memory that
  the runtime checks with rcheevos once a vertical blank. A loaded save
  unlocks nothing. 141 entries are on, those whose kind of rule has been
  seen to fire ([ACHIEVEMENTS.md](ACHIEVEMENTS.md)).
- **2026-12-06: the Japanese voices.** The community's undub (swosho's
  v1.0a) is the US disc with its four archives taken from the Japanese
  release; the executable and the modules are the US ones byte for byte, so
  the recompiled code plays it as it is: the opening movie, the tutorial and
  the duel gave the same frames and the bot the same game, with Japanese
  sound. The one fault was the launcher's picture, read at a fixed place in
  `D_MOVIE.BIN`, which the undub lays out anew; it is found by the archive's
  own table now. The setup applies the patch to the player's image itself
  (a VCDIFF decoder of the fork's, and XZ Embedded for the patch's LZMA) and
  can keep both voice sets; `[game] voices` chooses, through the runtime's
  disc overlay. Nothing of the undub is in the repository or in a release.
- **2026-12-09: the first release.** v0.1.0-alpha, for Windows x64, built
  with the native bodies, and rehearsed before it went out: the package
  unzipped into an empty folder, the setup run from the disc image, Play.
  On the release's program the regression sets gave their 55 frames as
  before. The repository went public the same day. macOS builds from
  source; nothing past Chapter 1, Verse 4 has been played.
- **2026-12-09: 16:9 put right.** The player saw the pause menu open wrong
  and the results of a mission come in askew. The results came in over a
  second in which the mission's scene was still set up under them, so the
  picture stayed wide and the results were shrunk and stretched until it
  turned 4:3. The game's own screens are tasks (CFnResultTask and others)
  that draw only while a word of theirs is set; those seen to be whole
  screens (the results, the equipment, saving, the title, the chapter's
  card) make the picture 4:3 in the frame they come up in, which is black
  between the scene and them. The pause menu slid in against the left edge
  and then jumped in by 30 pixels, and its bar's icons and words parted:
  what the game draws flat is now laid out by areas, from the draw log of
  each thing (the fork's flat layer took sides that keep to the middle and
  that take what starts in them). The gauges, the map, the emblem with the
  move's name and the kills, a mission speaker's portrait with its words,
  the flight's height and a lesson's Continue keep to their edges; the
  pause menu to the left edge, its bar spread across; a story scene's
  speech stays in the middle with its portrait, as the player chose. At 4:3
  the regression sets gave their 55 frames as before.
- **2026-12-10: 0.1.1.** v0.1.1-alpha, for Windows x64, with the 16:9 work
  above, the resolutions by size, L3 + R3 at once and the window that goes
  at once when closed. Rehearsed as the first: the package unzipped into an
  empty folder, the setup run from the disc image, Play. The release's
  program gave the regression sets' 55 frames as before.
