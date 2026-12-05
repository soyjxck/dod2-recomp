#!/usr/bin/env python3
"""Write the game's list of achievements: achievements/list.json, which the
build puts into the program (CMakeLists.txt), and docs/ACHIEVEMENTS.md, the
same list as a table to read.

    python tools/make_achievements.py            both files, in this tree
    python tools/make_achievements.py --proof <file>
                                                 the list with every entry on and
                                                 the entries of PROOF added, for a
                                                 test run (PS2X_ACHIEVEMENT_LIST)

The list is made here and not written by hand: change this file and run it
again. A rule is in RetroAchievements' syntax, as rcheevos reads it; the
runtime's runtime/ps2_achievements.h says what a list is and how it is
checked. docs/ACHIEVEMENTS.md says where each number comes from.

Every rule is a change seen in one vertical blank ("was 2 and is now 200")
and ends with the same guard, GUARD below: the play time went up by at most
30 frames since the vertical blank before. A save that is loaded, and a new
game, move the play time by more or back in the same call that changes the
rest, so neither unlocks anything.

An entry is on when its kind of rule has been seen to fire in the running
game at the right moment, once, and not when a save is loaded (KINDS says
which, and the run that showed it). The others stay in the list, off, with
the reason: PS2X_ACHIEVEMENTS_ALL=1 turns them on for a run that tries them,
and DRAKENGARD2_ACHIEVEMENT_WATCH=1 says what the game does to the words
their rules read.
"""
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

S = 0x578FC8
STEP = S + 0x1C4              # 19 rows of 6 halfwords: the story scripts' step table
CHAPTER = S + 0x312           # byte: the story's chapter id
FLAGS = S + 0x328             # word: endings seen
PLAY = 0x4C3FD4               # word: play time in frames
KILLS = 0x4C3FD8              # word: kills, all missions
MKILLS = 0x4C37AC             # word: kills, this mission
ITEM = 0x4C3BA8               # 12-byte records per weapon id: owned, experience, level - 1
LEVEL = 0x4C3B74              # words: level - 1 of Nowe and the others
MISSION = 0x565D94            # the running mission script's name, a C string ("m_g01005")
MCLOCK = 0x4C37C8             # word: the mission's clock, in frames
GAUGE = 0x57521C              # float: the health gauge, 100 when full

# No save was loaded and no new game begun in this vertical blank.
GUARD = 'B:d0xX%08x_0xX%08x<=30' % (PLAY, PLAY)

# The kinds of rule: is it on, and the run that showed it firing (or why it is off).
KINDS = {
    'verse': (True,
        "The opening mission's entry and Verse 1's fire once each in the bot's runs of Chapter 1, in the "
        "vertical blank the story's step moves on (after the results screen and the scenes that close the "
        'verse, before the save question); loading either save made there fires nothing. The other '
        "verses' numbers are read from the story scripts."),
    'chapter': (False,
        "The story's chapter byte (0x005792DA) has not been seen to change in a run: its values are read "
        'from the story scripts.'),
    'ending': (False,
        'No run has reached an ending: the bits of 0x005792F0 are read from the story scripts.'),
    'weapon level': (True,
        "Nowe's Long Sword: its record's level word goes 0 to 1 at a kill in the bot's run of Verse 1, "
        'where a rule of this kind for level 2 fires, and with its experience raised by a poke the game '
        'takes it from 0 to 3 at the next kill and shows "Lv. 4": the entry fires there, once. Several '
        'levels can come in one vertical blank, so the rule is "below 3, now 3". The other 70 records are '
        "the same code; their order is the order of the game's weapon names, which the four weapons the "
        'scripts give bear out.'),
    'weapons owned': (False,
        'No second weapon has been had in a run (the first is given at the end of Chapter 1, Verse 3, a '
        'mission the bot does not play): the count has not been seen to grow.'),
    'weapons at level 4': (True,
        "With four other records' levels set by a poke, the game's own raising of Nowe's Long Sword to "
        'level 4 takes the count from 4 to 5 and the entry for five fires.'),
    'level': (True,
        "Nowe's level word goes 0 to 1 at a kill in the bot's run of Verse 1, where a rule of this kind "
        'for level 2 fires, and with his experience raised by a poke the game takes it to 98 at the next '
        'kill: level 99 is the highest. The three entries fire there, once each; the rule is "below, now '
        'at or above".'),
    'kills': (True,
        "The total grows by a mission's kills as its results screen is left: rules of this kind for 1 and "
        "for 20 fire there in the bot's runs, once, and not when a save with more is loaded. The numbers "
        '1000, 5000 and 10000 are ours.'),
    'mission kills': (False,
        "A rule of this kind fires in the bot's run of Verse 1 (ten kills in its battle), and Verse 3 is "
        'the mission m_g01030. Not known: that it holds 188 enemies, and where the game keeps the '
        'difficulty the unofficial set asks for.'),
    'unhurt': (False,
        "Not seen to hold: with the bot's health put back as it falls the entry did not fire, as it "
        "should not, and no run without a hit was to be had. What the gauge and the mission's clock do is "
        'not understood well enough.'),
    'free expedition': (False,
        "The bot did not clear the Grand Shrine's expedition in 900 seconds of a run: no clearing has "
        'been seen.'),
}

GROUPS = [('story', 'The Story'), ('endings', 'Endings'), ('weapons', 'Weapons'), ('growth', 'Nowe'), ('kills', 'Kills'),
          ('challenges', 'Challenges'), ('extras', 'Free Expeditions')]


def step(row, col):
    return STEP + 2 * (row * 6 + col)


def step_rule(row, col, lo, hi, nxt):
    a = step(row, col)
    cond = ['0x %08x=%d' % (a, nxt)]
    if lo == hi:
        cond.append('d0x %08x=%d' % (a, lo))
    else:
        cond.append('d0x %08x>=%d' % (a, lo))
        cond.append('d0x %08x<=%d' % (a, hi))
    cond.append(GUARD)
    return '_'.join(cond)


def name_words(name):
    b = name.encode('ascii')
    assert len(b) == 8
    return int.from_bytes(b[:4], 'little'), int.from_bytes(b[4:], 'little')


def in_mission(name):
    w0, w1 = name_words(name)
    return '0xX%08x=%d_0xX%08x=%d' % (MISSION, w0, MISSION + 4, w1)


# The count now and the count a vertical blank ago: two sums over the 71 weapon records. Every record
# is a term added to the sum (with a third of it taken, for the levels: 3 is level 4), and the sum is
# then compared by way of a 0 that is added last: a term cannot be divided and compared at once.
def count_rule(offset, divide, n):
    suffix = '/3' if divide else ''
    now = '_'.join('A:0xX%08x%s' % (ITEM + 12 * i + offset, suffix) for i in range(71))
    before = '_'.join('A:d0xX%08x%s' % (ITEM + 12 * i + offset, suffix) for i in range(71))
    return '%s_M:0>=%d_%s_0<%d_%s' % (now, n, before, n, GUARD)


# One hit when the mission begins (its clock between 1 and 120 frames while its script is the one
# running); the hit is taken away when the gauge falls during that mission; the verse's step must
# then be taken with the hit still held.
def unhurt_rule(mission, row, col, lo, hi, nxt):
    w0, w1 = name_words(mission)
    begun = 'N:0xX%08x>0_N:0xX%08x<=120_N:0xX%08x=%d_0xX%08x=%d.1.' % (MCLOCK, MCLOCK, MISSION, w0, MISSION + 4, w1)
    hurt = 'N:0xX%08x=%d_R:fF%08x<dfF%08x' % (MISSION + 4, w1, GAUGE, GAUGE)
    return '%s_%s_%s' % (begun, hurt, step_rule(row, col, lo, hi, nxt))


# The weapons' names are the game's own (item.bin), a name's number its id.
WEAPONS = """Nowe's Sword|Oror's Falconblade|Oror's Lionblade|Savior Blade|Evil's Bronze Blade|Thief's Secret|Moonlit Beauty|Sealknife: Calamitous Strings|Mage's Promise|Kingsblood|Carrion-maker|Deathdance|Maiden's Kris|Glory's Bane|Writheheart|Hunter's Joy|Flamberge|Scream|Hero's Knife|Nowe's Long Sword|Sealblade: Calamitous Melody|Pitch Black|Calf-carver|Bloody Fang|Silver Butterfly|Sealblade: Calamitous Verse|Union|Injustice|Caim's Sword|Moonfire|Takamasa|Skald's Song|Nobuyoshi|Slaughterism|Soldier's Sword|Guard's Sword|Sealaxe: Calamitous Rhythm|Captured Goddess|Inuart's Long Sword|Manah's Staff|Knights of the Seal's Curse Staff|Sealstaff: Calamitous Sonnet|Monk's Red Staff|Phoenix Curse|Northern Siren|Yaha's Staff|Dream Blossom|Wisdom|Magi's Sorrow|Edacious|Philosopher's Staff|Eris's Spear|Sealspear: Calamitous Dance|Falcon's Pinion|Hanch's Spear|Robber King|Widow's Death|Victor's Spoils|Apostate's Misery|Sorrowborn|Ozymandia's Might|Tower of Warning|Urick's Axe|Sealaxe: Calamitous Rhythm|Zhangpo's Axe|Broken Iron|Crimson Hood|Poisontongue|Executioner's Song|Foul Blade|Mourning Thorn""".split('|')
assert len(WEAPONS) == 71

CHAPTERS = {1: 'Premonition', 2: 'Gaia', 3: 'Disillusionment', 4: 'Escape', 5: 'An Ally', 6: 'Dark Clouds',
            7: 'Lamentation', 8: 'Rule By Force', 9: 'Resurrection', 10: 'Destruction', 11: 'Myth', 12: "World's End"}

# chapter, verse (0 = the opening before Verse 1), row and column of the step table, the column's
# values before, its value after, what the verse's last step runs
VERSES = [
    (1, 0, 1, 2, 2, 2, 200, 'e01011 g01005'),
    (1, 1, 1, 1, 3, 5, 300, 'e01010 g01010 e01050'),
    (1, 2, 1, 0, 7, 7, 100, 'a01020'),
    (1, 3, 1, 3, 1, 8, 9, 'g01030'),
    (1, 4, 1, 3, 10, 13, 400, 'g01040 e01120 e7a1a0 e01140'),
    (2, 1, 2, 0, 2, 2, 12, 'a02010'),
    (2, 2, 2, 1, 3, 3, 200, 'g02020'),
    (2, 3, 2, 2, 7, 7, 8, 'g02030'),
    (2, 4, 2, 2, 9, 9, 10, 'g02040'),
    (2, 5, 2, 2, 11, 11, 300, 'g02050'),
    (2, 6, 2, 0, 15, 15, 100, 'a02060'),
    (2, 7, 2, 3, 17, 17, 400, 'g02070 e02235'),
    (3, 1, 3, 2, 3, 3, 200, 'g03010 e7a1a3'),
    (3, 2, 3, 0, 6, 6, 100, 'a03020'),
    (3, 3, 17, 3, 3, 4, 400, 'g7b200 e7b003'),
    (4, 1, 4, 0, 2, 2, 8, 'a04010'),
    (4, 2, 4, 1, 3, 3, 4, 'g04020'),
    (4, 3, 4, 1, 5, 6, 7, 'g04030'),
    (4, 4, 4, 1, 7, 7, 11, 'g04040'),
    (4, 5, 4, 0, 9, 9, 100, 'a04050'),
    (4, 6, 4, 1, 11, 11, 12, 'g04060'),
    (4, 7, 4, 1, 12, 12, 13, 'g04070'),
    (4, 8, 4, 1, 14, 15, 200, 'g04080 e04210 e04220'),
    (4, 9, 18, 2, 4, 4, 300, 'g7b1a0 e7b006'),
    (5, 1, 5, 0, 2, 2, 10, 'a05010'),
    (5, 2, 5, 1, 3, 5, 6, 'g05020 e05110'),
    (5, 3, 5, 1, 7, 9, 15, 'g05030 e05140'),
    (5, 4, 5, 0, 10, 10, 100, 'a05040'),
    (5, 5, 5, 3, 11, 11, 300, 'g05050'),
    (5, 6, 5, 4, 12, 12, 13, 'g05060'),
    (5, 7, 5, 4, 14, 14, 400, 'g05070 e05210 e05211'),
    (5, 8, 5, 1, 15, 15, 200, 'g05080'),
    (6, 1, 6, 0, 2, 2, 4, 'a06010'),
    (6, 2, 6, 3, 3, 3, 400, 'g06020'),
    (6, 3, 6, 0, 4, 5, 100, 'a06030 e06090'),
    (7, 1, 7, 0, 1, 1, 4, 'a07010'),
    (7, 2, 7, 3, 3, 3, 9, 'g07020'),
    (7, 3, 7, 0, 4, 4, 8, 'a07030'),
    (7, 4, 7, 2, 5, 5, 6, 'g07040'),
    (7, 5, 7, 2, 6, 6, 7, 'g07050'),
    (7, 6, 7, 2, 7, 7, 200, 'g07060'),
    (7, 7, 7, 0, 8, 8, 100, 'a07070'),
    (7, 8, 7, 3, 9, 9, 10, 'g07080'),
    (7, 9, 7, 3, 10, 13, 400, 'e07100 g07090 e07130 e07140'),
    (8, 1, 8, 0, 2, 3, 15, 'a08010'),
    (8, 2, 8, 1, 4, 6, 7, 'g08020 e08060 e08070'),
    (8, 3, 8, 1, 8, 8, 200, 'g08030'),
    (8, 4, 8, 2, 10, 10, 13, 'g08040'),
    (8, 5, 8, 2, 11, 14, 300, 'g08050 e08150 e08151'),
    (8, 6, 8, 0, 15, 15, 100, 'a08060'),
    (9, 1, 9, 0, 1, 1, 3, 'a09010'),
    (9, 2, 9, 2, 2, 2, 5, 'g09020'),
    (9, 3, 9, 0, 4, 4, 100, 'a09030'),
    (10, 1, 10, 0, 1, 1, 100, 'a10010'),
    (10, 2, 10, 2, 5, 6, 200, 'g10020 e10060'),
    (11, 1, 11, 0, 1, 1, 2, 'a11010'),
    (11, 2, 11, 1, 5, 5, 200, 'a11030 e11090'),
    (11, 3, 11, 0, 2, 2, 3, 'a11020'),
    (11, 4, 11, 4, 8, 9, 300, 'e10030 g11040 e11130'),
    (12, 1, 12, 0, 1, 1, 9, 'a12010'),
]

# The steps whose two values a run of the game has shown: the others are read from the story scripts.
SEEN_STEPS = {(1, 0), (1, 1)}

# A chapter done: the story's chapter byte before and after.
CHAPTER_DONE = [(1, None, 2), (2, 2, 3), (3, 0x11, 4), (4, 0x12, 5), (5, 5, 6), (6, 6, 7), (7, 7, 8), (8, 8, 9),
                (9, 9, 10), (10, 10, 11), (11, 11, 12)]

# Seven titles are those of RetroAchievements' unofficial set for this game, with the owner's leave
# (ids 101, 102, 103, 150, 2019, 2051, 2401). Every other title is our own words or a plain name: a
# chapter's, a verse's number, a weapon's. None is a line of the game's dialogue or of its recaps.
THEIRS = 'RetroAchievements\' unofficial set (the title)'
VERSE_TITLES = {(1, 1): "Don't Forget. Keep Swinging Your Sword", (1, 2): 'They Will Taste My Fire',
                (1, 3): 'Advance! Advance! Cry Havoc!'}
CHAPTER_TITLES = {1: 'Proud Martyrs'}
WEAPON_TITLES = {19: 'The Ways of Men', 51: 'Insubordination'}

# For test runs only (--proof): rules of the same kinds with numbers a run of Chapter 1 reaches.
PROOF = [
    (9001, 'kills', 'Proof: one kill in all', '0xX%08x>=1_d0xX%08x<1_%s' % (KILLS, KILLS, GUARD)),
    (9002, 'kills', 'Proof: twenty kills in all', '0xX%08x>=20_d0xX%08x<20_%s' % (KILLS, KILLS, GUARD)),
    (9003, 'level', 'Proof: Nowe at level 2', '0xX%08x=1_d0xX%08x=0_%s' % (LEVEL, LEVEL, GUARD)),
    (9004, 'weapon level', 'Proof: Nowe\'s Long Sword at level 2',
     '0xX%08x=1_d0xX%08x=0_%s' % (ITEM + 12 * 19 + 8, ITEM + 12 * 19 + 8, GUARD)),
    (9005, 'mission kills', 'Proof: ten kills in the knights\' battle',
     '%s_0xX%08x>=10_d0xX%08x<10_%s' % (in_mission('m_g01010'), MKILLS, MKILLS, GUARD)),
    (9006, 'weapons owned', 'Proof: two weapons owned', count_rule(0, False, 2)),
    # the same as 9001 without the guard: only the game's word that a save was loaded keeps it from a load
    (9007, 'kills', 'Proof: one kill in all, no guard', '0xX%08x>=1_d0xX%08x<1' % (KILLS, KILLS)),
]


def entries():
    made = []

    def add(id_, kind, title, description, points, type_, trigger, group, test, seen='', source=None):
        on, reason = KINDS[kind]
        entry = {'id': id_, 'title': title, 'description': description, 'points': points, 'type': type_, 'group': group,
                 'kind': kind, 'enabled': on, 'trigger': trigger}
        if not on:
            entry['reason'] = reason
            entry['test'] = test
        if seen:
            entry['seen'] = seen
        if source:
            entry['source'] = source
        made.append(entry)

    # ---- the story, verse by verse
    for ch, v, row, col, lo, hi, nxt, runs in VERSES:
        name = CHAPTERS[ch]
        if v == 0:
            title = 'Before the First Verse'
            desc = 'Complete the opening mission of Chapter 1 "%s", the one before Verse 1.' % name
        else:
            title = VERSE_TITLES.get((ch, v), '%s: Verse %d' % (name, v))
            desc = 'Complete Chapter %d "%s", Verse %d.' % (ch, name, v)
            if (ch, v) == (3, 1):
                desc = 'Complete the opening mission of Chapter 3 "%s" and the scene that is its Verse 1.' % name
        trigger = step_rule(row, col, lo, hi, nxt)
        if (ch, v) == (12, 1):
            # the same mission opens all three forms of the chapter; what follows it differs (9, 16 or 26)
            a = step(row, col)
            trigger = '0x %08x>=9_0x %08x<=26_d0x %08x=1_%s' % (a, a, a, GUARD)
        mission = next((m for m in runs.split() if m[0] in 'ag'), runs.split()[0])
        add(ch * 100 + v, 'verse', title, desc, 5, 'progression', trigger, 'story',
            'Play the verse to its end (%s): the pop-up comes once the results screen and the scenes that close the verse '
            'are over, before the save question. Load that save from the title: no pop-up.' % mission,
            'both values seen in a run' if (ch, v) in SEEN_STEPS else '',
            THEIRS if (ch, v) in VERSE_TITLES else None)

    # ---- chapters
    for ch, before, after in CHAPTER_DONE:
        if before is None:
            trigger = '0xH%08x=%d_d0xH%08x<%d_%s' % (CHAPTER, after, CHAPTER, after, GUARD)
        else:
            trigger = '0xH%08x=%d_d0xH%08x=%d_%s' % (CHAPTER, after, CHAPTER, before, GUARD)
        add(ch * 100 + 50, 'chapter', CHAPTER_TITLES.get(ch, 'Chapter %d: %s' % (ch, CHAPTERS[ch])),
            'Complete Chapter %d "%s".' % (ch, CHAPTERS[ch]), 10, 'progression', trigger, 'story',
            'Finish the chapter\'s last verse: the byte at 0x%08X goes to 0x%X. A save from a later chapter, loaded from '
            'the title, must not fire it.' % (CHAPTER, after), '', THEIRS if ch in CHAPTER_TITLES else None)

    # ---- endings
    add(1301, 'ending', 'The First Ending', 'Finish Chapter 12 "World\'s End" for the first time and see the first ending.', 25,
        'win_condition', '0xM%08x=1_d0xM%08x=0_%s' % (FLAGS, FLAGS, GUARD), 'endings',
        'Finish the game once: bit 0 of 0x%08X is set by the chapter script after the last movie. Load a cleared save '
        'from the title: no pop-up.' % FLAGS)
    add(1302, 'ending', 'The Second Ending', 'Finish the second play-through\'s Chapter 12 and see the second ending.', 25, '',
        '0xN%08x=1_d0xN%08x=0_%s' % (FLAGS, FLAGS, GUARD), 'endings',
        'Finish a second play-through (the script p_12b runs when the endings word is 1): bit 1 is set.')
    add(1303, 'ending', 'The Last Ending', 'Finish the third play-through\'s Chapter 12 and see the last ending.', 50, '',
        '0xO%08x=1_d0xO%08x=0_%s' % (FLAGS, FLAGS, GUARD), 'endings',
        'Finish a third play-through (p_12c): bits 3 and 2 are set, in that order, one call apart.')

    # ---- weapons: each to level 4
    for i, weapon in enumerate(WEAPONS):
        a = ITEM + 12 * i + 8
        add(2000 + i, 'weapon level', WEAPON_TITLES.get(i, 'The Whole Story: %s' % weapon), 'Raise %s to level 4.' % weapon,
            10 if i in WEAPON_TITLES else 5, '', '0xX%08x=3_d0xX%08x<3_%s' % (a, a, GUARD), 'weapons',
            'Own the weapon (item %d) and level it: the word at 0x%08X reads 3 at "WEAPON LEVEL NOW AT LV. 4".' % (i, a),
            '', THEIRS if i in WEAPON_TITLES else None)

    # ---- weapons: how many owned, how many at level 4
    for id_, n, title, points in ((2101, 10, 'A Soldier\'s Rack', 5), (2102, 25, 'An Armoury', 10),
                                  (2103, 50, 'A Collector of Sorrows', 25), (2104, 71, 'Every Blade, Rod, Spear and Axe', 50)):
        add(id_, 'weapons owned', title, 'Own %d of the 71 weapons.' % n if n < 71 else 'Own all 71 weapons.', points, '',
            count_rule(0, False, n), 'weapons',
            'A record\'s first word is 1 for a weapon owned. To see: that shops and chests set it too, and the count '
            'against the status screen\'s "Weapon COMPLETE".')
    for id_, n, title, points in ((2111, 5, 'Five Stories Told', 5), (2112, 20, 'Twenty Stories Told', 10),
                                  (2113, 40, 'Forty Stories Told', 25), (2114, 71, 'The Library of Blood', 50)):
        add(id_, 'weapons at level 4', title, 'Raise %d weapons to level 4.' % n if n < 71 else 'Raise all 71 weapons to level 4.',
            points, '', count_rule(8, True, n), 'weapons',
            'The level word is 0 to 3, so a third of it is 1 only at level 4, and the sum is the count: to see, one '
            'weapon at level 4 that reads 3.')

    # ---- Nowe's level
    for id_, n, title, points in ((2201, 10, 'Squire No More', 5), (2202, 20, 'Knight of No Order', 10),
                                  (2203, 30, 'Dragon-Raised', 25)):
        add(id_, 'level', title, 'Raise Nowe to level %d.' % n, points, '',
            '0xX%08x>=%d_d0xX%08x<%d_%s' % (LEVEL, n - 1, LEVEL, n - 1, GUARD), 'growth',
            'The word is Nowe\'s level less one. To find: the highest level; an entry above it must go.')

    # ---- kills
    for id_, n, title, points in ((2301, 1000, 'A Thousand Cuts', 5), (2302, 5000, 'Five Thousand Graves', 10),
                                  (2303, 10000, 'Ten Thousand Regrets', 25)):
        add(id_, 'kills', title, 'Kill %d enemies in all (the status screen\'s ALL KILL).' % n, points, '',
            '0xX%08x>=%d_d0xX%08x<%d_%s' % (KILLS, n, KILLS, n, GUARD), 'kills',
            'The results screen adds a mission\'s kills to the total: the pop-up comes there.')

    # ---- a mission's kills
    add(2401, 'mission kills', 'The Love of the Gods: I', 'Kill 188 enemies in Chapter 1 "Premonition", Verse 3.', 10, '',
        '%s_0xX%08x>=188_d0xX%08x<188_%s' % (in_mission('m_g01030'), MKILLS, MKILLS, GUARD), 'challenges',
        'To find: that the mission (m_g01030, flown on the dragon) holds 188 enemies and counts them in this word. The '
        'unofficial set asks for the CHALLENGE difficulty, and where the game keeps the difficulty is not known.', '',
        THEIRS)

    # ---- unhurt
    add(2402, 'unhurt', 'Not a Scratch on the Squire',
        'Complete Chapter 1 "Premonition", Verse 1 without the health gauge going down in its battle.', 10, '',
        unhurt_rule('m_g01010', 1, 1, 3, 5, 300), 'challenges',
        'To see: that the gauge (the float at 0x%08X) falls only on a hit, and not while a mission\'s first seconds draw it; '
        'that the mission\'s clock (0x%08X) starts from 0 at each start and retry.' % (GAUGE, MCLOCK))
    add(2403, 'unhurt', 'Untouched Sky',
        'Complete Chapter 1 "Premonition", Verse 2 on the dragon without the health gauge going down.', 10, '',
        unhurt_rule('m_a01020', 1, 0, 7, 7, 100), 'challenges',
        'As the entry before; and that the same gauge is the dragon\'s in the air.')

    # ---- a free expedition
    add(2501, 'free expedition', 'Off the Path', 'Clear a free expedition on the ground.', 5, '',
        '0xX%08x=%d_0xX%08x>d0xX%08x_%s' % (MISSION, int.from_bytes(b'm_g9', 'little'), KILLS, KILLS, GUARD), 'extras',
        'Clear the Grand Shrine\'s expedition (m_g9a1a0) with a kill or more: the results screen adds the kills to the '
        'total while the name still reads m_g9...')
    return made


def document(made):
    return {
        'game': 'Drakengard 2 (USA, SLUS-21373)',
        'console': 'ps2',
        'about': 'Made by tools/make_achievements.py: change that, not this. "trigger" is a rule in RetroAchievements\' '
                 'syntax on PlayStation 2 main memory, the guest address itself. An entry with "enabled": false is '
                 'neither checked nor shown; "reason" says why and "test" what a run must show before it is turned on.',
        'guard': GUARD,
        'groups': [{'id': key, 'title': title} for key, title in GROUPS],
        'achievements': made,
    }


def table(made):
    on = [e for e in made if e['enabled']]
    lines = ['# The achievements, entry by entry', '',
             'Made by `tools/make_achievements.py` with `achievements/list.json`, which the program carries: change the',
             'script and run it again. [TECHNICAL.md](TECHNICAL.md) says how the rules are checked, and',
             '[DEBUGGING.md](DEBUGGING.md) how one is tried against the game.', '',
             '%d entries, %d points; %d of them are on (%d points). An entry is on when its kind of rule has been seen'
             % (len(made), sum(e['points'] for e in made), len(on), sum(e['points'] for e in on)),
             'to fire in the running game at the right moment, once, and not when a save is loaded. The others are in the',
             'list, neither checked nor shown, until a run has shown as much for theirs.', '',
             'Every rule ends with the same guard, `%s`: the play time (frames, `0x%08X`) went up by' % (GUARD, PLAY),
             'at most 30 since the vertical blank before.', '',
             'Seven titles are those of RetroAchievements\' unofficial set for the game, taken with the owner\'s leave:',
             'ids 101, 102, 103, 150, 2019, 2051 and 2401. Every other title is the port\'s own words or a plain name, a',
             'chapter\'s, a verse\'s number, a weapon\'s.', '',
             '| kind of rule | entries | on | what a run showed, or why it is off |', '| --- | --- | --- | --- |']
    for kind, (is_on, reason) in KINDS.items():
        count = sum(1 for e in made if e['kind'] == kind)
        lines.append('| %s | %d | %s | %s |' % (kind, count, 'yes' if is_on else 'no', reason))
    lines.append('')
    for key, head in GROUPS:
        part = [e for e in made if e['group'] == key]
        if not part:
            continue
        lines += ['## %s (%d entries, %d points)' % (head, len(part), sum(e['points'] for e in part)), '',
                  '| id | title | description | points | on | rule |', '| --- | --- | --- | --- | --- | --- |']
        for e in part:
            rule = e['trigger']
            rule = ('(two sums over the 71 weapon records and the guard: %d characters, in the list)' % len(rule)
                    if len(rule) > 260 else '`%s`' % rule)
            lines.append('| %d | %s | %s | %d | %s | %s |' % (e['id'], e['title'], e['description'], e['points'],
                                                              'yes' if e['enabled'] else 'no', rule))
        lines.append('')
    return '\n'.join(lines)


def main():
    made = entries()
    ids = [e['id'] for e in made]
    assert len(ids) == len(set(ids))
    if len(sys.argv) == 3 and sys.argv[1] == '--proof':
        for e in made:
            e['enabled'] = True
        for id_, kind, title, trigger in PROOF:
            made.append({'id': id_, 'title': title, 'description': 'A test run\'s entry: the same kind of rule as "%s".' % kind,
                         'points': 0, 'type': '', 'group': 'extras', 'kind': kind, 'enabled': True, 'trigger': trigger})
        with open(sys.argv[2], 'w', encoding='utf-8', newline='\n') as out:
            json.dump(document(made), out, indent=1, ensure_ascii=False)
            out.write('\n')
        print(len(made), 'entries, all on, in', sys.argv[2])
        return
    os.makedirs(os.path.join(ROOT, 'achievements'), exist_ok=True)
    with open(os.path.join(ROOT, 'achievements', 'list.json'), 'w', encoding='utf-8', newline='\n') as out:
        json.dump(document(made), out, indent=1, ensure_ascii=False)
        out.write('\n')
    with open(os.path.join(ROOT, 'docs', 'ACHIEVEMENTS.md'), 'w', encoding='utf-8', newline='\n') as out:
        out.write(table(made))
    on = [e for e in made if e['enabled']]
    print('%d entries, %d points; %d on, %d points' % (len(made), sum(e['points'] for e in made), len(on),
                                                       sum(e['points'] for e in on)))


main()
