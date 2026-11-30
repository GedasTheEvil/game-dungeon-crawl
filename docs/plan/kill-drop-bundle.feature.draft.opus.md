# Kill drops lie on a bundle, not in a treasure chest

Status: draft 2026-11-30, size M, needs nothing first.

## Idea

The user (2026-11-30): what a slain monster leaves should come in a container that looks like something a monster
could drop, not a treasure chest.

Now: `Dungeon::dropChest` (`src/sim/dungeon/dungeon_monsters.cpp`) puts the kill's weapon (or a boss's amulet, a
ring) in a wooden chest (`Container::Chest`), already open, the item turning above it (`placeDroppedChest`,
`src/sim/dungeon/dungeon_interact.cpp`). A rat leaving a wooden chest looks odd, and more kill drops are coming
(potions: [monster-health-drops](monster-health-drops.feature.draft.sonet.md); meat and stingers:
[hunter-onuris](hunter-onuris.feature.draft.opus.md), [hunter-stingers](hunter-stingers.feature.draft.sonet.md)).

The agent's pick: a linen bundle, a scrap of old wrapped cloth lying open on the floor, the item above it. It fits
every kind (whatever the beast carried or swallowed; the tombs are full of linen) and reads as "loot" without
being a chest. Alternatives the implementer may take instead: a leather pouch, a small heap of sand and bones.

Mimics keep their own: a Chest of Seth leaves its chest, a Jar of Seth its broken jar (`mimicDeath`, the same
file). Only `dropChest` changes.

## Plan

* `Container::Bundle` (`src/level/containers.h`): a dropped-only look. `CONTAINER_DEFS` row (model
  `container_bundle`, a small scale, `openMs` 0: it is placed open, there is no opening clip). Bump
  `CONTAINER_COUNT`, `CONTAINER_NAMES`, `CONTAINER_GLYPHS` (pick a free glyph).
  * Never in a level: not in the decoration tiers' shares (`scatterDecor`), not a placed look in the editor or the
    level files; `levelcheck` fails a level that places one. Check every `CONTAINER_COUNT` loop for that.
* `dropChest` places a `Container::Bundle` instead of `Container::Chest` (the cursed flag as now). Rename it
  `dropLoot` (and its comment, `dungeon.h`), since it no longer drops a chest.
* Model: `tools/blender/models/containers.py` (Blender 5, docs/modeling.md): a crumpled square of off-white,
  stained linen, corners folded back, a loose cord, about a third of the chest's footprint, low. The item stands on
  it (`itemLift` near 0). Renders from the game's camera angle next to a chest and a jar.
* Draft map: the bundle's map mark (`level/ui/map_marks.h`): the same mark as a dropped chest has now, or its own
  small sprite (`tools/textures/map_marks.py`).
* `Dungeon::ChestCount` ("treasure chests not opened yet", read by scenarios): decide whether a bundle counts; a
  dropped chest was always open, so likely nothing changes. Check the exploration score and the run's stats don't
  count bundles as treasure found.
* Save and load: a dropped container saves its kind already (`droppedKind`); an old save's dropped chest loads
  as a chest (fine, no players yet).
* Glossary row: bundle (kill drop). The "Where is X" row for kill drops names it.
* Player manual: a line where kill drops are shown (a render).
* Unit test (`tests/unit/`, naming the plan): a kill drop places a bundle; a mimic still leaves its chest or jar;
  no level of the campaign and no levelgen output has a bundle.
* Boss abilities: none.

## Play-test

* `bin/game --play tests/play/kill-drop-bundle.txt`: a few monsters with a sure drop (`give` or a cheat that sets
  the drop rate), a Chest of Seth and a Jar of Seth.
* Kill them: each drop lies on a linen bundle, the item turning above it; pick it up as before.
* The Chest of Seth still leaves a chest, the Jar of Seth broken shards.
* The draft map shows the drop.
