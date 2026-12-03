# Weapon keys 1 and 2 return to the last weapon of that class

Status: solved 2026-12-03 (play-tested by the user). Was: implemented 2026-12-03, waiting for the user's play-test. Was: draft 2026-12-03, size S, needs nothing first.

## Idea

From the user: the class keys (1 melee, 2 ranged) should bring back the weapon last held of that class when the other
class is in hand, not start a new cycle. Example: the was-sceptre in hand, 1 picks a melee weapon, 1 again until the
sword. 2: the was-sceptre (today: the first ranged weapon held, the self bow, say). Later 1: the sword again (today:
the first melee weapon held).

Today `ItemCommands::EquipNext` (`src/state/item_commands.cpp`) starts from index -1 when the other class is in hand,
so it always lands on the first held weapon of the class in `ItemKind` order.

## Plan

* Remember the last weapon in hand per class (melee, ranged), updated on every weapon change, however it happened
  (class key, inventory, scenario `equip`, a pickup that auto-equips): hook it where the equipped weapon changes
  (`Bag` or `ItemCommands::Use`), not only in `EquipNext`.
* `EquipNext(ranged)`, the other class in hand: equip the remembered weapon of that class if still held (count > 0).
  Not held any more (sold, thrown, broken) or none remembered: today's rule, the first held in `ItemKind` order.
* Same class in hand: unchanged, the next held one, wrapping round.
* Keep it in the save game: a new tagged line (two weapon file ids, `-` for none), read only when there
  ([development.md](../../development.md#save-games): raise `SaveSlots::VERSION`, add a fixture and its row in
  `old_saves_load_test.cpp`). Old saves lack it: none remembered, today's rule; they must keep loading.
* Update the comment on `EquipNext` in `item_commands.h`.
* Unit test (`tests/unit/`): the user's example: sceptre → 1 → 1 (sword) → 2 gives the sceptre → 1 gives the sword;
  and the fallback when the remembered weapon is gone.

## Play-test

* `bin/game --play tests/play/weapon-key-last-held.txt` (a melee pair and two ranged weapons, the later one in hand).
* Press 1 until the second melee weapon, then 2: the ranged weapon you had, not the first one.
* Press 1: the melee weapon you left, not the first one.
