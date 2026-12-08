# Weapon at max level shows its spares to offer

Status: draft 2026-12-08, size S, needs nothing first. Won't do 2026-12-08: replaced by weapon-copies-spent (spares offered at any level, the copies row counts per level).

## Idea

The inventory's weapon details show "Copies: Max level" once a weapon is at `MAX_WEAPON_LEVEL`. Copies found after
that are spares a shrine takes as an offering for XP (plan shrine-offerings), but the panel does not say how many
there are: the player has to stand at a shrine and try Offer. Show the count next to "Max level".

## Plan

* `src/ui/inventory.cpp`, the "Copies" row of the weapon details (the `level >= MAX_WEAPON_LEVEL` branch): after
  "Max level" (body font, INK), when `bag.Spares(kind) > 0`, draw "+N to offer" in the small font, INK_FADED, at
  `copiesY + 0.2f`, the same way the "next N dmg" hint is placed below max level (x = after the "Max level" text +
  1.5f). No spares: "Max level" alone, as now.
* The count is `ItemBag::Spares` (`src/level/rules/item_bag.cpp`), the same number Offer uses, so the display and
  the Offer button never disagree. Do not recompute it in the UI.
* Check the width against `WEAPON_TYPE_RIGHT`; if "+12 to offer" does not fit, fall back to "+12" (as "next 10 dmg"
  falls back to "next 10").
* Shrine-raised weapons (lector-priest staff, the "Shrines" row) have no spares: unchanged.
* Amulets ("Top tier") and rings: out of scope.
* No save format change (display only).
* A scenario in `tests/scenarios/` naming the plan: a weapon at max level with 3 spare copies, a screenshot of the
  inventory details showing "+3 to offer"; and one with 0 spares showing "Max level" alone.

## Play-test

* `bin/game --play tests/play/weapon-max-spares.txt` (a script that gives a weapon at max level plus 3 copies).
* Open the inventory ([I]), select the weapon: the Copies row reads "Max level  +3 to offer".
* At a shrine, Offer one copy: the row drops to "+2 to offer".
