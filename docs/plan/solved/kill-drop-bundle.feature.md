# Kill drops lie on a bundle, not in a treasure chest

Status: solved 2026-12-01 (play-tested by the user). Was: implemented 2026-11-30, waiting for the user's play-test. Was: draft 2026-11-30, size L, needs nothing first.

## Idea

The user (2026-11-30): what a slain monster leaves should come in a container that looks like something a monster
could drop, not a treasure chest.

Now: `Dungeon::dropChest` (`src/sim/dungeon/dungeon_monsters.cpp`) puts the kill's weapon (or a boss's amulet, a
ring) in a wooden chest (`Container::Chest`), already open, the item turning above it (`placeDroppedChest`,
`src/sim/dungeon/dungeon_interact.cpp`). A rat leaving a wooden chest looks odd, and more kill drops are coming
(potions: [monster-health-drops](../monster-health-drops.feature.draft.sonet.md); meat and stingers:
[hunter-onuris](../hunter-onuris.feature.draft.opus.md), [hunter-stingers](../hunter-stingers.feature.draft.sonet.md)).

The agent's pick: a linen bundle, a scrap of old wrapped cloth lying open on the floor, the item above it. It fits
every kind (whatever the beast carried or swallowed; the tombs are full of linen) and reads as "loot" without
being a chest. Alternatives the implementer may take instead: a leather pouch, a small heap of sand and bones.

Mimics keep their own: a Chest of Seth leaves its chest, a Jar of Seth its broken jar (`mimicDeath`, the same
file). Only the kill drop (`dropChest`) changes.

## Plan

* `Container::Bundle` (`src/level/containers.h`): a dropped-only look. `CONTAINER_DEFS` row (model
  `container_bundle`, a small scale, `openMs` 0: it is placed open, there is no opening clip). Bump
  `CONTAINER_COUNT`, `CONTAINER_NAMES`, `CONTAINER_GLYPHS` (pick a free glyph).
  * Never in a level: not in the decoration tiers' shares (`scatterDecor`), not a placed look in the editor or the
    level files; `levelcheck` fails a level that places one. Check every `CONTAINER_COUNT` loop for that.
* `dropChest` places a `Container::Bundle` instead of `Container::Chest` (the cursed flag as now). Rename it
  `dropLoot` (and its comment, `dungeon.h`), since it no longer drops a chest.
* Groundwork for the drop plans after this one (architecture review, 2026-11-30): plans
  [monster-health-drops](../monster-health-drops.feature.draft.sonet.md), [hunter-onuris](../hunter-onuris.feature.draft.opus.md)
  and [hunter-stingers](../hunter-stingers.feature.draft.sonet.md) add more drops to a kill. They need this first, so
  none of them widens the path on its own. No new drop and no change to any drop rate here: the game plays as before
  apart from the bundle.
  * A kill leaves a list: `Monster::drop` (`monster.h`, now one `std::optional<ItemKind>`) and `SetDrop` /
    `TakeDrop` take and give a list of items (empty: nothing). `RollKillDrop` still gives at most one; the
    later plans append to the list.
  * `dropLoot(mon, items, cursed)`: one bundle per item. The first on the cell where it lands now (the floor search
    as now: fall, then up to `MAX_SIDE` cells to each side), the rest on the next free floor cells beside it (not a
    cell that already holds a container or a treasure). An item with no free cell is lost, as a drop over a pit is
    now. A dropped container keeps one item (the tile's `Treasure`), so it is one bundle per item, not a list in one
    bundle.
  * The kill's rolls apart from the early returns: `Dungeon::rewardKill` returns before any drop for a minion and a
    mimic (`dungeon_monsters.cpp`). Split it so each roll says which kills it applies to (today: `RollKillDrop` for
    kills that are not a minion's or a mimic's, as now), e.g. a small `rollKillDrops(mon)` that builds the list.
    The later plans add their roll there with their own rule (health-drops: minions and mimics roll too;
    hunter-onuris: no minions). A mimic's own chest or jar (`updateMimicChest`) stays apart.
  * Save: a dropped container's kind and flags as separate values, not one character per mix
    (`dungeon_io.cpp`, `DROPPED*` chars: jar, cursed, emptied are already 7 chars; a bundle would double them).
    E.g. the open/emptied char as now plus the dropped kind's index and the cursed flag. Old saves: load their
    chars as now (or drop them; no players yet, AGENTS.md).
  * Unit tests for the groundwork: a kill with a list of three items leaves three bundles on three cells next to
    each other; with no free cell beside, the rest are lost and nothing lands on a container; a minion and a mimic
    still leave no `RollKillDrop` drop; save and load keep a bundle, a cursed chest, a jar and their emptied state.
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

## Implementation notes

* `Container::Bundle` sits past `PLACED_CONTAINER_COUNT` (7): the level reader, the editor brushes, the scatter,
  `PlaceContainer` (scenario `container`) and `CONTAINER_GLYPHS` stop at it, so no level can place one (a level file
  with kind 7 fails to load: "unknown container 7"). `CONTAINER_COUNT` (8) is for the models and names only.
* Size: a third of the chest's footprint was a sliver from the game's camera; the bundle is about a chest wide
  (scale 10), its rim bunched up and its corners folded back so it reads from the side.
* The cursed mimic's chest stays a cell's container (`dropMimicChest`: `lootCell`, `placeDroppedChest`).
* A kill's drop is a `Dungeon::FloorDrop`, not a cell's container (play-test round 2): any number to a cell, beside a
  chest too; the cell's container (Take there) comes first.
* `ChestCount` does not count a drop (only cell containers); taking one counts in the run's treasures as a chest.
* Draft map: a drop shows the treasure mark, a taken one "treasure, taken", where the cell shows nothing else.
* Scenario `killdrops N` sets the kill's weapon drop chance (for the play script and the tests).

## Play-test

* `bin/game --play tests/play/kill-drop-bundle.txt`: three rats that always drop a weapon (`killdrops 100`), a chest
  and a jar for scale, a Chest of Seth and a Jar of Seth further right.
* Kill the rats: each drop lies on a scrap of linen, the weapon turning over it; walk up and take it (`E`).
* The linen stays once emptied; a second drop never lands on it or on the chest or jar.
* Hit the Chest of Seth and the Jar of Seth, kill them: a chest and broken shards, no linen.
* The draft map (`M`) marks each drop as a treasure.

## Play-test feedback

### Round 1 (2026-11-30)

- [x] the bundle appears where the rat was initially, not where it died. Cause (the session's recording replayed): a
  drop was drawn at its cell's centre; when the death cell already held a drop, the next cell (right first) took it,
  up to a tile and a half from the body, here on the first rat's spawn spot. Now `dropLoot` puts it where the body
  lies, shifted at most `DROPPED_SHIFT_MAX` (0.35 tile) from its cell's centre (`ContainerCell::shift`, saved in the
  `drops:` list), the side nearer the body first. Test: "a kill's drop lies where the monster died" in
  `tests/unit/kill_drop_bundle_test.cpp`.

### Round 2 (2026-11-30)

- [x] still not fixed: two of three bundles lie well away from their rats (screenshot
  `docs/plan/screenshots/bundle-wat.png`). Cause (the recording replayed, screenshot at the same tick): a drop was a
  cell's container and a cell holds one (its item is the cell's object). Rats died at x 8.42, 8.55 and 9.38: the
  second and third found their cells taken and went one cell on, 0.6 and 0.8 tile from the body, which at the
  game's camera looks like two rat lengths. The user asked why a cell cannot hold several. Now a kill's drop is not a
  container: `Dungeon::FloorDrop` (x, row, item, taken), any number to a cell, each under its body (`dropLoot`, a
  kill's further items `FLOOR_DROP_SPREAD` apart round it), lost only over a pit, rock or a trap (`floorRow`). Take
  picks the nearest within `FLOOR_DROP_REACH` of the player (`floorDropHere`, `takeFloorDrop`; the finds as a
  chest's, `findLoot`); drawn by `DungeonView::drawFloorDrops`; the draft map shows a treasure mark
  (`FloorDropsIn`); saved in the `floordrops:` list (`dungeon_io.cpp`). A dead cursed mimic's chest stays a cell's
  container (`dropMimicChest`). Test: "a kill's drop lies where the monster died, also in a cell that already holds
  one" in `tests/unit/kill_drop_bundle_test.cpp`.
