# Autosave before a boss fight and at mid-level milestones

Status: solved 2026-12-03 (play-tested by the user). Was: implemented 2026-12-03, waiting for the user's play-test. Was: draft 2026-12-03, size M, needs nothing first.

## Idea

From the [side-scroller research](../../research/side-scroller-comparison.md#1-make-failure-cheap-the-time-you-replay-after-a-death):
the most common complaint across Hollow Knight, Silksong and Ori is the time replayed after a death. Ours autosaves
only at level start, after a riddle and after a boss ([autosave](autosave.md)). A player who forgets F5 can
replay a whole 40 x 47 level after one spike pit, and replays the walk to the boss for each try.

Keep the autosave plan's rules: event triggers only, never a timer (a timer is a hidden quicksave), never in danger
(`Dungeon::PlayerInDanger`), one file, the "Autosaved" toast.

## Plan

* New `AutosaveMoment` values (`src/level/rules/world_events.h`), each sent by `sim.events->Autosave(...)`:
  * **BossAhead:** the boss's room is about to start. Today the boss spawns when the player comes near
    (`Dungeon::SpawnMonster` → `startBossFight`, `sim/dungeon/dungeon_monsters.cpp`), and then the player is often
    already in danger. Better: when the player first walks within N cells (about 6) of the boss's spawn cell, or
    passes the boss gate, before the boss is active. Implementer's choice, as long as the save lands outside the
    fight, with the player standing and safe. Once per level (a flag in the dungeon; a load does not rearm it twice).
  * **GateOpened:** a coloured gate opened by its key or lever (`Dungeon::openGates`, `sim/dungeon/dungeon_mechanisms.cpp`;
    `useGate`, `dungeon_interact.cpp`). Not a riddle gate (has its own) and not the boss gate (the Boss moment).
    At most one GateOpened save per colour per level.
  * Skip when in danger (as today: the trigger is not retried) — but for BossAhead, retry on the next safe tick while
    the boss is not yet active, since that one matters most.
* The death screen and Load list need no change: still one autosave file.
* Old saves: nothing new is saved, unless the once-per-level flags need it. If they do, a new tag with default "not
  yet" ([development.md](../../development.md#save-games)); a missing flag only means one more autosave.
* Scenario: walk up to Khepri's room (lvl4) and check an autosave event before the boss is active; open a key gate and
  check one more; neither while poisoned.
* Add the new moments to the glossary row "autosave" and the Where-is-X autosave row (not to the solved plan).

## Play-test

* `bin/game --level 4`: walk to Khepri's room; "Autosaved" shows before the fight. Die to him: the retry starts just
  outside the room.
* `bin/game --level 2`: open the red gate with its key: "Autosaved". Die soon after: the retry is past the gate.
* Poisoned when opening a gate: no autosave.

## Done

* BossAhead: `Dungeon::updateBossAhead` (`sim/dungeon/dungeon_boss.cpp`), each tick before the monsters spawn: the
  boss's spawn tile within `BOSS_AHEAD_CELLS` (3) of the view, before it spawns (about 8 cells ahead). Only when the
  player is not in danger and no monster threatens (`PlayerSafe`); else retried each tick until the boss spawns.
  Armed only once the player was farther away, so a load next to the boss (a retry) does not save again.
* GateOpened: `autosaveGateOpened` (`sim/dungeon/dungeon_mechanisms.cpp`), from a key's gate (on approach or bump),
  a lever's and a sun disc's (`openGates`): lock colours only (not the boss's, a plate's, a riddle's), once per colour.
* The flags reset with the level and on a load (`resetMechanisms`); nothing new in the save, old saves load as before.
* Tests: unit tests in `tests/unit/autosave_test.cpp` on `tests/levels/autosave_boss_ahead` and
  `tests/levels/autosave_gates` (instead of a scenario on lvl4: same checks, faster). A poisoned gate opening is
  refused by `SaveService::Autosave` as every moment (covered by the existing danger test).
