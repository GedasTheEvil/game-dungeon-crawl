# Spike pit rescue: heavy damage and back to safe ground instead of a sure death

Status: draft 2026-12-03, size M, needs nothing first.

## Idea

From the [side-scroller research](../research/side-scroller-comparison.md#2-instant-death-on-traps-punish-with-hp-not-with-a-reload):
Blasphemous' developers admitted that "spikes are not the problem: the punishment for falling on them is"; its
sequel turned spikes into a big chunk of health and a return to the last ledge, and kept sure death only for the
hardest mode. Ours: a spike pit (a death trap with no way out, `level/check/level_check.h`) kills on every
difficulty; the ramping `TrapHurt` (`level/rules/trap_hurt.h`) only makes it slower. Easy today only scales health,
monster health, XP and drops ([difficulty-multipliers](solved/difficulty-multipliers.feature.md)): traps hurt as on Normal.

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
  after a rescue. Start values: Easy on (30 % HP left), Normal off, Hard off. Whether Normal gets it too is the
  user's call at play-test (the column makes it one number); the select screen's line for Easy mentions it.
* **Cool-down:** a second rescue within a few seconds (the player walked straight back in) still rescues; the HP
  share is lower each time in a row (implementer's choice) so the pit is never a free pass.
* **Score:** the Hall of Records already scales Easy down; no change.
* **Save format:** the last safe cell is not saved (a load puts the player at the saved position, which is safe by
  the autosave rule; a slot save in a pit is the player's own choice). No save change.
* **Checker:** unchanged: a spike pit stays "not a softlock".
* Scenario: Easy, walk into a spike pit on a test level: the player ends on the last safe cell with the share of HP.
  Normal: the player dies as today.

## Play-test

* New game on Easy, `--play tests/play/spike-pit-rescue.txt`: walk into the spike pit. The screen fades, you are back
  on the ledge before it with a third of your health.
* The same on Normal: the pit kills as before.
