# Brazier on a raised sub-cell step: its fire and light stay at the cell floor, under the bowl

Status: solved 2026-12-08 (play-tested by the user). Was: implemented 2026-12-08, waiting for the user's play-test. Was: draft 2026-12-08, size S, needs nothing first.

Screenshot: [bezier-fire-where.png](../screenshots/bezier-fire-where.png). A brazier stands on a raised shaped cell (a
step). Its fire burns between the legs, at the cell's bottom floor, not in the bowl.

## Repro

1. A level with a brazier (or an oil lamp) on a shaped cell whose floor under its middle is raised (a step, a
   quarter or half tile high). Write a scenario for it in `tests/scenarios/`.
2. Look at it.

## Expected

The flame sits on the charcoal in the bowl (the lamp's on its wick), and its light comes from there.

## Actual

The prop is drawn lifted, the flame and its light are not. Cause:

* `DungeonView::drawCellModels` (`src/graphics/dungeon/dungeon_render.cpp`) lifts the prop by
  `floorHeight(tile, 0.5f) * TILE_SIZE` on a shaped cell (plan subcell-physics).
* The flame comes from `flamesAt` (`src/level/decor_scatter.cpp`, `BRAZIER_FIRE` / `LAMP_FIRE` / `TORCH_FIRE`, prop
  space) and `flameSource` (`dungeon_render_decor.cpp`) with no lift, in every user: `DungeonView::drawFires` (the
  fire, the snuffed flame fading, the cook smoke) and `DungeonView::addLights` (the light).

## Fix

One place for the lift: give `flameSource` (or a helper beside it) the cell's tile and add the same `raised` as
`drawCellModels` to y, for braziers and lamps (they are props). A wall torch (`layout.torch`) is on the back wall, not
a prop: check whether its model is lifted too (`drawDecorTile` draws it inside the lifted frame?) and lift its flame
the same way, or not, to match the model. Share the `raised` formula with `drawCellModels` (one function), don't copy
it. Check other flame users too (`grep -rn flamesAt src`): any one that places the flame in the world (fire arrows lit
at a brazier, the light shunners' lit cells only count cells, those need nothing).

## Fixed when

* A test that names the plan fails before the fix and passes after it: e.g. a unit test on the flame's world y for a
  brazier on a raised shaped cell vs a flat one (differ by the step height), or a scenario screenshot.
* A brazier on a flat cell and in half water looks as before.

## Play-test

* A play script (`tests/play/raised-prop-flame.txt`) next to a brazier on a step: the fire burns in the bowl and the
  light on the wall rises with it.
