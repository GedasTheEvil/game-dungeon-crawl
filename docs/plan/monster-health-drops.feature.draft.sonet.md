# Monsters drop healing potions more often, 3x or more on the first levels

Status: draft 2026-11-30, size S, needs nothing first.

## Idea

From the user: "monsters should drop healing potions more often. In the first levels, at least 3 times as often as now."

What happens now (2026-11-30, `src/level/loot.cpp`): a normal kill (`Dungeon::rewardKill`, then `RollKillDrop`) never
leaves a healing potion. A boss leaves its amulet. Other kills leave a ring at `MonsterKind::ringDropPercent`, else
a copy of an owned weapon at `KILL_DROP_CHANCE` (5 %). Potions come only from mimics (`RollMimicLoot`: a weapon or a
potion, even odds) and mimic jars (`RollMimicJarLoot`: any potion but the antidote). Healing potions otherwise come
from the level files' chests and items.

The user's numbers (2026-11-30): per monster kind, a small health potion at

| Kind | Chance | Minions (summoned) |
|---|---|---|
| Rat (`MonsterRat`) | 10 % | none summon rats |
| Scarab (`MonsterScarab`) | 8 % | yes: the swarm's scarabs, the Scarab boss's dug-out ones, the chest swarm |
| Bat (`MonsterBat`) | 5 % | no (not asked for: the Bat of Shezmu's summoned bats leave nothing) |

These are the first levels' monsters, so the early levels get the most without a per-level table.

## Plan

* `MonsterKind::healthDropPercent` (`src/level/rules/monster_kinds.h`, next to `ringDropPercent`): 10 rat, 8 scarab,
  5 bat, 0 for every other kind (giant rat, giant bat, giant scarab, the bosses too: not asked for).
* `MonsterKind::healthDropMinions` (or a better name): true for the scarab only. In `Dungeon::rewardKill` a minion
  returns before any drop today; let a minion of such a kind still roll the health drop (its other drops stay off).
* An extra roll, on top of the current drops (the user: "does not replace the current drop rates, it's an additional
  potion chance"): `healthDropPercent` percent `ItemKind::SmallHealth`, rolled on its own after `RollKillDrop`, which
  stays as it is (boss amulet, ring, weapon copy). A kill can leave both: a weapon or ring and the potion.
* The drop uses the existing chest-on-death path (`Monster::SetDrop` → `dropChest`). `drop` is one weapon today
  (`monster.h` comment, `dropChest(..., ItemKind weapon, ...)`): widen it to the potion too. When both hit, put both
  items in the one chest if a dropped chest can hold several (treasure chests hold a list, `RollChestLoot`), else a
  second chest on a free cell next to it. Check that the chest shows the potion right (open chest, its item shows),
  also for a scarab swarm where many chests may land close. A save keeps the pending drop as it does the weapon.
* Boss rule (AGENTS.md): no new ability, so it does not apply.
* Unit test in `tests/unit/`: the roll gives a rat, scarab, bat and scarab minion their rate over many seeded kills, and
  the weapon-copy and ring rates stay as before; a giant rat and a bat minion give none.
* Update the `KILL_DROP_CHANCE` comment, and the journal or manual text on kill drops if any says "weapon only".

Open points (implementer's choice; mention them when reporting):

* Several chests from one scarab swarm on neighbouring cells: check that `dropChest` finds a free cell for each.

## Play-test

* A play script with many rats, scarabs (and a scarab swarm) and bats: kill 20 or so. A few leave a chest with a
  small health potion; rats most often.
* Kill giant rats or other kinds: no health potions.
