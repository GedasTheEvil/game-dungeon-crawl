# Old saves fail to load

Status: draft 2026-12-02, size L, prio high, needs nothing first.

Since 1.6.1 (tag 2026-11-24) the user's kid plays the game: from then on, a save made by any released version must
keep loading in every later version. Data the old save lacks gets a default (no character: the archeologist, as
`PlayerStats` already does for `CHARACTER`).

## Repro

1. `saves/save4.sav` (2026-10-08) and `saves/save5.sav` (2026-11-15): Load in the menu.
2. Copy them to a fixture folder first (`tests/fixtures/saves/` or the like): they are the user's files, never edit them.

## Expected

The game loads, at the saved level, with the saved stats, bag and map; every missing part takes its default.

## Actual

The load fails ("broken save file", `SaveService::Read`); the game stays as it was.

## Notes

* The format has no version number. `readSaveGame` (`sim/dungeon/dungeon_save.cpp`) reads the sections in a fixed
  order (`PlayerStats::LoadDump`, `ItemBag::Load`, `Dungeon::LoadDump`, settings, journal): a section that is missing
  or was renamed (`INV4` → `INV9`, `RUN` → `RUN2`) or has fewer fields breaks every read after it.
* save4 is from before the `SAVEGAME` header (starts with the level number, `INV4`, no `END`); save5 has the header
  but lacks later sections (`BLEED`, `ARMOR`, `WEAPONS`, `CHARACTER`, ...). Both predate 1.6.1: the must-have floor is
  1.6.1; older ones are welcome if cheap, else say which load and which don't.
* Find each failing read first (log the section tag and stream position where it fails), don't guess.
* Fix it for the future, not per save: a save version number in the header (written from now on; no number = old),
  and/or optional tagged sections: peek the next tag, read it if present, default it if not. Unknown tags from a
  newer build: skip to the next known tag, don't fail.
* Fixtures: one save per released tag from 1.6.1 on (build the tag in a worktree, play a level, save), kept in the
  repo. A unit test loads each and checks level, character, HP, bag count. `make check` then catches a format change
  that breaks an old save.
* Add to docs (development.md or testing.md): a save format change needs a default for old saves and a fixture.
* The leaderboard and game list (`saves/leaderboard.txt`, `gamelist.dat`) change format too (the working tree has
  changes in `leaderboard.cpp`): same rule, check they read old files.

## Fixed when

* A test that names the plan fails before the fix and passes after it: it loads the old save fixtures.
* Every save of the user (`saves/*.sav`) loads, or the plan says why one can't.

## Play-test

* `bin/game`, Load slot 4, then slot 5: each opens at its level with its items; the character is the archeologist.
* Save, quit, load again: it loads.
