# Easy start: one free heka at the start of a run

Status: solved 2026-12-03 (play-tested by the user). Was: implemented 2026-12-03, waiting for the user's play-test. Was: draft 2026-12-03, size S, needs nothing first.

## Idea

The user (2026-12-03): a new game on Easy also starts with 1 free heka, on top of the Easy multipliers
([difficulty-multipliers](difficulty-multipliers.feature.md)). The player can spend it on the Heka screen (K) from the
first hall, like a heka from a boss. Normal and Hard: none.

## Plan

* **The difficulty row:** a new column `startHeka` in `DifficultyDef` (`level/rules/difficulty.*`): Easy 1, Normal 0,
  Hard 0. The rules ask the row, never which difficulty it is (as the other columns).
* **Counted, not stored:** `Heka::Free()` (`level/rules/skills.h`) is `Earned() - Spent()`, with `Earned()` the boss
  levels. Add the row's `startHeka` to what is free, rather than a fake boss level in `levels` (that list is "the
  bosses that gave one", and `CatchUp` and the old-save rules read it). For example a `bonus` count on `Heka` set from
  the difficulty in `startAs` (`level/rules/characters.*`), on a load (the difficulty is saved: set it again from the
  row, never save the bonus), and by a scenario's `difficulty` command. `Earned()` stays the boss count; check every
  caller of `Earned()` and `Free()` (the Heka screen's counter, the HUD's "heka to spend" mark, the end stats) and
  decide which shows the bonus: the free count does, "earned from bosses" does not.
* **Old saves:** an old Easy save loads with the bonus heka free (derived from the saved difficulty): fine, no save
  format change.
* **Select screen:** Easy's line under the difficulty (`DifficultyDef::line`) adds "and a heka to start with" (keep it
  one short line).
* **Manual:** the Difficulty section's Easy line (`docs/manual/index.html`, through the manual tool if it is generated:
  `tools/manual/`) adds "one heka at the start".
* Unit tests: a new Easy game has `Free() == 1` with no boss slain; Normal and Hard 0; after learning a skill on Easy
  `Free() == 0`; an Easy save loaded keeps the bonus once (not twice).

## Play-test

* `bin/game --level 1`, New Game on Easy: the Heka screen (K) shows one heka to spend; learn a skill with it.
* The same on Normal: no heka to spend.
