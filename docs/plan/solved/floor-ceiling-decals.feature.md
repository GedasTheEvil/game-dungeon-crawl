# Floor and ceiling decals: cracks, plants, mold and sand dust on the floor and ceiling strips

Status: solved 2026-12-08 (play-tested by the user). Was: implemented 2026-12-08, waiting for the user's play-test. Was: draft 2026-12-08, size M, needs nothing first.

## Idea

Every decal today is a quad on the back wall (`DECAL_DEFS`; the Floor and Ceiling anchors only put it at the wall's
bottom or top edge). The floor and the ceiling the camera sees as strips (`drawCellSurfaces`) carry nothing but their
texture, the sand edge and the poison drip's stain. Scattered decals on them make a room read as one place: a crack
that runs from the wall onto the floor, moss along the floor's back edge under wall vines, roots and mold on a cave
ceiling.

The user's rule: only cracks, plants (grass, small flowers, moss, lichen), mold and sand dust. Nothing that could read
as an interactive object, an item or a trap: no plates, holes, pits, puddles, stains that look like the poison drip's,
scorch marks, bones, glyphs or anything with a clear outline the player might try to step on, pick up or avoid.

## Plan

* Content, in a new atlas `media/textures/decorations/floor_decals.png` (+ `_n.png`, as `decals.py`; a new
  `tools/textures/floor_decals.py` or a section of `decals.py`, implementer's choice), drawn for the top-down strip:
  * floor: hairline cracks (a few, branching, no dark chips); moss and lichen patches; tufts of grass and a few small
    flowers along the back edge; damp mold blooms; a thin sand dusting (soft-edged, pale, sparse).
  * ceiling: hairline cracks; mold and lichen; root tips poking through (cave zones only, short, no hanging strands
    that cross the wall); a faint sand dusting in the desert zones.
  Low contrast, soft edges, no shape the size of a sub-cell or larger with a hard outline.
* Never confusable with gameplay: the sand dust must not look like a sand floor, a sand drift or the sand edge
  (`floorSandEdge`, `drawSandDrift`): far thinner and paler, never over a sand cell or beside one. No floor decal on a
  cell with a fixture or object on the floor (pressure plate, spikes, pit, trap, chest, lever, ladder foot), a water or
  basin cell, a shaped cell, a sand cell or the poison drip's floor cell; no ceiling decal over a ceiling trap or drip.
  `checkDressing` gains a check if the scatter's rules are not enough to guarantee it.
* Scatter only (`decor_scatter.cpp`, from the level seed as the wall decals): no editor layer, no level or save format
  change. A floor decal per cell at most, a ceiling one at most; per zone weights in `ZONE_LOOKS` (caves: moss, roots,
  mold; tombs: cracks, dust; desert: sand dust; gardens/cisterns: moss, flowers). Paired with the wall where cheap: a
  wall crack's cell more likely gets a floor crack under it, wall vines or creeper moss at the floor's back edge.
* Drawing: a quad lifted just off the floor / under the ceiling (as `SAND_EDGE_LIFT`), blended, depth write off,
  inside `drawCellSurfaces` after the floor / ceiling. Lit through the floor's / ceiling's normal map with
  `Lighting::setNormalPlane` + `mapNormalQuad` (plan decal-normal-maps; the plane in x and z: a `NormalPlane` over the
  quad's other axis, extend it if needed) and the atlas's own map (`setOwnNormalMap`).
* Old saves: not touched (scattered from the seed at load, as the wall decals; textures only).
* Tests: a unit test that no floor decal lands on a cell with a floor fixture / object, water, sand or a shape over the
  campaign levels; the atlas's size; a scenario through a cave, a tomb, the desert and a garden level, toon last.

## Implementation notes

* `FLAT_DECAL_DEFS` (`decor.h`): crack, cracks, moss, lichen, grass, flowers, mold, sand dust, root tips; where each
  may go, back edge or anywhere, size. `FlatDecalCell` (x, depth, mirror, flip) in `DecorLayout::floorDecal` /
  `ceilingDecal`, scattered by `scatterFlatDecals` (`decor_scatter.cpp`) after the surfaces: only on `isEmptyCell`
  without a shape (no object, fixture, water, sand, pit), a floor over rock and off a sand floor and its spill, a
  ceiling under rock, no sand dust beside sand. 14 % of floors, 10 % of ceilings; 50 % and the kind x4 under or over a
  wall decal it goes with (`pairsWith`: cracks with cracks, growth with moss and plants, roots and seepage with roots
  and mold). Zone weights `ZONE_FLAT_DECALS` (`zone_look.h`). About 3000 over the campaign.
* Drawn by `DungeonView::drawFlatDecal` in `drawCellSurfaces`, lifted as the sand edge, through the floor's / ceiling's
  normal map (`Lighting::NormalPlane` over x and depth) and the atlas's own.
* Art: `tools/textures/floor_decals.py` (imports `decals.py`'s helpers) writes `floor_decals.png` and `_n.png`.
  Quiet by request: no round or hard-edged shape (a first lichen of rings read as coins and was redone), mold
  powdery grey-white (never the poison drip's green), sand dust pale and sparse. Under the warm torch light greens turn
  olive: the moss and grass are a brighter green than the wall vines.
* New scenario command `flatdecal COL floor|ceiling NAME|none` (`Dungeon::PlaceFlatDecal`; a ceiling one goes up the
  column to the first ceiling: corridors two cells tall have theirs on the upper row).
* Tests: `decor_test.cpp` (every scattered one over the campaign off anything the player uses or avoids),
  `surface_normal_maps_test.cpp` (the atlas), `scenario_script_test.cpp`; scenario
  `tests/scenarios/solved/floor-ceiling-decals.txt` (every kind placed on limestone and sandstone, toon).
* No `checkDressing` check: the scatter's rule (`isEmptyCell`, no shape) already keeps them off every fixture and
  object, and the unit test holds it over the campaign.
* Old saves: not touched (scattered from the seed at load, nothing saved).

## Play-test

* `bin/game --level 1` (cave) and `bin/game --level 5` (bat galleries): the floor and ceiling strips show the odd
  crack, moss, grass, mold or root tips, quiet beside the wall decals.
* Nothing on the floor or ceiling looks like something to step on, avoid or pick up; traps, plates and items read as
  before.
* Now and then a wall crack has a crack below it, vines or creeper moss and grass at the floor's back edge.
