# Old saves fail to load

Status: solved 2026-12-03 (play-tested by the user). Was: implemented 2026-12-02, waiting for the user's play-test. Was: draft 2026-12-02, size L, prio high, needs nothing first.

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

## Done (2026-12-02)

* What failed (the new "Broken save" log line: part, byte, next token): only the bag. The menu's Slot 4 and Slot 5
  are `save3.sav` (2026-10-31, `INV8`) and `save4.sav` (2026-10-08, `INV4`, no `SAVEGAME`); the reader of the
  positional bags (`INV2` to `INV8`) was dropped on 2026-11-16 (plan refactor-item-bag-load). `save5.sav` (Slot 6,
  a fresh level 1 game) already loaded. Back: `ItemBag::ReadPositional` (`item_bag_legacy.cpp`), the item order of
  that time frozen in a table, so a new `ItemKind` moves nothing.
* Every save of the user loads (autosave, quicksave, save0 to save5), in the unit test (the three old ones) and in
  the game (`loadgame`, each at its level with its HP).
* The format: `SAVEGAME v2` (`SaveSlots::VERSION`; no version: 1, no tag: 0). The player's part is read as tagged
  lines up to the bag (`sortTaggedLines`, `SAVED_TAGS`): any order, a missing one takes its default, an unknown one is
  skipped (logged). The run's later lines (`NAMES` to `LOOKS`) no longer stop at the first missing one. The settings
  are tagged lines in any order too, unknown skipped; a newer build's part after the journal is skipped up to `END`.
  The dungeon's part stays positional (its later parts already read when there).
* Fixtures: `tests/saves/old/`, a save per released tag from 1.6.1 on (each built in a temporary worktree, a
  scenario saved on level 3) and the user's three old saves and leaderboard; `old_saves_load_test.cpp`.
* Docs: development.md, Save games. The leaderboard reads its 1.0.0 file with no skipped line (unknown keys were
  already kept, missing ones default). `gamelist.dat` is no longer read since plan save-load-safety (the slots
  read the saves' heads): nothing to keep.

## Fixed when

* A test that names the plan fails before the fix and passes after it: it loads the old save fixtures.
* Every save of the user (`saves/*.sav`) loads, or the plan says why one can't.

## Play-test

* `bin/game --play tests/play/old-saves-load.txt`: the October save (Slot 5) opens on level 16, 643 HP, seven
  weapons in the bag; the character is the archeologist.
* `bin/game`, Load Slot 4 (level 10) and Slot 5 (level 16): each opens at its level with its items.
* Heka screen (K) on each: Wisdom of Seshat learnt (the map opens, M); Slot 5 has 3 heka free, Slot 4 its 2 heka
  (one skill learnt, one free).
* Save one into another slot, quit, load that: it loads.

## Play-test feedback

### Round 1 (2026-12-02)

- [x] the level 16 save (Slot 5) has no learned skills and no heka: huge nerf for continuing an older game, investigate
  Found: that save (2026-10-08) is from before the skills, it has no `HEKA` line. Fixed: a save on level N passed
  every boss gate below it, so a load earns the heka it lacks (`Heka::CatchUp`): 3 on level 16 (bosses of 4, 9, 13),
  free to spend on the Heka screen. Slot 4 already had its 2 (levels 4 and 9) and its learnt skill.
- [x] both old saves are the archeologist but lack the start skill (Wisdom of Seshat, map): apply the character's start defaults to old saves
  Fixed: every load grants the character's start skills of this build (no heka spent), also to the released tags'
  saves (1.10.0 to 1.16.0: the archeologist got Seshat only in 1.17).
