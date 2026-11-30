# Fire ward potions: Dew of Tefnut, lesser and greater, in a new vessel

Status: draft 2026-11-30, size L, needs nothing first.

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
  [fire-burn-tiers](fire-burn-tiers.feature.draft.sonet.md) it lowers the burn tier too. Ends on death. Saved like the
  Wadjet ward's time left.
* Status list: a "fire ward" blessing with its time left, like the Wadjet ward's (`src/level/ui/status_list.cpp`); the
  inventory's ward line (plan armor-split, "wards shown") counts the potion in.
* The model, the main work (read [docs/modeling.md](../modeling.md) first, Blender 5 only): a new vessel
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
* Kill drops: plan [monster-health-drops](monster-health-drops.feature.draft.sonet.md) (needs this one first) makes
  baboons drop the lesser Dew and Babi the greater; nothing to do here for it.
* Offering table: lesser / greater as for Wadjet (`isGreaterPotion`, plan offering-xp-scaling). Gift table (plan
  offering-gift): not a gift, like Wadjet.
* Journal: a field note like `FieldNote::Resistance` (`FieldNote::FireWard`), written when one is found. Glossary row
  for "Dew of Tefnut". `docs/where-is-x.md`: add it to the items and fire rows. Player manual: the potions section.
* Monsters: no monster drinks potions; no boss change.
* Unit tests (naming the plan): the fire rate with the potion alone, with the amulet, the floor at 10; the greater
  douses; the ward runs out after 2 min and on death; save and load keep the time left.

## Play-test

* `bin/game --play tests/play/fire-ward-potion.txt`: a level with a fire vent and baboons, both Dews in the bag.
* Look at both potions in the inventory: the new hes vase, both colours.
* Step into the jet without a potion, note the damage; drink the lesser Dew: about half; the greater: a sting.
* Burning: drink the greater Dew while on fire, the fire goes out, the fire ward icon counts down 2 min.
