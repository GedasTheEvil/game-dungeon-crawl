# Zone 7 water pacing: slow wading, Hapi potions before deep water

Status: draft 2026-12-03, size S, needs nothing first.

## Idea

From the [side-scroller research](../research/side-scroller-comparison.md#9-water-levels): water levels are the most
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

## Play-test

* `--play tests/play/water-zone-pacing.txt` (lvl28, a fresh player of that depth without Favour of Hapi): the level's
  water parts have dry steps between them, and a Hapi potion lies before the first deep water.
