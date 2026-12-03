# Spike pit rescue: heavy damage and back to safe ground instead of a sure death

Status: solved 2026-12-03 (play-tested by the user). Was: implemented 2026-12-03, waiting for the user's play-test. Was: draft 2026-12-03, size M, needs nothing first.

## Idea

From the [side-scroller research](../../research/side-scroller-comparison.md#2-instant-death-on-traps-punish-with-hp-not-with-a-reload):
Blasphemous' developers admitted that "spikes are not the problem: the punishment for falling on them is"; its
sequel turned spikes into a big chunk of health and a return to the last ledge, and kept sure death only for the
hardest mode. Ours: a spike pit (a death trap with no way out, `level/check/level_check.h`) kills on every
difficulty; the ramping `TrapHurt` (`level/rules/trap_hurt.h`) only makes it slower. Easy today only scales health,
monster health, XP and drops ([difficulty-multipliers](difficulty-multipliers.feature.md)): traps hurt as on Normal.

## Plan

* **Last safe ground:** the dungeon keeps the player's last safe cell (col, row, x): updated each tick the player is
  alive, standing on a floor (not jumping, falling, climbing, held, travelling), not in a trap cell, water, sand,
  quicksand or a rock fall's warned cell, and not within a cell of a pit edge. Blasphemous shipped a bug where the
  physics kept running after the death and saved the spikes as the safe ground: update only while `Alive()`, and
  never on the tick of a trap hit.
* **The rescue:** when a trap hit (`Dungeon::updateTraps`, the spike / death trap / ceiling spike paths) would bring the
  player to 0 HP, and the difficulty row allows it, the player is not killed: HP is set to the rescue share of max HP
  (at least 1), the player is lifted back to the last safe cell (a short fade, a "You crawl out of the pit" status
  line, the pit's journal note), poison and bleeding from that trap stay. Not for monster hits, poison, fire or a
  boss's blow: only traps.
* **Difficulty:** a new column in `DifficultyDef` (`level/rules/difficulty.*`): `trapRescue` (bool) and the HP share
  after a rescue. Easy on (start: 30 % HP left), Normal off, Hard off. The user (2026-12-03): Easy only. The
  select screen's line for Easy mentions it.
* **Cool-down:** a second rescue within a few seconds (the player walked straight back in) still rescues; the HP
  share is lower each time in a row (implementer's choice) so the pit is never a free pass.
* **Score:** the Hall of Records already scales Easy down; no change.
* **Save format:** the last safe cell is not saved (a load puts the player at the saved position, which is safe by
  the autosave rule; a slot save in a pit is the player's own choice). No save change.
* **Checker:** unchanged: a spike pit stays "not a softlock".
* Scenario: Easy, walk into a spike pit on a test level: the player ends on the last safe cell with the share of HP.
  Normal: the player dies as today.

## Implementation notes

* The rescue cures the poison and the bleeding (the draft kept them): a death trap's strong poison took the 30 % left
  to 0 in about 5 s, a sure death after all.
* A rescue in a row within `TRAP_RESCUE_CHAIN_MS` (10 s) halves the share again: 30 %, 15 %, 7 %, ... (at least 1 HP).
* Easy's select line: "More health and drops, weaker monsters, a heka to start, no death in spike pits".

## Play-test

* `bin/game --play tests/play/spike-pit-rescue.txt` (Easy): walk right into the pit of death traps. The screen fades
  dark, you are back on the ground before it with about a third of your health, no longer poisoned.
* Walk straight back in: rescued again, with half as much health.
* `bin/game --play tests/play/spike-pit-rescue.normal.txt`: the same pit on Normal kills as before.
