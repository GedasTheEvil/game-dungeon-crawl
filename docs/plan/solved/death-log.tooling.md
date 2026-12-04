# Death log: where, how and how far from the last save each death was

Status: solved 2026-12-04. Was: draft 2026-12-03, size M, needs nothing first.

## Problem

From the [side-scroller research](../../research/side-scroller-comparison.md#process-learning-without-outside-players):
the only players are the developer and his son. Saves count deaths (`SaveService::CountDeath`, `state/saves.cpp`),
but not where or why. Playdead and Klei learned the most from watching players; a death log turns our own play
sessions into numbers: deaths per level, the most lethal monster or trap, the time replayed after each death.

## Plan

* On each player death, append one line to `saves/deaths.tsv` (not a save file: no save format change; created with a
  header line if missing): date-time, game version, character, difficulty, level number, zone, map cell (col,row),
  cause, player level, max HP, time since the last load or autosave (ms of play), the run's death count.
* **Cause:** the last thing that took HP before the death: a monster type id (bosses by id), a trap kind (spikes,
  death trap, dart, rock fall, rhythm trap, sand fall, fire jet, quicksand), poison, bleeding, fire, a fall. Keep the
  last harm source on the player (`Vitals` already has `harm.source` for fire, `level/rules/vitals.h`): extend it to
  every `TakeHit` path (`Player::TakeHit`, `TakeMonsterHit`, `sim/player.cpp`) and the poison / bleed ticks. "unknown"
  is allowed but a unit test lists every damage path and expects a cause.
* Not written by scenario tests (as the autosave: scenarios never touch `saves/`), written by `--level` and `--play`.
* A tool `tools/deaths.py` (stdlib only): summaries of the file: deaths per level, per zone, per cause, top 10 cells,
  median and max time since the last save, per difficulty. `--since DATE`. Tests in `tools/` like the other python
  tools, run by `make check`.
* Docs: a row in `docs/where-is-x.md`, a section in `docs/testing.md` ("death log"), a glossary row.

## Play-test

(tooling: none)
