# Fire ward potions: Dew of Tefnut, lesser and greater, in a new vessel

Status: solved 2026-12-01 (play-tested by the user). Was: implemented 2026-12-01, waiting for the user's play-test. Was: draft 2026-11-30, size L, needs nothing first.

## Idea

Poison has the Ward of Wadjet potions (plan resistance-potion, lesser and greater: `ItemKind::LesserResistance` /
`GreaterResistance`, `src/level/rules/items.cpp`) next to its warding amulet. Fire has only the amulet (the Sun Disc,
`AmuletType::FireWard`, -20 / 40 / 60 / 80 % fire, plan fire-damage). Before a fire vent corridor, a baboon pack or
Babi, the player has no way to brace for fire for a while. Two fire ward potions fill that gap, the fire twin of the
Wadjet pair, in a vessel of their own: a new Blender model.

Name: the **Dew of Tefnut** (Tefnut, goddess of moisture and dew; not used yet in the game, check the glossary's name
rows). Lesser: "Dew of Tefnut", short "Dew"; greater: "Greater Dew of Tefnut", short "Dew+". Texts like the Wadjet
ones: "Fire hurts 50% less for 2 min", "Douses, fire hurts 90% less for 2 min".

## Plan

* Items: two `ItemKind`s after `WaterBlessing` (new file ids, `ItemType::POTION` 11 and 12; saves go by file id, plan
  save-items-by-file-id). Rows in `items.cpp` like the Wadjet ones: `generatedWeight = 0`, `mimicLoot = false` (they lie
  only where fire is), colours: pale dew silver-blue (lesser), deep turquoise-white (greater); not the Wadjet blues.
* Effect (`PotionGain`, `PlayerStats::Drink`): a fire ward percent for `PotionEffect::RESIST_MS` (2 min), lesser 50,
  greater 90. It adds to the Sun Disc's: the player's fire rate is `NORMAL - (amulet + potion)`, floored at 10 (never
  immune: a fire hit still stings). The greater one also douses a running fire (`Burning::Douse`). It lowers the burn
  too, since the burn comes from the warded fire share (`Vitals::FireOf`); with plan
  [fire-burn-tiers](fire-burn-tiers.feature.md) it lowers the burn tier too. Ends on death. Saved like the
  Wadjet ward's time left.
* Status list: a "fire ward" blessing with its time left, like the Wadjet ward's (`src/level/ui/status_list.cpp`); the
  inventory's ward line (plan armor-split, "wards shown") counts the potion in.
* The model, the main work (read [docs/modeling.md](../../modeling.md) first, Blender 5 only): a new vessel
  `potion_hes` in `tools/blender/models/items.py`, a **hes vase**: the tall Egyptian libation jar for pouring water,
  slim body, a curved spout from the shoulder, a domed lid. Opaque glazed faience (no glass shell, like the canopic
  and the ankh), about the flask's size (up to 0.19 high, on z = 0). New `PotionModel::Hes`, `POTION_MODEL_COUNT` 7,
  its `PotionModelDef` (chest and detail scale). Both potions use it (`POTIONS` rows `potion_lesser_fire_ward`,
  `potion_greater_fire_ward` with their liquid colours, the greater with a gold band on the lid, like the other
  greater potions). Check it on a chest and in the inventory's detail view next to the other vessels (a scenario
  screenshot).
* Placement, by hand in the level files (they are the source of truth, never regenerate): in the campaign levels with a
  fire vent, baboons, Babi or the Anubis fire bolt, a lesser Dew in a chest before the first fire, a greater one too on
  the later of those levels (Babi's level at least). `bin/levelcheck content/levels/lvl*` passes with no warnings. The
  generator (`src/level/gen/level_gen_content.cpp`) places them like the Wadjet potions (`swapPlainChest`, before the
  first fire source; a greater one from a later zone on).
* Kill drops: plan [monster-health-drops](../monster-health-drops.feature.draft.sonet.md) (needs this one first) makes
  baboons drop the lesser Dew and Babi the greater; nothing to do here for it.
* Offering table: lesser / greater as for Wadjet (`isGreaterPotion`, plan offering-xp-scaling). Gift table (plan
  offering-gift): not a gift, like Wadjet.
* Journal: a field note like `FieldNote::Resistance` (`FieldNote::FireWard`), written when one is found. Glossary row
  for "Dew of Tefnut". `docs/where-is-x.md`: add it to the items and fire rows. Player manual: the potions section.
* Monsters: no monster drinks potions; no boss change.
* Unit tests (naming the plan): the fire rate with the potion alone, with the amulet, the floor at 10; the greater
  douses; the ward runs out after 2 min and on death; save and load keep the time left.

## Done

* Rules: `PlayerStats::refreshResist` lowers the fire rate in `resist` (the Sun Disc's, minus the Dew's, at least
  `FIRE_WARD_FLOOR` 10), so every fire reader (hits, the jet, the burn, the inventory's ward line) counts it. A lesser
  Dew is refused while a greater one runs (`UseBlock::StrongerFireWard`, as the Wadjet wards). Saved as `FIREWARD`.
* Status list: a dew drop in the potion's colour, 1 or 2 pips, the seconds left.
* Model: `potion_hes`, opaque faience in the potion's colour, gold foot, shoulder and lip bands, a dark petal collar,
  a spout to +x, a domed lid with a knob; the lid's band (`hes_band`) gold on the greater Dew.
* Levels: lvl14, 16, 17: a plain potion's chest before the first fire swapped; lvl15, 18, 42-54: no plain chest
  before the first fire (the baboons are a few cells from the start), so a new chest 2 cells from the start. lvl45-54:
  a greater one too (a non-health plain chest swapped, else a new chest by the lesser one: the bleeding rule wants a
  health potion in reach). The generator: before the first fire, a greater one from the necropolis
  (`GREATER_FIRE_WARD_FROM`).
* `isFireUser` (monster_kinds.h): a fire share in the bite, the shot or the roll.

## Play-test

* `bin/game --play tests/play/fire-ward-potion.txt`: a row with fire vents and two baboons, a chest with each Dew, more
  in the bag.
* Open both chests, look at both potions in the inventory: the hes vase, pale silver-blue and turquoise (gold lid band).
* Step into the jet without a potion, note the HP lost; drink the lesser Dew: about half; the greater: a sting.
* Burning, drink the greater Dew: the fire goes out, a turquoise drop with "2" counts down 120 s.
