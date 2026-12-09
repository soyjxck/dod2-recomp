Drakengard 2 Recompiled
=====================

A native PC build of Drakengard 2 (PlayStation 2, US release, SLUS-21373), made
by static recompilation. It is experimental and early, an alpha: the game
boots, plays its movies, saves and loads, and the first verses of its first
chapter have been played. What comes after is untested and may run slowly,
draw wrongly, crash or hang. Copy your saves (game\mc0 and game\mc1) before
you update.

None of the game's data is in this package. You need your own copy of the
disc; the setup copies the game from it.


What you need
-------------

- Windows 10 or 11 (64-bit).
- A CPU with AVX2: any Intel processor from Haswell (2013), any AMD from Zen
  (2017). On an older one the game does not start (drakengard2.log, beside
  it, says why when it can). Where a release has a second download,
  ...-win64-NoAVX2.zip, that one is the same program for older processors,
  and a good deal slower. Its version in the launcher
  ends in "(NoAVX2)", and it does not update itself: unzip the next NoAVX2
  download over its folder.
- A graphics card with OpenGL 3.3.
- About 3.5 GB of free disk space, and 3.1 GB more for the Japanese voices
  (below) beside the English ones.
- Your Drakengard 2 disc, US release (SLUS-21373), as an .iso image made from
  it with a disc-imaging program, or as a folder holding the disc's files.
  Other regions are refused.


Installing
----------

1. Unzip this folder anywhere you can write (not inside Program Files).
2. Run drakengard2.exe. SmartScreen may warn the first time, as the program is
   not signed: "More info", then "Run anyway".
3. In the setup that opens, add your disc with Add File (the .iso) or Add
   Folder, or drop it onto the window. It is checked as it is added. Then
   Install: the game's files are copied into the "game" folder beside
   drakengard2.exe (3.3 GB; a minute or two).
4. Play. From then on drakengard2.exe opens on its launcher: Play, the
   settings, and Game Files, which is this setup again.

The same from a command prompt, in this folder (the progress is printed
there; "start /wait" in front makes the prompt wait for it):

    drakengard2.exe --install "D:\path\Drakengard 2 (USA).iso"

Game Files in the launcher (or "drakengard2.exe --setup") opens the setup
again, to install over a damaged copy. Your saves and settings are kept.

To find out whether an .iso or a folder is the disc the setup takes,
without installing anything:

    drakengard2.exe --check "D:\path\Drakengard 2 (USA).iso"

It answers in one line, with the game's name and what an install would
take, or with what is wrong with the disc, and returns 0 or 1 to a script
that asks.


Japanese voices
---------------

The game can be played with the voices and songs of the Japanese release,
from the community's undub: swosho's "Drakengard 2 UNDUB patch", v1.0a
(https://archive.org/details/drakengard_2_undub_patch). It is not part of
this package, and the port does not change: download its file,
"Drakengard 2 (U) UNDUB v1.0a.xdelta" (2.2 GB), and the setup applies it to
your own disc's image. Only the voices, the songs and the timing of the
lines change; the subtitles, the menus and the rest stay as they are.

The patch is made for the Redump image of the US disc (4,372,922,368 bytes,
MD5 15ff097c3c0e2c5860475bec0d48fd4f): an .iso read from the disc whole, by
a disc-imaging program, is that image when the disc reads cleanly.

1. In the setup (Game Files in the launcher, once the game is installed),
   add your .iso and the .xdelta, with Add File or by dropping both on the
   window. A patch in the same folder as the .iso is found by itself. Each
   is checked as it is added: the patch by its size and its first megabyte,
   the image by its size.
2. On the Install page, "Keep the English voices as well" is on: the
   undub's four archives (3.1 GB) go into game\undub, beside the English
   ones. Turned off, they take the English ones' place, which saves 3.3 GB,
   and there are no English voices any more.
3. Install. The setup copies the game from the .iso (not again when it is
   installed already), then applies the patch to the .iso, which takes
   about two minutes. The .iso is only read, and no patched image is
   written: only the four archives, each checked against the SHA-1 it is to
   have. A wrong image, or a damaged patch, stops the install with a
   sentence saying which, and nothing is left behind.

An image the patch has been applied to already (by xdelta3 or another tool)
is taken as it is: add it in the place of the disc. With the US release
installed, its four archives go into game\undub as above; without it, it is
installed as the game.

Voices, on the Sound page of the settings (in the launcher, or F2 in the
game), chooses between English and Japanese. It is set to Japanese when the
undub has been installed beside the English voices, and a change takes
effect the next time the game starts. In settings.ini:

    [game]
    voices = japanese

(DRAKENGARD2_VOICES=japanese does the same for one start.) With the undub
installed in the place of the English voices, the game is in Japanese
whatever the line says.

Adding the undub later, from Game Files, needs the .iso again: the patch is
applied to the whole image. The same from a command prompt:

    drakengard2.exe --install "D:\path\Drakengard 2 (USA).iso" "D:\path\Drakengard 2 (U) UNDUB v1.0a.xdelta"

And the patched image itself, for some other use, without xdelta3:

    drakengard2.exe --patch "D:\path\Drakengard 2 (U) UNDUB v1.0a.xdelta" "D:\path\Drakengard 2 (USA).iso" "D:\path\Drakengard 2 (Undub).iso"


RecompLauncher and Quiver Launcher
----------------------------------

RecompLauncher (recomplauncher.com) and Quiver Launcher (quiverlauncher.com)
can install, set up, update and start the game for you. Both read
recomplauncher.json, which comes with each release:

- Their setup asks for the same disc as ours: the .iso, or the folder
  holding the disc's files. It runs "drakengard2.exe --prepare", which
  installs the game with no window, and on later runs leaves an installed
  game alone.
- Their Settings tab changes the main settings in settings.ini: the display
  mode, the window's size, the resolution, the picture's shape, the wider
  view, the HUD, the field of view, the graphics API and the button
  pictures.
- Play starts the game straight away when their setup made your
  settings.ini (a settings.ini you had before keeps Launcher at Start as it
  was). Our launcher, with every setting and the keyboard's keys, opens
  first when "Game's Own Launcher" is On in their Settings tab, or when you
  hold Shift as the game starts.
- They bring each new release themselves, so our launcher does not check
  for updates while one of them started it (they set RECOMPLAUNCHER=1).
  Your game, your saves and your settings.ini stay as they are.
- Their Saves page backs up the memory cards, game\mc0 and game\mc1, and
  achievements.json, what you have unlocked.

"drakengard2.exe --prepare --game=<the .iso or the folder>" is that install
from a command prompt: it prints its progress as "progress <0 to 1> <step>"
lines, and does nothing where the game is installed already.


The launcher
------------

It opens each time the game is started, over a picture from the game's own
opening movie, read from your installed copy.

- Play starts the game. Enter, or a controller's confirm button, does the
  same.
- Settings has everything settings.ini holds: the window and the full
  screen, the picture's shape, the wider view, the field of view and the
  HUD, the renderer, the graphics API (OpenGL, Direct3D 12 or Vulkan) and
  the resolution, how interlaced pictures are shown (Interlacing) and how
  the picture is scaled to the window (Scaling), the volume, the voices,
  the mouse, the button pictures,
  the keyboard's keys, Skip Intro and the cheats. A change is saved at once.
  Restore Defaults puts a page back to what the package shipped. On the
  Controls page, click a button's
  row and press the key or mouse button for it; Add gives it one more key,
  Reset its own again. Graphics API is what the picture is drawn through:
  each draws the same picture, so it is one to change only if the game has
  trouble with your graphics card.
- Achievements lists the port's achievements for the game, the ones you
  have unlocked and when, and how far along you are (see Achievements,
  below). Under the word is how many you have.
- When a newer release is out, "Update to ..." appears at the bottom:
  Install Update downloads it and replaces the program's files. Your
  installed game, your saves and your settings are not touched. To find
  out, the launcher asks GitHub for the port's releases each time it opens;
  Check for Updates on the System page turns that off.
- Game Files, at the bottom, is the setup.
- Credits, beside it, lists whose work the port is built on. GitHub and
  Ko-fi, at the bottom right, open the port's page and its author's Ko-fi
  page in your browser.

The mouse, the keyboard and a controller all work in it. To start the game
without it, set Launcher at Start to Off on the System page; hold Shift
while starting the game to open the launcher all the same.
"drakengard2.exe --play" also starts the game at once.


Languages
---------

The launcher, the setup and the settings menu come in English, Russian,
Spanish and French. The first time the program opens it asks which, with
the language your system is set to picked if it is one of the four.
Interface Language, on the System page of the settings, changes it later,
at once; Auto there follows the system's language. The game itself, its
text, its menus and its voices, is as it is on the disc: in English, but for
the voices with the undub (Japanese voices, above). So are
the achievements' titles and what each is for; the panel around them and
the note that slides in are in your language.

The translations are the files in the "lang" folder beside
drakengard2.exe. They are first versions: only the Russian sentences that
the launcher shares with Drakengard 3 Recompiled's have been read by a
native speaker. A correction is welcome, and so is another language; a
translation is two text files that can be tried without building anything.
How: https://github.com/soyjxck/dod2-recomp/blob/main/docs/TRANSLATING.md


Playing
-------

Any controller Windows knows as a gamepad works (Xbox, DualShock 4,
DualSense, Switch Pro and most others), with nothing to set up; with more
than one connected, the one you touched last plays. Controllers the
program has no layout of its own for are read through the community's
list of mappings, gamecontrollerdb.txt beside drakengard2.exe: replace it
with a newer one from github.com/mdqinc/SDL_GameControllerDB if your
controller is too new for it.

Or the keyboard and mouse, which take over as soon as you press one of
these and give way again when a controller is touched:

    Left stick      W A S D
    Right stick     the mouse (the camera)
    D-pad           arrow keys (the menus)
    Cross           Space or X
    Circle          C or Esc
    Square          left mouse button, Z or Numpad 0
    Triangle        right mouse button, V or Numpad 1
    L1 / R1         Q / E
    L2 / R2         left Shift / right Shift or F
    R3              middle mouse button
    Start           Enter
    Select          Tab

The keys are bound to the PlayStation 2 pad's buttons, so the game's own
button configuration still applies on top. Every key, and the mouse's
sensitivity, can be changed on the launcher's Controls page, or in
settings.ini under [input]. The mouse belongs to the game while its window
has the focus; Alt+Tab gives it back.

The buttons pictured in the game's menus and lessons follow what you are
playing with: the PlayStation symbols, A B X Y (and LB, RB, LT, RT, LS
and RS) for an Xbox controller, B A Y X (and L, R, ZL, ZR, + and -) for a
Nintendo Switch one, or your keys and mouse buttons. The letters go by
where a
button sits, so B is the lower one on a Switch controller. Button Prompts
in the settings fixes them to one kind (a controller that Steam presents
as an Xbox one shows as one). The few lines that name a button in words
("Press the START button to skip.") stay as they are.

In the game, F2, or both sticks pressed in together, opens the same
settings over the picture (all but the keys and the launcher's own lines),
in the language the launcher is in. Up and down pick a line, left and
right change it, L1 and R1 (Q and E) turn the page,
and circle, START or F2 closes. The game waits while the menu is open. What
you change is saved to settings.ini; a line marked "next start" takes
effect when the game is started again. The last line of every page is Quit
to Desktop, which asks before it closes the game.

Four lines of the settings that are about the program more than the game:

    V-Sync               each picture waits for the screen's refresh, so
    (Graphics)           that it is never torn. Off to begin with.
    Performance Overlay  the frames shown each second and the game's speed,
    (Graphics)           small, in the window's top left corner.
    Stick Dead Zone      how far a stick is pushed before it counts, for a
    (Controls)           worn controller whose sticks drift. Off to begin with.
    When Unfocused       what the game does while another window is in front:
    (System)             it keeps running, plays on without sound, or waits,
                         silent, until its window is in front again.

With a picture wider than 4:3 the game shows more of a scene to the
sides; its movies, menus and title stay 4:3, with bars at the sides. The
gauges, the map and the weapon's emblem keep to the corners of the wider
picture, and a speaker's portrait in a mission to its top left; the pause
menu keeps to the left edge, with Select, Confirm and Return spread along
its bar; the speech of a story scene stays in the middle with its
portrait. The game's own screens (the results of a mission, the status,
the equipment, saving) are 4:3 from the moment they come up.
Widescreen and HUD in the settings turn that off or leave the gauges
stretched. Aspect Ratio is the picture's shape: 4:3, 16:9, 16:10, 21:9
or 32:9, or Automatic, which is the shape of the window, or of the
screen in full screen, and follows it when it changes. A shape other than
the window's is shown with bars. A scene is drawn in the same number of
columns whatever its shape and stretched out, so on a 21:9 or 32:9
screen raise Resolution to keep it sharp. Resolution is the size the game
is drawn at: pick your screen's, 1920x1080 for a 1080p screen, 2560x1440
for 1440p, 3840x2160 for 4K.

F11 switches between a window and the whole screen. Display Mode in the
settings has two kinds of whole screen: Borderless, a window without a
frame over the desktop, and Full Screen, the screen taken over. F11 goes
to the one last used, Borderless to begin with.

Skip Intro, on the System page of the settings, starts the game at its
title screen: the four logos are left out, and the opening movie is cut
short as it begins, the way START cuts it. It is off to begin with, and
is read when the game starts.

The settings have a Cheats page, with everything on it off until you
turn it on. Infinite Health puts your health back whenever it falls while
you fight on foot; enemies are hurt as usual. Changed in the F2 menu it
takes effect at once. It does nothing yet in the missions flown on the
dragon.


Achievements
------------

The port has achievements for the game: one for each verse of the story,
one for each weapon raised to its last level and a few for how many you
have raised, for Nowe's level and for the enemies killed. More are
written, for the chapters and the endings among others, and are turned on
once each kind has been tried in the game: a newer release brings them.

One is unlocked the moment you do what it asks, and a note slides in at the
top right of the picture: a cup, its title, what it was for and its points.
Achievement Pop-ups, on the System page of the settings, turns the note off;
the achievement is unlocked all the same. Achievements, in the launcher's
menu, has the whole list.

An achievement is for something you do while the port is watching, so loading
a save unlocks nothing, whatever the save holds: a game you began before this
release earns the achievements from where it stands, not for what is behind
it.

With a cheat on (the Cheats page), what you unlock is kept as casual: the
launcher lists it with that word, and the note says so. It stays that way for
the rest of that run of the game, also once the cheat is turned off again. A
casual achievement becomes a plain one the next time you do the same in a run
with no cheat on.

What you have unlocked is in achievements.json, beside drakengard2.exe. Copy
that file to keep or move it; it is plain text, a line an achievement.


Settings, saves and the log
---------------------------

- settings.ini, beside drakengard2.exe, has the picture's shape (4:3, 16:9 and
  wider), the internal resolution, the window's size and more. The program
  writes it the first time it starts. It is read when the game starts; each
  setting is explained there, and the launcher and the F2 menu write to it.
  Delete it and the program writes the package's own again.
  settings.default.ini is those same settings as the package has them, to
  read or to copy a line from: the program does not read it, and a newer
  release brings a newer one, with any setting that is new in it.
- The "lang" folder holds the translations of the launcher, the setup and
  the settings menu. A newer release brings newer ones; a file of your own
  in it, under another name, is left alone.
- Saves are the memory cards in game\mc0 and game\mc1. Copy those folders to
  keep or move your saves.
- achievements.json, beside drakengard2.exe, is what you have unlocked
  (Achievements, above). The program writes it at your first unlock.
- When the game is started by a double click, what it would print goes to
  drakengard2.log beside drakengard2.exe, and the run before it is kept as
  drakengard2.prev.log. Those files help with a bug report. If the game
  closes by itself, the end of that file says why, in lines that begin
  with [crash].
- To update by hand instead of from the launcher, unzip a newer release
  over this folder. Your settings.ini, your saves, your achievements.json
  and the installed game are not in the zip, so they stay as they are.

To remove the game, delete this folder.


Licences
--------

The port's own code is under the MIT licence (LICENSE.txt). The runtime it is
built on is PS2Recomp, under the GNU General Public License version 3, which
is therefore the licence of this program as a whole. Its sources are at
https://github.com/soyjxck/dod2-recomp and https://github.com/soyjxck/PS2Recomp.
THIRD_PARTY_NOTICES.txt lists the other software in this package; the licence
texts are in the "licenses" folder.

Drakengard 2 is a trademark of Square Enix. This project is not affiliated with
or endorsed by Square Enix or Sony Interactive Entertainment.
