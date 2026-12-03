# A reload replays the same rolls: no loot or mimic rerolls by F9

Status: Won't do 2026-12-03: the user wants players to keep rerolling loot by a reload (random looting is allowed). Was: draft 2026-12-03, size M, needs nothing first.

## Idea

From the [side-scroller research](../../research/side-scroller-comparison.md#5-quicksave-anywhere-rerolls-and-lost-tension):
with saving anywhere, a player saves before a roll and reloads after a bad one, and the roll loses its weight. Ours:
`GameRandom` (`core/rng.h`: the `gameplay` and `effects` streams) is seeded from the clock at launch
(`src/game/game.cpp`) and not saved, so F5, open a chest, F9, open it again gives new loot; a trapped chest's trap or
a cursed lid can be rerolled the same way.

**Open point for the user (decide before implementing, or at play-test):** in a game played by a parent and a child,
rerolling may be a welcome soft cheat. This plan makes it a deliberate choice, not an accident. If the user says
"keep rerolls", move this draft to won't-do with that reason.

## Plan

* Save the gameplay stream's state (`Rng::state`, a getter and a restore) in every save (slot, quick, autosave): a new
  tag in the save ([development.md](../../development.md#save-games)). On load, restore it instead of keeping the running
  stream. The effects stream stays unsaved (looks only).
* **Old saves:** no tag → the stream as today (seeded from the clock); they load as before. Add a fixture only if the
  save version changes (a new optional tag should not need one; check the doc).
* Check every gameplay roll goes through `random->gameplay` (loot, chest traps, mimic, drops, poison and bleed rolls,
  dodge, the riddle deck), not `effects` or the blood splashes' own stream; a roll in the wrong stream would still
  reroll. List what was moved.
* The rolls only repeat if the player repeats the same actions in the same order; that is fine (no seed per chest
  needed). A chest's content could be rolled at level load instead (a per-container seed) to make it fully fixed;
  implementer's choice, note it here.
* Recordings replay as before (they seed from their start file).
* Unit test: save, roll N times, load, roll N times → the same values. Scenario: save, open a chest, load, open → the
  same item.

## Play-test

* `--play tests/play/reload-same-rolls.txt`: F5 by a chest, open it, F9, open it again: the same item each time.
* Load an old save from before this version: it loads and plays.
