# Monsters drop healing potions more often, 3x or more on the first levels

Status: draft 2026-11-30, size M, needs nothing first.

## Idea

From the user: "monsters should drop healing potions more often. In the first levels, at least 3 times as often as now."

What happens now (2026-11-30, `src/level/loot.cpp`): a normal kill (`Dungeon::rewardKill`, then `RollKillDrop`) never
leaves a healing potion. A boss leaves its amulet. Other kills leave a ring at `MonsterKind::ringDropPercent`, else
a copy of an owned weapon at `KILL_DROP_CHANCE` (5 %). Potions come only from mimics (`RollMimicLoot`: a weapon or a
potion, even odds) and mimic jars (`RollMimicJarLoot`: any potion but the antidote). Healing potions otherwise come
from the level files' chests and items.

So "3 times as often" has no base among normal kills. Read it as: healing potions after kills should be easy to
notice early on and still show up later.

## Plan

* A new roll in `RollKillDrop` (or next to it): after the boss and ring rolls, `HEALTH_DROP_PERCENT[level]` percent a
  health potion, small or large (mostly small; large deeper in). The weapon-copy roll stays as it is.
* Early levels high, later levels lower: a per-level table or a curve in `loot.h`, e.g. about 15 % on levels 1 to 3,
  falling to about 5 % by the last level. Pick the numbers by balance: count each campaign level's monsters (minions
  and mimics are left out) and its placed health potions. Early on, kills should give at least 3 times as many
  healing potions as the mimics and mimic jars on those levels do now (the user's "3x").
* The drop uses the existing chest-on-death path (`Monster::SetDrop` → `dropChest`). `drop` is a weapon chest today
  (`monster.h` comment, `dropChest(..., ItemKind weapon, ...)`): widen the name and comment to any item. Check that the
  chest shows a potion right (open chest, its item shows).
* Minions and ambushers (mimics) still leave nothing extra (mimics have their own loot).
* Boss rule (AGENTS.md): no new ability, so it does not apply. A boss keeps its amulet; it may also leave a health
  potion (implementer's choice).
* Unit test in `tests/unit/` for the roll: the rate on level 1 and on the last level, over a fixed seed.
* Update the `KILL_DROP_CHANCE` comment, and the journal or manual text on kill drops if any says "weapon only".

Open points (implementer's choice; mention them when reporting):

* The exact percentages per level, and how much large vs small.
* Whether placed health potions on levels 1 to 3 should drop a little to make up for it (default: no, keep the
  level files as they are).

## Play-test

* `bin/game --level 1`: kill 10 to 15 monsters. A few leave a chest with a health potion.
* `bin/game --level 9` (or a late level): health potion drops are clearly rarer.
