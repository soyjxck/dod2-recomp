# The achievements, entry by entry

Made by `tools/make_achievements.py` with `achievements/list.json`, which the program carries: change the
script and run it again. [TECHNICAL.md](TECHNICAL.md) says how the rules are checked, and
[DEBUGGING.md](DEBUGGING.md) how one is tried against the game.

163 entries, 1170 points; 141 of them are on (835 points). An entry is on when its kind of rule has been seen
to fire in the running game at the right moment, once, and not when a save is loaded. The others are in the
list, neither checked nor shown, until a run has shown as much for theirs.

Every rule ends with the same guard, `B:d0xX004c3fd4_0xX004c3fd4<=30`: the play time (frames, `0x004C3FD4`) went up by
at most 30 since the vertical blank before.

Seven titles are those of RetroAchievements' unofficial set for the game, taken with the owner's leave:
ids 101, 102, 103, 150, 2019, 2051 and 2401. Every other title is the port's own words or a plain name, a
chapter's, a verse's number, a weapon's.

| kind of rule | entries | on | what a run showed, or why it is off |
| --- | --- | --- | --- |
| verse | 60 | yes | The opening mission's entry and Verse 1's fire once each in the bot's runs of Chapter 1, in the vertical blank the story's step moves on (after the results screen and the scenes that close the verse, before the save question); loading either save made there fires nothing. The other verses' numbers are read from the story scripts. |
| chapter | 11 | no | The story's chapter byte (0x005792DA) has not been seen to change in a run: its values are read from the story scripts. |
| ending | 3 | no | No run has reached an ending: the bits of 0x005792F0 are read from the story scripts. |
| weapon level | 71 | yes | Nowe's Long Sword: its record's level word goes 0 to 1 at a kill in the bot's run of Verse 1, where a rule of this kind for level 2 fires, and with its experience raised by a poke the game takes it from 0 to 3 at the next kill and shows "Lv. 4": the entry fires there, once. Several levels can come in one vertical blank, so the rule is "below 3, now 3". The other 70 records are the same code; their order is the order of the game's weapon names, which the four weapons the scripts give bear out. |
| weapons owned | 4 | no | No second weapon has been had in a run (the first is given at the end of Chapter 1, Verse 3, a mission the bot does not play): the count has not been seen to grow. |
| weapons at level 4 | 4 | yes | With four other records' levels set by a poke, the game's own raising of Nowe's Long Sword to level 4 takes the count from 4 to 5 and the entry for five fires. |
| level | 3 | yes | Nowe's level word goes 0 to 1 at a kill in the bot's run of Verse 1, where a rule of this kind for level 2 fires, and with his experience raised by a poke the game takes it to 98 at the next kill: level 99 is the highest. The three entries fire there, once each; the rule is "below, now at or above". |
| kills | 3 | yes | The total grows by a mission's kills as its results screen is left: rules of this kind for 1 and for 20 fire there in the bot's runs, once, and not when a save with more is loaded. The numbers 1000, 5000 and 10000 are ours. |
| mission kills | 1 | no | A rule of this kind fires in the bot's run of Verse 1 (ten kills in its battle), and Verse 3 is the mission m_g01030. Not known: that it holds 188 enemies, and where the game keeps the difficulty the unofficial set asks for. |
| unhurt | 2 | no | Not seen to hold: with the bot's health put back as it falls the entry did not fire, as it should not, and no run without a hit was to be had. What the gauge and the mission's clock do is not understood well enough. |
| free expedition | 1 | no | The bot did not clear the Grand Shrine's expedition in 900 seconds of a run: no clearing has been seen. |

## The Story (71 entries, 410 points)

| id | title | description | points | on | rule |
| --- | --- | --- | --- | --- | --- |
| 100 | Before the First Verse | Complete the opening mission of Chapter 1 "Premonition", the one before Verse 1. | 5 | yes | `0x 0057919c=200_d0x 0057919c=2_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 101 | Don't Forget. Keep Swinging Your Sword | Complete Chapter 1 "Premonition", Verse 1. | 5 | yes | `0x 0057919a=300_d0x 0057919a>=3_d0x 0057919a<=5_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 102 | They Will Taste My Fire | Complete Chapter 1 "Premonition", Verse 2. | 5 | yes | `0x 00579198=100_d0x 00579198=7_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 103 | Advance! Advance! Cry Havoc! | Complete Chapter 1 "Premonition", Verse 3. | 5 | yes | `0x 0057919e=9_d0x 0057919e>=1_d0x 0057919e<=8_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 104 | Premonition: Verse 4 | Complete Chapter 1 "Premonition", Verse 4. | 5 | yes | `0x 0057919e=400_d0x 0057919e>=10_d0x 0057919e<=13_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 201 | Gaia: Verse 1 | Complete Chapter 2 "Gaia", Verse 1. | 5 | yes | `0x 005791a4=12_d0x 005791a4=2_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 202 | Gaia: Verse 2 | Complete Chapter 2 "Gaia", Verse 2. | 5 | yes | `0x 005791a6=200_d0x 005791a6=3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 203 | Gaia: Verse 3 | Complete Chapter 2 "Gaia", Verse 3. | 5 | yes | `0x 005791a8=8_d0x 005791a8=7_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 204 | Gaia: Verse 4 | Complete Chapter 2 "Gaia", Verse 4. | 5 | yes | `0x 005791a8=10_d0x 005791a8=9_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 205 | Gaia: Verse 5 | Complete Chapter 2 "Gaia", Verse 5. | 5 | yes | `0x 005791a8=300_d0x 005791a8=11_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 206 | Gaia: Verse 6 | Complete Chapter 2 "Gaia", Verse 6. | 5 | yes | `0x 005791a4=100_d0x 005791a4=15_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 207 | Gaia: Verse 7 | Complete Chapter 2 "Gaia", Verse 7. | 5 | yes | `0x 005791aa=400_d0x 005791aa=17_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 301 | Disillusionment: Verse 1 | Complete the opening mission of Chapter 3 "Disillusionment" and the scene that is its Verse 1. | 5 | yes | `0x 005791b4=200_d0x 005791b4=3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 302 | Disillusionment: Verse 2 | Complete Chapter 3 "Disillusionment", Verse 2. | 5 | yes | `0x 005791b0=100_d0x 005791b0=6_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 303 | Disillusionment: Verse 3 | Complete Chapter 3 "Disillusionment", Verse 3. | 5 | yes | `0x 0057925e=400_d0x 0057925e>=3_d0x 0057925e<=4_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 401 | Escape: Verse 1 | Complete Chapter 4 "Escape", Verse 1. | 5 | yes | `0x 005791bc=8_d0x 005791bc=2_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 402 | Escape: Verse 2 | Complete Chapter 4 "Escape", Verse 2. | 5 | yes | `0x 005791be=4_d0x 005791be=3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 403 | Escape: Verse 3 | Complete Chapter 4 "Escape", Verse 3. | 5 | yes | `0x 005791be=7_d0x 005791be>=5_d0x 005791be<=6_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 404 | Escape: Verse 4 | Complete Chapter 4 "Escape", Verse 4. | 5 | yes | `0x 005791be=11_d0x 005791be=7_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 405 | Escape: Verse 5 | Complete Chapter 4 "Escape", Verse 5. | 5 | yes | `0x 005791bc=100_d0x 005791bc=9_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 406 | Escape: Verse 6 | Complete Chapter 4 "Escape", Verse 6. | 5 | yes | `0x 005791be=12_d0x 005791be=11_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 407 | Escape: Verse 7 | Complete Chapter 4 "Escape", Verse 7. | 5 | yes | `0x 005791be=13_d0x 005791be=12_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 408 | Escape: Verse 8 | Complete Chapter 4 "Escape", Verse 8. | 5 | yes | `0x 005791be=200_d0x 005791be>=14_d0x 005791be<=15_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 409 | Escape: Verse 9 | Complete Chapter 4 "Escape", Verse 9. | 5 | yes | `0x 00579268=300_d0x 00579268=4_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 501 | An Ally: Verse 1 | Complete Chapter 5 "An Ally", Verse 1. | 5 | yes | `0x 005791c8=10_d0x 005791c8=2_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 502 | An Ally: Verse 2 | Complete Chapter 5 "An Ally", Verse 2. | 5 | yes | `0x 005791ca=6_d0x 005791ca>=3_d0x 005791ca<=5_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 503 | An Ally: Verse 3 | Complete Chapter 5 "An Ally", Verse 3. | 5 | yes | `0x 005791ca=15_d0x 005791ca>=7_d0x 005791ca<=9_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 504 | An Ally: Verse 4 | Complete Chapter 5 "An Ally", Verse 4. | 5 | yes | `0x 005791c8=100_d0x 005791c8=10_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 505 | An Ally: Verse 5 | Complete Chapter 5 "An Ally", Verse 5. | 5 | yes | `0x 005791ce=300_d0x 005791ce=11_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 506 | An Ally: Verse 6 | Complete Chapter 5 "An Ally", Verse 6. | 5 | yes | `0x 005791d0=13_d0x 005791d0=12_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 507 | An Ally: Verse 7 | Complete Chapter 5 "An Ally", Verse 7. | 5 | yes | `0x 005791d0=400_d0x 005791d0=14_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 508 | An Ally: Verse 8 | Complete Chapter 5 "An Ally", Verse 8. | 5 | yes | `0x 005791ca=200_d0x 005791ca=15_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 601 | Dark Clouds: Verse 1 | Complete Chapter 6 "Dark Clouds", Verse 1. | 5 | yes | `0x 005791d4=4_d0x 005791d4=2_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 602 | Dark Clouds: Verse 2 | Complete Chapter 6 "Dark Clouds", Verse 2. | 5 | yes | `0x 005791da=400_d0x 005791da=3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 603 | Dark Clouds: Verse 3 | Complete Chapter 6 "Dark Clouds", Verse 3. | 5 | yes | `0x 005791d4=100_d0x 005791d4>=4_d0x 005791d4<=5_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 701 | Lamentation: Verse 1 | Complete Chapter 7 "Lamentation", Verse 1. | 5 | yes | `0x 005791e0=4_d0x 005791e0=1_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 702 | Lamentation: Verse 2 | Complete Chapter 7 "Lamentation", Verse 2. | 5 | yes | `0x 005791e6=9_d0x 005791e6=3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 703 | Lamentation: Verse 3 | Complete Chapter 7 "Lamentation", Verse 3. | 5 | yes | `0x 005791e0=8_d0x 005791e0=4_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 704 | Lamentation: Verse 4 | Complete Chapter 7 "Lamentation", Verse 4. | 5 | yes | `0x 005791e4=6_d0x 005791e4=5_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 705 | Lamentation: Verse 5 | Complete Chapter 7 "Lamentation", Verse 5. | 5 | yes | `0x 005791e4=7_d0x 005791e4=6_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 706 | Lamentation: Verse 6 | Complete Chapter 7 "Lamentation", Verse 6. | 5 | yes | `0x 005791e4=200_d0x 005791e4=7_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 707 | Lamentation: Verse 7 | Complete Chapter 7 "Lamentation", Verse 7. | 5 | yes | `0x 005791e0=100_d0x 005791e0=8_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 708 | Lamentation: Verse 8 | Complete Chapter 7 "Lamentation", Verse 8. | 5 | yes | `0x 005791e6=10_d0x 005791e6=9_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 709 | Lamentation: Verse 9 | Complete Chapter 7 "Lamentation", Verse 9. | 5 | yes | `0x 005791e6=400_d0x 005791e6>=10_d0x 005791e6<=13_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 801 | Rule By Force: Verse 1 | Complete Chapter 8 "Rule By Force", Verse 1. | 5 | yes | `0x 005791ec=15_d0x 005791ec>=2_d0x 005791ec<=3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 802 | Rule By Force: Verse 2 | Complete Chapter 8 "Rule By Force", Verse 2. | 5 | yes | `0x 005791ee=7_d0x 005791ee>=4_d0x 005791ee<=6_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 803 | Rule By Force: Verse 3 | Complete Chapter 8 "Rule By Force", Verse 3. | 5 | yes | `0x 005791ee=200_d0x 005791ee=8_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 804 | Rule By Force: Verse 4 | Complete Chapter 8 "Rule By Force", Verse 4. | 5 | yes | `0x 005791f0=13_d0x 005791f0=10_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 805 | Rule By Force: Verse 5 | Complete Chapter 8 "Rule By Force", Verse 5. | 5 | yes | `0x 005791f0=300_d0x 005791f0>=11_d0x 005791f0<=14_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 806 | Rule By Force: Verse 6 | Complete Chapter 8 "Rule By Force", Verse 6. | 5 | yes | `0x 005791ec=100_d0x 005791ec=15_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 901 | Resurrection: Verse 1 | Complete Chapter 9 "Resurrection", Verse 1. | 5 | yes | `0x 005791f8=3_d0x 005791f8=1_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 902 | Resurrection: Verse 2 | Complete Chapter 9 "Resurrection", Verse 2. | 5 | yes | `0x 005791fc=5_d0x 005791fc=2_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 903 | Resurrection: Verse 3 | Complete Chapter 9 "Resurrection", Verse 3. | 5 | yes | `0x 005791f8=100_d0x 005791f8=4_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 1001 | Destruction: Verse 1 | Complete Chapter 10 "Destruction", Verse 1. | 5 | yes | `0x 00579204=100_d0x 00579204=1_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 1002 | Destruction: Verse 2 | Complete Chapter 10 "Destruction", Verse 2. | 5 | yes | `0x 00579208=200_d0x 00579208>=5_d0x 00579208<=6_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 1101 | Myth: Verse 1 | Complete Chapter 11 "Myth", Verse 1. | 5 | yes | `0x 00579210=2_d0x 00579210=1_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 1102 | Myth: Verse 2 | Complete Chapter 11 "Myth", Verse 2. | 5 | yes | `0x 00579212=200_d0x 00579212=5_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 1103 | Myth: Verse 3 | Complete Chapter 11 "Myth", Verse 3. | 5 | yes | `0x 00579210=3_d0x 00579210=2_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 1104 | Myth: Verse 4 | Complete Chapter 11 "Myth", Verse 4. | 5 | yes | `0x 00579218=300_d0x 00579218>=8_d0x 00579218<=9_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 1201 | World's End: Verse 1 | Complete Chapter 12 "World's End", Verse 1. | 5 | yes | `0x 0057921c>=9_0x 0057921c<=26_d0x 0057921c=1_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 150 | Proud Martyrs | Complete Chapter 1 "Premonition". | 10 | no | `0xH005792da=2_d0xH005792da<2_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 250 | Chapter 2: Gaia | Complete Chapter 2 "Gaia". | 10 | no | `0xH005792da=3_d0xH005792da=2_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 350 | Chapter 3: Disillusionment | Complete Chapter 3 "Disillusionment". | 10 | no | `0xH005792da=4_d0xH005792da=17_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 450 | Chapter 4: Escape | Complete Chapter 4 "Escape". | 10 | no | `0xH005792da=5_d0xH005792da=18_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 550 | Chapter 5: An Ally | Complete Chapter 5 "An Ally". | 10 | no | `0xH005792da=6_d0xH005792da=5_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 650 | Chapter 6: Dark Clouds | Complete Chapter 6 "Dark Clouds". | 10 | no | `0xH005792da=7_d0xH005792da=6_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 750 | Chapter 7: Lamentation | Complete Chapter 7 "Lamentation". | 10 | no | `0xH005792da=8_d0xH005792da=7_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 850 | Chapter 8: Rule By Force | Complete Chapter 8 "Rule By Force". | 10 | no | `0xH005792da=9_d0xH005792da=8_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 950 | Chapter 9: Resurrection | Complete Chapter 9 "Resurrection". | 10 | no | `0xH005792da=10_d0xH005792da=9_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 1050 | Chapter 10: Destruction | Complete Chapter 10 "Destruction". | 10 | no | `0xH005792da=11_d0xH005792da=10_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 1150 | Chapter 11: Myth | Complete Chapter 11 "Myth". | 10 | no | `0xH005792da=12_d0xH005792da=11_B:d0xX004c3fd4_0xX004c3fd4<=30` |

## Endings (3 entries, 100 points)

| id | title | description | points | on | rule |
| --- | --- | --- | --- | --- | --- |
| 1301 | The First Ending | Finish Chapter 12 "World's End" for the first time and see the first ending. | 25 | no | `0xM005792f0=1_d0xM005792f0=0_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 1302 | The Second Ending | Finish the second play-through's Chapter 12 and see the second ending. | 25 | no | `0xN005792f0=1_d0xN005792f0=0_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 1303 | The Last Ending | Finish the third play-through's Chapter 12 and see the last ending. | 50 | no | `0xO005792f0=1_d0xO005792f0=0_B:d0xX004c3fd4_0xX004c3fd4<=30` |

## Weapons (79 entries, 545 points)

| id | title | description | points | on | rule |
| --- | --- | --- | --- | --- | --- |
| 2000 | The Whole Story: Nowe's Sword | Raise Nowe's Sword to level 4. | 5 | yes | `0xX004c3bb0=3_d0xX004c3bb0<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2001 | The Whole Story: Oror's Falconblade | Raise Oror's Falconblade to level 4. | 5 | yes | `0xX004c3bbc=3_d0xX004c3bbc<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2002 | The Whole Story: Oror's Lionblade | Raise Oror's Lionblade to level 4. | 5 | yes | `0xX004c3bc8=3_d0xX004c3bc8<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2003 | The Whole Story: Savior Blade | Raise Savior Blade to level 4. | 5 | yes | `0xX004c3bd4=3_d0xX004c3bd4<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2004 | The Whole Story: Evil's Bronze Blade | Raise Evil's Bronze Blade to level 4. | 5 | yes | `0xX004c3be0=3_d0xX004c3be0<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2005 | The Whole Story: Thief's Secret | Raise Thief's Secret to level 4. | 5 | yes | `0xX004c3bec=3_d0xX004c3bec<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2006 | The Whole Story: Moonlit Beauty | Raise Moonlit Beauty to level 4. | 5 | yes | `0xX004c3bf8=3_d0xX004c3bf8<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2007 | The Whole Story: Sealknife: Calamitous Strings | Raise Sealknife: Calamitous Strings to level 4. | 5 | yes | `0xX004c3c04=3_d0xX004c3c04<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2008 | The Whole Story: Mage's Promise | Raise Mage's Promise to level 4. | 5 | yes | `0xX004c3c10=3_d0xX004c3c10<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2009 | The Whole Story: Kingsblood | Raise Kingsblood to level 4. | 5 | yes | `0xX004c3c1c=3_d0xX004c3c1c<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2010 | The Whole Story: Carrion-maker | Raise Carrion-maker to level 4. | 5 | yes | `0xX004c3c28=3_d0xX004c3c28<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2011 | The Whole Story: Deathdance | Raise Deathdance to level 4. | 5 | yes | `0xX004c3c34=3_d0xX004c3c34<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2012 | The Whole Story: Maiden's Kris | Raise Maiden's Kris to level 4. | 5 | yes | `0xX004c3c40=3_d0xX004c3c40<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2013 | The Whole Story: Glory's Bane | Raise Glory's Bane to level 4. | 5 | yes | `0xX004c3c4c=3_d0xX004c3c4c<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2014 | The Whole Story: Writheheart | Raise Writheheart to level 4. | 5 | yes | `0xX004c3c58=3_d0xX004c3c58<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2015 | The Whole Story: Hunter's Joy | Raise Hunter's Joy to level 4. | 5 | yes | `0xX004c3c64=3_d0xX004c3c64<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2016 | The Whole Story: Flamberge | Raise Flamberge to level 4. | 5 | yes | `0xX004c3c70=3_d0xX004c3c70<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2017 | The Whole Story: Scream | Raise Scream to level 4. | 5 | yes | `0xX004c3c7c=3_d0xX004c3c7c<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2018 | The Whole Story: Hero's Knife | Raise Hero's Knife to level 4. | 5 | yes | `0xX004c3c88=3_d0xX004c3c88<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2019 | The Ways of Men | Raise Nowe's Long Sword to level 4. | 10 | yes | `0xX004c3c94=3_d0xX004c3c94<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2020 | The Whole Story: Sealblade: Calamitous Melody | Raise Sealblade: Calamitous Melody to level 4. | 5 | yes | `0xX004c3ca0=3_d0xX004c3ca0<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2021 | The Whole Story: Pitch Black | Raise Pitch Black to level 4. | 5 | yes | `0xX004c3cac=3_d0xX004c3cac<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2022 | The Whole Story: Calf-carver | Raise Calf-carver to level 4. | 5 | yes | `0xX004c3cb8=3_d0xX004c3cb8<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2023 | The Whole Story: Bloody Fang | Raise Bloody Fang to level 4. | 5 | yes | `0xX004c3cc4=3_d0xX004c3cc4<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2024 | The Whole Story: Silver Butterfly | Raise Silver Butterfly to level 4. | 5 | yes | `0xX004c3cd0=3_d0xX004c3cd0<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2025 | The Whole Story: Sealblade: Calamitous Verse | Raise Sealblade: Calamitous Verse to level 4. | 5 | yes | `0xX004c3cdc=3_d0xX004c3cdc<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2026 | The Whole Story: Union | Raise Union to level 4. | 5 | yes | `0xX004c3ce8=3_d0xX004c3ce8<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2027 | The Whole Story: Injustice | Raise Injustice to level 4. | 5 | yes | `0xX004c3cf4=3_d0xX004c3cf4<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2028 | The Whole Story: Caim's Sword | Raise Caim's Sword to level 4. | 5 | yes | `0xX004c3d00=3_d0xX004c3d00<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2029 | The Whole Story: Moonfire | Raise Moonfire to level 4. | 5 | yes | `0xX004c3d0c=3_d0xX004c3d0c<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2030 | The Whole Story: Takamasa | Raise Takamasa to level 4. | 5 | yes | `0xX004c3d18=3_d0xX004c3d18<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2031 | The Whole Story: Skald's Song | Raise Skald's Song to level 4. | 5 | yes | `0xX004c3d24=3_d0xX004c3d24<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2032 | The Whole Story: Nobuyoshi | Raise Nobuyoshi to level 4. | 5 | yes | `0xX004c3d30=3_d0xX004c3d30<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2033 | The Whole Story: Slaughterism | Raise Slaughterism to level 4. | 5 | yes | `0xX004c3d3c=3_d0xX004c3d3c<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2034 | The Whole Story: Soldier's Sword | Raise Soldier's Sword to level 4. | 5 | yes | `0xX004c3d48=3_d0xX004c3d48<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2035 | The Whole Story: Guard's Sword | Raise Guard's Sword to level 4. | 5 | yes | `0xX004c3d54=3_d0xX004c3d54<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2036 | The Whole Story: Sealaxe: Calamitous Rhythm | Raise Sealaxe: Calamitous Rhythm to level 4. | 5 | yes | `0xX004c3d60=3_d0xX004c3d60<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2037 | The Whole Story: Captured Goddess | Raise Captured Goddess to level 4. | 5 | yes | `0xX004c3d6c=3_d0xX004c3d6c<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2038 | The Whole Story: Inuart's Long Sword | Raise Inuart's Long Sword to level 4. | 5 | yes | `0xX004c3d78=3_d0xX004c3d78<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2039 | The Whole Story: Manah's Staff | Raise Manah's Staff to level 4. | 5 | yes | `0xX004c3d84=3_d0xX004c3d84<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2040 | The Whole Story: Knights of the Seal's Curse Staff | Raise Knights of the Seal's Curse Staff to level 4. | 5 | yes | `0xX004c3d90=3_d0xX004c3d90<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2041 | The Whole Story: Sealstaff: Calamitous Sonnet | Raise Sealstaff: Calamitous Sonnet to level 4. | 5 | yes | `0xX004c3d9c=3_d0xX004c3d9c<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2042 | The Whole Story: Monk's Red Staff | Raise Monk's Red Staff to level 4. | 5 | yes | `0xX004c3da8=3_d0xX004c3da8<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2043 | The Whole Story: Phoenix Curse | Raise Phoenix Curse to level 4. | 5 | yes | `0xX004c3db4=3_d0xX004c3db4<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2044 | The Whole Story: Northern Siren | Raise Northern Siren to level 4. | 5 | yes | `0xX004c3dc0=3_d0xX004c3dc0<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2045 | The Whole Story: Yaha's Staff | Raise Yaha's Staff to level 4. | 5 | yes | `0xX004c3dcc=3_d0xX004c3dcc<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2046 | The Whole Story: Dream Blossom | Raise Dream Blossom to level 4. | 5 | yes | `0xX004c3dd8=3_d0xX004c3dd8<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2047 | The Whole Story: Wisdom | Raise Wisdom to level 4. | 5 | yes | `0xX004c3de4=3_d0xX004c3de4<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2048 | The Whole Story: Magi's Sorrow | Raise Magi's Sorrow to level 4. | 5 | yes | `0xX004c3df0=3_d0xX004c3df0<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2049 | The Whole Story: Edacious | Raise Edacious to level 4. | 5 | yes | `0xX004c3dfc=3_d0xX004c3dfc<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2050 | The Whole Story: Philosopher's Staff | Raise Philosopher's Staff to level 4. | 5 | yes | `0xX004c3e08=3_d0xX004c3e08<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2051 | Insubordination | Raise Eris's Spear to level 4. | 10 | yes | `0xX004c3e14=3_d0xX004c3e14<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2052 | The Whole Story: Sealspear: Calamitous Dance | Raise Sealspear: Calamitous Dance to level 4. | 5 | yes | `0xX004c3e20=3_d0xX004c3e20<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2053 | The Whole Story: Falcon's Pinion | Raise Falcon's Pinion to level 4. | 5 | yes | `0xX004c3e2c=3_d0xX004c3e2c<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2054 | The Whole Story: Hanch's Spear | Raise Hanch's Spear to level 4. | 5 | yes | `0xX004c3e38=3_d0xX004c3e38<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2055 | The Whole Story: Robber King | Raise Robber King to level 4. | 5 | yes | `0xX004c3e44=3_d0xX004c3e44<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2056 | The Whole Story: Widow's Death | Raise Widow's Death to level 4. | 5 | yes | `0xX004c3e50=3_d0xX004c3e50<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2057 | The Whole Story: Victor's Spoils | Raise Victor's Spoils to level 4. | 5 | yes | `0xX004c3e5c=3_d0xX004c3e5c<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2058 | The Whole Story: Apostate's Misery | Raise Apostate's Misery to level 4. | 5 | yes | `0xX004c3e68=3_d0xX004c3e68<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2059 | The Whole Story: Sorrowborn | Raise Sorrowborn to level 4. | 5 | yes | `0xX004c3e74=3_d0xX004c3e74<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2060 | The Whole Story: Ozymandia's Might | Raise Ozymandia's Might to level 4. | 5 | yes | `0xX004c3e80=3_d0xX004c3e80<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2061 | The Whole Story: Tower of Warning | Raise Tower of Warning to level 4. | 5 | yes | `0xX004c3e8c=3_d0xX004c3e8c<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2062 | The Whole Story: Urick's Axe | Raise Urick's Axe to level 4. | 5 | yes | `0xX004c3e98=3_d0xX004c3e98<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2063 | The Whole Story: Sealaxe: Calamitous Rhythm | Raise Sealaxe: Calamitous Rhythm to level 4. | 5 | yes | `0xX004c3ea4=3_d0xX004c3ea4<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2064 | The Whole Story: Zhangpo's Axe | Raise Zhangpo's Axe to level 4. | 5 | yes | `0xX004c3eb0=3_d0xX004c3eb0<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2065 | The Whole Story: Broken Iron | Raise Broken Iron to level 4. | 5 | yes | `0xX004c3ebc=3_d0xX004c3ebc<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2066 | The Whole Story: Crimson Hood | Raise Crimson Hood to level 4. | 5 | yes | `0xX004c3ec8=3_d0xX004c3ec8<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2067 | The Whole Story: Poisontongue | Raise Poisontongue to level 4. | 5 | yes | `0xX004c3ed4=3_d0xX004c3ed4<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2068 | The Whole Story: Executioner's Song | Raise Executioner's Song to level 4. | 5 | yes | `0xX004c3ee0=3_d0xX004c3ee0<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2069 | The Whole Story: Foul Blade | Raise Foul Blade to level 4. | 5 | yes | `0xX004c3eec=3_d0xX004c3eec<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2070 | The Whole Story: Mourning Thorn | Raise Mourning Thorn to level 4. | 5 | yes | `0xX004c3ef8=3_d0xX004c3ef8<3_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2101 | A Soldier's Rack | Own 10 of the 71 weapons. | 5 | no | (two sums over the 71 weapon records and the guard: 2102 characters, in the list) |
| 2102 | An Armoury | Own 25 of the 71 weapons. | 10 | no | (two sums over the 71 weapon records and the guard: 2102 characters, in the list) |
| 2103 | A Collector of Sorrows | Own 50 of the 71 weapons. | 25 | no | (two sums over the 71 weapon records and the guard: 2102 characters, in the list) |
| 2104 | Every Blade, Rod, Spear and Axe | Own all 71 weapons. | 50 | no | (two sums over the 71 weapon records and the guard: 2102 characters, in the list) |
| 2111 | Five Stories Told | Raise 5 weapons to level 4. | 5 | yes | (two sums over the 71 weapon records and the guard: 2384 characters, in the list) |
| 2112 | Twenty Stories Told | Raise 20 weapons to level 4. | 10 | yes | (two sums over the 71 weapon records and the guard: 2386 characters, in the list) |
| 2113 | Forty Stories Told | Raise 40 weapons to level 4. | 25 | yes | (two sums over the 71 weapon records and the guard: 2386 characters, in the list) |
| 2114 | The Library of Blood | Raise all 71 weapons to level 4. | 50 | yes | (two sums over the 71 weapon records and the guard: 2386 characters, in the list) |

## Nowe (3 entries, 40 points)

| id | title | description | points | on | rule |
| --- | --- | --- | --- | --- | --- |
| 2201 | Squire No More | Raise Nowe to level 10. | 5 | yes | `0xX004c3b74>=9_d0xX004c3b74<9_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2202 | Knight of No Order | Raise Nowe to level 20. | 10 | yes | `0xX004c3b74>=19_d0xX004c3b74<19_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2203 | Dragon-Raised | Raise Nowe to level 30. | 25 | yes | `0xX004c3b74>=29_d0xX004c3b74<29_B:d0xX004c3fd4_0xX004c3fd4<=30` |

## Kills (3 entries, 40 points)

| id | title | description | points | on | rule |
| --- | --- | --- | --- | --- | --- |
| 2301 | A Thousand Cuts | Kill 1000 enemies in all (the status screen's ALL KILL). | 5 | yes | `0xX004c3fd8>=1000_d0xX004c3fd8<1000_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2302 | Five Thousand Graves | Kill 5000 enemies in all (the status screen's ALL KILL). | 10 | yes | `0xX004c3fd8>=5000_d0xX004c3fd8<5000_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2303 | Ten Thousand Regrets | Kill 10000 enemies in all (the status screen's ALL KILL). | 25 | yes | `0xX004c3fd8>=10000_d0xX004c3fd8<10000_B:d0xX004c3fd4_0xX004c3fd4<=30` |

## Challenges (3 entries, 30 points)

| id | title | description | points | on | rule |
| --- | --- | --- | --- | --- | --- |
| 2401 | The Love of the Gods: I | Kill 188 enemies in Chapter 1 "Premonition", Verse 3. | 10 | no | `0xX00565d94=812081005_0xX00565d98=808661041_0xX004c37ac>=188_d0xX004c37ac<188_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2402 | Not a Scratch on the Squire | Complete Chapter 1 "Premonition", Verse 1 without the health gauge going down in its battle. | 10 | no | `N:0xX004c37c8>0_N:0xX004c37c8<=120_N:0xX00565d94=812081005_0xX00565d98=808529969.1._N:0xX00565d98=808529969_R:fF0057521c<dfF0057521c_0x 0057919a=300_d0x 0057919a>=3_d0x 0057919a<=5_B:d0xX004c3fd4_0xX004c3fd4<=30` |
| 2403 | Untouched Sky | Complete Chapter 1 "Premonition", Verse 2 on the dragon without the health gauge going down. | 10 | no | `N:0xX004c37c8>0_N:0xX004c37c8<=120_N:0xX00565d94=811687789_0xX00565d98=808595505.1._N:0xX00565d98=808595505_R:fF0057521c<dfF0057521c_0x 00579198=100_d0x 00579198=7_B:d0xX004c3fd4_0xX004c3fd4<=30` |

## Free Expeditions (1 entries, 5 points)

| id | title | description | points | on | rule |
| --- | --- | --- | --- | --- | --- |
| 2501 | Off the Path | Clear a free expedition on the ground. | 5 | no | `0xX00565d94=963075949_0xX004c3fd8>d0xX004c3fd8_B:d0xX004c3fd4_0xX004c3fd4<=30` |
