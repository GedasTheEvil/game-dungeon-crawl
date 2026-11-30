# Every monster may drop a potion: health by size, antidote from the venomous, Might or Armor from bosses

Status: draft 2026-11-30, size M, needs [fire-ward-potion](fire-ward-potion.feature.draft.opus.md) first.

## Idea

From the user: "monsters should drop healing potions more often. In the first levels, at least 3 times as often as now."

What happens now (2026-11-30, `src/level/loot.cpp`): a normal kill (`Dungeon::rewardKill`, then `RollKillDrop`) never
leaves a healing potion. A boss leaves its amulet. Other kills leave a ring at `MonsterKind::ringDropPercent`, else
a copy of an owned weapon at `KILL_DROP_CHANCE` (5 %). Potions come only from mimics (`RollMimicLoot`: a weapon or a
potion, even odds) and mimic jars (`RollMimicJarLoot`: any potion but the antidote). Healing potions otherwise come
from the level files' chests and items.

The user's rule (2026-11-30): every monster kind gets a chance to drop a potion, on top of the current drops (the
user: "does not replace the current drop rates, it's an additional potion chance"). The potion goes by the kind:

* small normal monsters: a small health potion (rat 10 %, scarab 8 %, bat 5 %: the user's numbers);
* giant normal monsters: a large health potion (10 %: the user's number for the giant rat, scarab and bat);
* venomous monsters (a `poison` tier on their attack): an antidote;
* fire throwers (the baboon): a lesser Dew of Tefnut, the fire ward potion (plan
  [fire-ward-potion](fire-ward-potion.feature.draft.opus.md)), instead of health (the user, 2026-11-30);
* bosses: their kin's roll, plus 50 % a potion of Might or Armor (even odds).

## Drop table

The user gave the rat, scarab, bat and the three giants. The rest is the drafter's pick by the rule above (threat,
size); the implementer may adjust the numbers marked *, and says so when reporting.

| Kind | Potion | Chance |
|---|---|---|
| Rat | small health | 10 % |
| Scarab | small health | 8 % |
| Bat | small health | 5 % |
| Sand worm, Camel spider, Living ushabti, Blue lotus | small health | 8 %* |
| Tiny spider (comes in groups) | small health | 3 %* |
| Egg cluster (does not fight) | small health | 3 %* |
| Jar of Seth (mimic jar) | small health | 8 %* |
| Giant rat, Giant scarab, Giant bat | large health | 10 % |
| Mummy, Crocodile, Hippopotamus, Anubis living statue, Lesser Anubis statue | large health | 10 %* |
| Baboon (throws burning coals) | lesser Dew of Tefnut (fire ward) | 10 %* |
| Chest of Seth, Cursed chest of Seth (mimics) | large health | 10 %* |
| Thorn acacia, Scorpion | antidote | 10 %* |
| Cobra, Giant cobra, Giant scorpion | antidote | 15 %* |
| Bosses (Khepri, Bat of Shezmu, Anubis, Scorpion queen, Apep, Sobek, High Priest, Seth, Rerek, Mother of Webs, Babi) | the kin's potion, small health raised to large, lesser Dew raised to greater (Babi); plus 50 % Might or Armor | the kin's chance; 50 % |

Summoned monsters (minions) roll too: the user named the summoned scarabs, and "all monsters" covers the rest
(bats of the Bat of Shezmu, the queen's giant scorpions, the brood of every boss, a chest swarm's scarabs).

## Plan

* Per kind in `src/level/rules/monster_kinds.cpp`, next to `ringDropPercent`: `potionDrop` (the `ItemKind`) and
  `potionDropPercent`, from the table. A boss's comes from its kin (the boss rule in AGENTS.md: the same, a grade
  stronger), not set twice by hand. `monster_kinds.cpp`'s check: every non-boss kind has a potion drop above 0.
* `BOSS_STRENGTH_POTION_PERCENT = 50` (`src/level/loot.h`): a boss's extra roll, `Might` or `Armor` at even odds.
* The rolls in `Dungeon::rewardKill`, on their own after `RollKillDrop`, which stays as it is (boss amulet, ring,
  weapon copy). A minion returns before any drop today: let it roll the potion (its other drops stay off). Mimics
  ("a mimic leaves its own chest") roll it too, on top of their own loot.
* The drop uses the existing chest-on-death path (`Monster::SetDrop` → `dropChest`). `drop` is one weapon today
  (`monster.h` comment, `dropChest(..., ItemKind weapon, ...)`): widen it to a list. A kill can leave a weapon or
  amulet or ring, a potion and a boss's Might or Armor: put them all in the one chest if a dropped chest can hold
  several (treasure chests hold a list, `RollChestLoot`), else a chest per item on free cells next to it. Check that
  the chest shows its items right (open chest, its item shows), also where many chests land close (a scarab swarm).
  A save keeps the pending drop as it does the weapon.
* Unit test in `tests/unit/`: over many seeded kills, the rat, scarab, bat, a giant, a venomous kind, a minion and a
  boss give their potion at their rate; the boss also Might or Armor at 50 %; the weapon-copy and ring rates stay as
  before.
* Update the `KILL_DROP_CHANCE` comment, and the journal or manual text on kill drops if any says "weapon only".

Open points (implementer's choice; mention them when reporting):

* The numbers marked * in the table.
* Minion farming: a boss that summons without end (if any) could feed potions; cap or skip those minions if so.
* Several chests from one swarm on neighbouring cells: check that `dropChest` finds a free cell for each.

## Play-test

* A play script with many rats, scarabs (and a scarab swarm) and bats: kill 20 or so. A few leave a small health
  potion; rats most often.
* Giants (rat, scarab, bat, a mummy): about 1 in 10 leaves a large health potion.
* Scorpions and cobras: now and then an antidote.
* A boss: about every other kill also leaves a potion of Might or Armor.
