# Weapon upgrades spend their copies, spares offered at any level

Status: solved 2026-12-08 (play-tested by the user). Was: implemented 2026-12-08, waiting for the user's play-test. Was: draft 2026-12-08, size M, needs nothing first.

## Idea

From the user: the Copies row should show how many copies the next level needs from this one ("level 2 club + 2
copies: 2 / 2"), and a weapon's spares can be offered at a shrine below max level too ("a level 2 club + 2 spares:
offer 2"). Replaces the won't-do [weapon-max-spares](../wont-do/weapon-max-spares.feature.md).

Today an upgrade spends nothing: `ItemBag::Count` of a weapon only grows (the weapon itself plus every copy found) and
the level needs a total (`upgradeCost(L) = 1 + L(L+1)/2`: 2, 4, 7, 11 held). Only copies above 11 at level 5 are
spares (`ItemBag::Spares`). Offering below max would then lower the level's total under its threshold, so the model
changes to spending.

## Plan

* Upgrade spends copies: from level L to L + 1 costs L copies (1, 2, 3, 4, ...; decided with the user: the same
  totals as today up to level 5, and L per step past it). `Count` of a weapon is the weapon itself plus the unspent
  copies. Replace `upgradeCost(level)` by the per-step cost; `CanUpgrade` needs `Count - 1 >= L`; `Upgrade`
  subtracts L.
* `Spares` of a weapon: `Count - 1` at any level (the weapon itself is never offered). Shrine-raised weapons
  (lector-priest) unchanged: 0.
* The cap stays `MAX_WEAPON_LEVEL = 5` in this plan (the cap changes in [skill-crafting](skill-crafting.feature.md)).
  At max level the copies row reads "Max level" and the copies are spares as now.
* Inventory Copies row (`src/ui/inventory.cpp`, weapon details): "have / need" with have = `Count - 1`, need = L,
  green when ready; "next N dmg" as now.
* Every other reader of the count or the cost follows (grep `upgradeCost`, `Count(` on weapons, the `isWeapon && Count
  > 0` "owned" check stays true since the weapon itself is kept): the offer confirmation, auto-equip, scenario
  scripts (`give` of N copies), the tests, tooltips or texts that say "copies collected".
* Old saves (AGENTS.md, Old save games): the saved count is the old total. Raise the save version, and on loading an
  older one convert each weapon: `count -= upgradeCost_old(level - 1) - 1` (the copies an old level already used: 0,
  1, 3, 6, 10 for levels 1 to 5), at least 1. A level 5 sword with 13 copies loads as the sword + 2 spares. Add a
  fixture. The legacy reader (`item_bag_legacy.cpp`) converts too.
* Balance check: none needed up to level 5 (same totals). The XP of an offer (`offerXP`) is per copy as now; offering
  below max is new, check the plan shrine-offerings rule "offering every spare of a level should give well under one
  player level" still holds.
* Unit tests: spend on upgrade, `Spares` below max, the save conversion (old level 5 with 13 copies, old level 3 with
  5 copies: 5 - 3 = 2 left, 2 / 3 shown).

## Implementation notes

* `upgradeCopies(L) = L` replaces `upgradeCost`; `CanUpgrade` needs `Count - 1 >= L`, `Upgrade` subtracts L; `Spares`
  of a weapon is `Count - 1` at any level.
* Save: a new bag tag `INV10` (AGENTS.md: never change what a tag's line holds), `SaveSlots::VERSION` 4, fixture
  `tests/saves/old/format-v4.sav`. An `INV9` or positional (INV2 to INV8) bag loses the copies its levels spent,
  `(L - 1)L / 2`, at least the weapon itself (`ItemBag::TakeOffSpentCopies`). The draft's example "old level 3 with 5
  copies ... 2 / 3 shown" miscounted the weapon itself: 5 - 3 = 2 held is the spear and 1 copy, "1 / 3" (2 short,
  as it was before: 5 of 7).
* New scenario setup command `upgrade WEAPON [N]` ([testing.md](../../testing.md)), for play scripts with an upgraded
  weapon.
* Balance (plan shrine-offerings: offering every spare of a level stays well under one player level): a level holds
  about 13 treasures (lvl10), a few of them weapon copies; 4 copies at level 10 give about 900 XP (200 + 0.1 % of
  ~22k) against ~3.4k to the next player level. Early (player level 2 to 3) 4 copies give ~800 against 1000 to 1600:
  under, and every copy offered is a copy not spent on a level, the same base as a small potion's offer. No change.

## Play-test

* `bin/game --play tests/play/weapon-copies-spent.txt`: a level 2 club with 2 copies, a short sword at level 1 with 4
  copies, standing next to a shrine.
* I, the club: Copies "2 / 2" in green. Upgrade: level 3, Copies "0 / 3".
* The short sword: Offer is enabled below max; offer one, the Copies row goes down by one.
* Load a save made before this change with an upgraded weapon: same level, the spares it had above the old cost.
