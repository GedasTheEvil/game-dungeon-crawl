# Hunt of Onuris: scorpion stingers coat the weapon with poison for a few hits

Status: draft 2026-11-30, size M, needs first: [hunter-onuris](hunter-onuris.feature.draft.opus.md).

## Idea

The second body part of the hunter's skill (the user's idea, 2026-11-30): with Hunt of Onuris learnt, a slain
scorpion may leave its stinger. Used like a potion, it coats the hunter's weapons with venom: the next 4 hits poison
(the user: "about 3 to 5 hits").

## Plan

* `ItemKind::Stinger` (`src/level/rules/items.*`), the part of the scorpion and the giant scorpion in the part table
  of [hunter-onuris](hunter-onuris.feature.draft.opus.md); same drop rate and rules (60 %, rank II 80 %). The
  scorpion queen (boss) leaves a great stinger: `ItemKind::GreatStinger`, 6 hits and a stronger poison.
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

## Play-test

* `bin/game --play tests/play/hunter-stingers.txt`: the hunter with the skill, scorpions and a few rats.
* Kill scorpions: about half leave a stinger.
* Use one: the status card shows 4; hit rats: each one is poisoned and the count drops; the fifth hit poisons
  nothing.
* Shoot with the bow while coated: the arrow poisons too.
