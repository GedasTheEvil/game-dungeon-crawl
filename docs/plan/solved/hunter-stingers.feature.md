# Hunt of Onuris: scorpion stingers coat the weapon with poison for a few hits

Status: solved 2026-12-01 (play-tested by the user). Was: implemented 2026-12-01, waiting for the user's play-test. Was: draft 2026-11-30, size M, needs first: [hunter-onuris](hunter-onuris.feature.md).

## Idea

The second body part of the hunter's skill (the user's idea, 2026-11-30): with Hunt of Onuris learnt, a slain
scorpion may leave its stinger. Used like a potion, it coats the hunter's weapons with venom: the next 4 hits poison
(the user: "about 3 to 5 hits").

## Plan

* `ItemKind::Stinger` (`src/level/rules/items.*`), the part of the scorpion and the giant scorpion in the part table
  of [hunter-onuris](hunter-onuris.feature.md); same drop rate and rules (60 %, one rank only). The
  scorpion queen (boss) leaves one great stinger, always: `ItemKind::GreatStinger`, 6 hits and a stronger poison.
* Use: "Coat" (the Use button) puts venom on the player, not on one weapon: the next 4 hits that land, melee or bow
  (not a thrown stick or javelin, not the sling), poison the monster. Each landing hit spends one, a miss spends none.
  Using another stinger while coated adds its hits (cap 8).
* Poison: a stinger's hit poisons medium (great stinger strong), through the monster's poison resistance, no chance
  roll. With Fang of Wadjet, Sting of Serket or the venom amulet on the same hit: the stronger tier counts, one
  poison (`combinedPoison`, `Dungeon::venomHit`).
* A HUD status card (green, like the player's other buffs) with a stinger sign and the hits left; the weapon drips
  green while coated (a light tint on the weapon in hand is enough).
* Sound: a short wet scrape on use.
* Icons: stinger, great stinger (the item icon sheet).
* Texts: names, lines; one lore line in the hunter's voice.
* Save and load: the coat's hits left (a tagged line, as the view state's).
* Glossary rows: stinger, coat (venom coat). `tools/where.py` row next to the hunter-onuris one.
* Unit tests (`tests/unit/`, naming the plan): the scorpions drop stingers only with the skill; a coat poisons the
  next 4 landing hits and no more, a miss spends none; the cap; the stronger tier wins with Fang of Wadjet; a save
  keeps the hits left.
* Boss abilities: no monster gets an ability.

## Done

* Items: `ItemKind::Stinger`, `GreatStinger` (potion file ids 15, 16, `isStinger`, `isHuntPart`), potions' group, never
  in chests, levels, the editor, mimics or offerings. Parts: scorpion and giant scorpion `Stinger` at the meat's 60 %;
  the queen `GreatStinger`, one piece always (`monsterPart`; the meat's two pieces are for meat only); minions none.
* Coat (`PlayerStats::Coat`): Use says "Coat", "Venom coats N hits"; 4 hits (great 6, strong poison), added to a
  running coat up to 8 (`UseBlock::CoatFull` at the cap, the stinger is kept), the stronger tier counts.
* Poison (`Dungeon::playerHit`, `venomHit`): a landing melee or bow hit spends one (killing or not), a miss, a stone, a
  stick or a javelin none; the poison has no chance roll, goes through the monster's poison resistance; with the amulet,
  Fang of Wadjet or Sting of Serket on the hit one poison, the stronger tier.
* HUD card: green blessing card with a stinger sign (new cell in `hud_icons.py`), "Nx" hits left under it
  (`Status::hits`); the weapon in hand takes a green tint (`drawWeapon`).
* Assets: `build_stinger` (plain amber and great black-purple textures), `stinger_coat` sound (`meat_sounds.py`),
  manual renders.
* Save: a `COAT hits tier` line in the player's dump; the coat ends with a death.
* Texts: item names and lores, a journal note "Stinger", the skill's lore line; glossary, where-is-x, manual.
* Tests: `tests/unit/hunter_stingers_test.cpp`; screenshot scenario `tests/scenarios/solved/hunter_stingers.txt`; test level
  `tests/levels/hunter_stingers`.

## Play-test

* `bin/game --play tests/play/hunter-stingers.txt`: the hunter with the skill, four scorpions, two giant scorpions and five rats.
* Kill scorpions: more than half leave a stinger (60 %).
* Use one: the status card shows 4; hit rats: each one is poisoned and the count drops; the fifth hit poisons
  nothing.
* Shoot with the bow while coated: the arrow poisons too.
