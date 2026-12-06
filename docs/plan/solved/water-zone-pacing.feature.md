# Zone 7 water pacing: slow wading, Hapi potions before deep water

Status: solved 2026-12-06 (play-tested by the user). Was: implemented 2026-12-04, waiting for the user's play-test. Was: draft 2026-12-03, size S, needs nothing first.

## Idea

From the [side-scroller research](../../research/side-scroller-comparison.md#9-water-levels): water levels are the most
hated levels of the genre (Sonic 1's Labyrinth Zone, TMNT's dam level, Ocarina's Water Temple), mostly for slow,
imprecise movement and long stretches of it. Our Cisterns of Sobek (lvl28 to lvl32) are the water zone: wading is
slow, crocodiles and hippos swim faster than the player, and the Blessing of Hapi potion or the Favour of Hapi skill
is what makes it bearable.

## Plan

* For each level 28 to 32, measure (a small `tools/level/` script on the level file, or a levelcheck info line): the
  share of the main path (start → keys → exit) in water, the longest stretch of water without a dry cell, and where the
  Hapi potions are against the deep sections.
* Targets (start values, the implementer may change them with a reason): no stretch of more than about 8 cells of
  deep water without a dry step or a ledge; a Hapi potion (chest or jar) before each level's first deep section on
  lvl28 and lvl29, so a player without the skill meets it early; no water stretch with a dart line or a rhythm trap
  inside it (a slow player in a timed trap).
* Fix the levels by hand (AGENTS.md: never regenerate) and keep `bin/levelcheck` clean.
* If the measure is a useful checker rule (a warning for a long deep-water stretch), add it; otherwise keep the script.

## Done

The player never swims: "deep water" here means a long stretch of half water (a wade at half speed, no jump), over
deep water (a pool) or over rock.

* `levelcheck` prints a `water:` line: the path cells in half water, the longest stretch of half water in a row the
  path wades in, the path cell of the first wade and of the first Blessing of Hapi in reach. It warns when a stretch
  the path wades in is longer than `WADE_MAX_RUN` (8), except a boss's arena (Sobek charges along his water row), and
  on a dart plate or wall spikes in half water.
* Measured before the fix (path cells wading / path, longest stretch, first wade, first Hapi):

  | Level | Wading | Longest | First wade | First Hapi |
  |---|---|---|---|---|
  | lvl28 | 94 / 275 | 30 | 13 | 11 |
  | lvl29 | 86 / 243 | 26 | 2 | none |
  | lvl30 | 55 / 284 | 28 | 53 | 52 |
  | lvl31 | 85 / 241 | 25 | 34 | none |
  | lvl32 | 139 / 318 | 34 | 18 | 16 |

  Outside the zone, lvl25, 26, 42, 44 and 45 had a stretch of 9 or 10 too.
* Fixed by hand with `tools/level/lvledit.py ... dry COL ROW` (the cell turns empty, the deep water under it rock):
  dry steps on lvl25, 26, 28 to 32, 42, 44, 45; every stretch on the path is now at most 8. Sobek's arena on lvl32 is
  left whole. lvl29 got a Blessing of Hapi chest at col 37, row 44, between the start and the first water (lvl28 had
  one already). No dart plate or rhythm trap stood in the water.
* The zone level generator puts dry steps in (`LevelBuilder::addDrySteps`, after the wades and pools, before the boss
  room's water), so generated levels pass the new rule.
* Old saves: no save format change; a save on a changed level loads the level file as it is now.

## Play-test

* `--play tests/play/water-zone-pacing.txt` (lvl28, a fresh player of that depth without Favour of Hapi): the level's
  water parts have dry steps between them, and a Hapi potion lies before the first deep water.
