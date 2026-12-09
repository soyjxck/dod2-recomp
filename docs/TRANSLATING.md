# Translating the launcher, the setup and the settings menu

The launcher (Play, Settings, Achievements, Game Files, Credits), the setup
that installs the game, the settings menu inside the game (F2) and the note
that slides in when an achievement is unlocked can speak any language that
is written with Latin, Cyrillic or Greek letters. A translation is two
text files, and you can try it with a release you have downloaded: nothing
has to be built.

Russian, Spanish and French are in the repositories (`lang/ru.po`,
`lang/es.po`, `lang/fr.po`, here and in the runtime's). They are first
versions, and most of their text has not been read by a native speaker:

- Of their some 450 sentences, about 170 are word for word sentences of
  [Drakengard 3 Recompiled](https://github.com/soyjxck/dod3-recomp)'s
  launcher, and their translations were taken from that port's catalogues.
  Of those, the Russian has been proofread by a native speaker,
  [ASODEX-Project](https://github.com/ASODEX-Project); the Spanish and the
  French have not.
- The other 280 or so are new here, in all three languages: what is said
  about the PlayStation 2 disc, this game's settings and the runtime's, the
  keys' names, the menu in the game, the achievements' panel and note, and
  the undub's install and its patch. They follow
  the first group's words, and nobody whose language it is has checked them.

A correction is as welcome as a new language, and is made the same way, by
editing the file.

What this covers: every sentence of those windows and of that menu, the
messages of the install (why a disc was refused, what went wrong) included,
and what `drakengard2 --check`, `--install`, `--prepare` and `--patch`
answer. What it
does not: the game itself (its text and its menus are the disc's, in
English), the few button names the game writes into its own lines, the
achievements' own titles and descriptions (below), the release notes the
Update panel shows, `--help`, and the log.

## The two lists

The launcher, the setup and the settings menu are a library that other
ports share, so the text is in two places:

| | The list of every string | The translations |
|---|---|---|
| The library's: the launcher, the setup, the settings every port has | [`lang/ps2x.pot`](https://github.com/soyjxck/PS2Recomp/blob/main/lang/ps2x.pot) in soyjxck/PS2Recomp (here: `PS2Recomp/lang/`) | `lang/<code>.po` there |
| This game's own: its settings (Widescreen, HUD, Button Prompts, Voices, the cheats ...), its credits and the undub's lines in the setup | [`lang/drakengard2.pot`](../lang/drakengard2.pot) | [`lang/<code>.po`](../lang) |

A language is the two files of one name. A string both would have (On, Off,
Graphics) is in the library's list only, and a translation of the library's
list serves every port built on it.

## Starting a translation

1. Take the two `.pot` files and save a copy of each named after your
   language's code: `de.po`, `pt-BR.po`. They are gettext catalogues:
   [Poedit](https://poedit.net) opens them (File > New from POT/PO file), and
   so does any text editor, as UTF-8.
2. In the header at the top of each, set `Language:` to the code and
   `Plural-Forms:` to your language's rule. Poedit fills both in; by hand,
   the rules are in
   [gettext's manual](https://www.gnu.org/software/gettext/manual/html_node/Plural-forms.html).
   Russian's, for example:

   ```
   "Language: ru\n"
   "Plural-Forms: nplurals=3; plural=(n%10==1 && n%100!=11 ? 0 : n%10>=2 && n%10<=4 && (n%100<10 || n%100>=20) ? 1 : 2);\n"
   ```

   With the source and Python at hand, `python PS2Recomp/tools/lang.py new de`
   and `python PS2Recomp/tools/lang.py new de --game .` write the two files
   with both set.
3. Translate each `msgstr`. One left empty stays in English, so a
   translation can be tried long before it is finished.

## Trying it

A release has a folder named `lang` beside `drakengard2.exe`, with the
library's catalogues in `lang/ps2x` and the game's in `lang/drakengard2`.
Put your two files there under your language's code (`lang/ps2x/de.po`,
`lang/drakengard2/de.po`); to correct a language that is there, edit its two
files. Start the game: your language is in the list the first start shows,
and in Settings > System > Interface Language after that; or write
`language = de` under `[launcher]` in `settings.ini`. The files are read
again at each start. The setup uses the same language (`drakengard2.exe
--setup` opens it on an installed game), and so does the settings menu in
the game.

A `<code>.po` in `lang` itself is read before those in the two folders: what
it translates wins over them, and one file may hold entries of both lists.

## The entries

```
#: ps2xLauncher/src/ui/setup.cpp
msgid "Needs {1}; {2} free on the drive."
msgstr "Нужно {1}; на диске свободно {2}."
```

- `{1}`, `{2}` ... stand for something filled in when the sentence is shown
  (a size, a name, a key). Keep each one; put them where your language
  wants them, in any order.
- An entry with `msgid_plural` depends on a count and has one `msgstr[n]`
  per plural form of your language, in the order of its `Plural-Forms` rule:

  ```
  msgid "{1} point"
  msgid_plural "{1} points"
  msgstr[0] "{1} очко"
  msgstr[1] "{1} очка"
  msgstr[2] "{1} очков"
  ```

  A note above such an entry says which number the form goes by where it
  has two (`{1} of {2} points` goes by `{2}`).
- `msgctxt` tells two uses of the same English apart: `Install` is a button,
  `Install` with the context `heading` is the name of a step and of a page.
- The entry with the context `language` and the text `English`, in the
  library's list, is not to be translated as a word: give your language's
  own name there (`Русский`, `Deutsch`). It is what the list of languages
  shows, and a language is in that list once this entry is filled in.
- `#:` says which source file a string is from, `#.` is a note for you.
- An entry marked `#, fuzzy` (Poedit's "needs work") is not used: it shows
  in English until the mark is removed.
- File names, and names the player types or sees elsewhere, stay as they
  are: `settings.ini`, `SYSTEM.CNF`, `.iso`, `SLUS-21373`, `--launcher`,
  `THIRD_PARTY_NOTICES.txt`, the licences' names. Where a sentence names a
  button or a page ("with Add Folder", "Update, at the bottom"), use the
  words you gave that button or page.
- A key is named as your keyboards have it (`Entrée`, `Mayús`); L1, R1, F2
  and the like stay.
- Text that ends with `...` or a space keeps it, and so does text that
  begins with a space.

Buttons, the Settings' lines and the cards grow with their text. Some places
have less room: the menu on the left, the tabs, the small labels at the
right of a card, the names of the pad's buttons and of keys on the Controls
page, and in the game's menu the line of keys at its foot and the "(next
start)" mark. What does not fit there is cut with "..." or drawn smaller, so
keep those short, and look at each page once in the window at the size it
opens at, 1280x720, and once made narrower.

## The achievements' own text

The Achievements panel of the launcher and the note in the game are
translated: their headings, the counts and the points, Locked and Unlocked,
the dates. The achievements themselves are not. Their 163 titles and
descriptions, and the seven headings they are listed under, come from
[`achievements/list.json`](../achievements/list.json), which
`tools/make_achievements.py` writes, and that list has one language,
English: it is shown as it is whatever the launcher speaks. So is the title
that is written to `achievements.json` when one is unlocked.

A translator could take them on later, and the same catalogues could carry
them. The panel and the note would look a title up where they draw it, as
every other sentence is looked up, and show the English where a catalogue
has no line for it; `PS2Recomp/tools/lang.py --game` would read the titles,
descriptions and headings out of `list.json` into `lang/drakengard2.pot`,
some 330 entries beside the 56 that are there. Neither is built: the list is
still growing (22 of its entries are not switched on yet), and it is nearly
as much text as everything else here together. Open an issue first if you
would do it.

## Sending it

Open a pull request here that adds or changes `lang/<code>.po`, and one at
[soyjxck/PS2Recomp](https://github.com/soyjxck/PS2Recomp) for the library's
file; or attach both files to an
[issue](https://github.com/soyjxck/dod2-recomp/issues) here. They go into
the next release, and the language is then chosen by itself on a system set
to it.

When a later release adds or changes strings, the files in the repositories
are brought up to date with them (the new ones empty, the changed ones too:
they show in English until translated); an update of the translation is
welcome the same way.

## Writing systems

The launcher's and the setup's typeface, Inter, has Latin, Cyrillic and
Greek. The menu in the game is drawn with a typeface of the system's (Segoe
UI on Windows), which has the same three. A translation in another script
(Chinese, Japanese, Korean, Arabic, Hebrew, Thai ...) needs a typeface added
for it, and the last three need text laid out in ways the windows do not do
yet: open an issue first.

## For changes to the source

A sentence the launcher, the setup or the settings menu shows goes through
`runtime/ps2_lang.h` of the runtime: `tr("...")`, `trf("... {1} ...", value)`
for one with parts filled in, `trnf(n, "{1} file", "{1} files", n)` for one
that depends on a count, `trc("context", "...")` where the same English is
two things. The game's own text is only handed over, in `src/settings_rows.cpp`
(the lines it adds to the settings) and `src/main.cpp` (its name, its
credits and the undub's lines in the setup): it is marked there with
`TR_NOOP("...")`, and the library looks it
up where it shows it. A sentence is one string: it is not joined from
translated pieces.

`python PS2Recomp/tools/lang.py update --game .` writes `lang/drakengard2.pot`
again from those marks and brings every `lang/*.po` in line; without
`--game .` it does the same for the library's list in `PS2Recomp/lang`, from
the library's sources. `python PS2Recomp/tools/lang.py check --game .` (and
without `--game .`) fails when that has not been done, or when a translation
has other placeholders than its English, and lists what is not translated
yet; `tools/package_win.sh` runs both before it makes a release.

`python PS2Recomp/tools/lang.py pseudo <folder>/qps.po` (and the same with
`--game .`, into another folder) writes a made-up translation of every
string for tests: with `PS2X_UI_LANGUAGE=qps`, anything still in plain
English on a page was not marked, and `PS2X_UI_LANGUAGE_LOG=1` lists those
strings in the log. The build copies the two `lang` folders beside the
program it links, as a package has them; a run started by the tools reads
the two trees' own folders instead (`tools/game_env.sh` sets `PS2X_LANG_DIR`
to them), so that an edit shows at the next start. `docs/DEBUGGING.md` has
the hidden window that saves a page of the launcher as a picture.
