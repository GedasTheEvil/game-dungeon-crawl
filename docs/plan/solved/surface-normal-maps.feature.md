# Normal maps for every dungeon wall, floor and ceiling

Status: solved 2026-12-07 (play-tested by the user). Was: implemented 2026-12-07, waiting for the user's play-test. Was: draft 2026-12-07, size M, needs nothing first.

## Idea

The follow-up of [wall-normal-maps](wall-normal-maps.feature.md) (play-tested ok on stone and sandstone): every
surface texture in `media/textures/dungeon/` gets its `<name>_n.png`, so the lights shade the relief everywhere and
no wall kind keeps the baked upper-left light next to a normal-mapped one (the `wall_plaster_broken` seam).

## Plan

* `tools/textures/surfaces.py`: `finish()` itself leaves the relief to the lights (cavity darkening in the colour, the
  normal map beside it), its strength scaled from the baked one as the pilot's (5 -> 16). `main()` writes the map of
  every texture but `floor_sand_edge` (an RGBA overlay drawn over a floor). `plastered()` blends the stone's and the
  plaster's maps by the plaster mask and adds the plaster's lip from the mask's (non-wrapping) gradient.
* Engine: the optional maps for floors and ceilings too (`DecorSet`), bound with their texture wherever
  one is drawn (cell surfaces, sub-cell blocks, the sand drifts); the sand-edge overlay and everything else drawn
  without one.
* Old saves: not touched (textures only).
* Tests: the unit test covers every surface; a scenario through the zones (cave, stone, plaster, wet stone, desert,
  basalt, granite) before and after.

## Implementation notes

* `finish()` writes the map for every texture (slopes 3.2x the old baked strength, cavity 0.52x); `relief()` is gone,
  `baked()` keeps the rock face's old look (seen from afar, lit by far lights head-on, a map showed little there and
  the face went flat).
* The ambient light now shades a normal-mapped surface from the upper left (`ambientRelief`, undoing the 3.2 scale),
  so the parts no lamp reaches keep the old carved look; the lamps light it from where they are.
* The cavity only darkens narrow hollows (`CAVITY_REACH` 3.5 px: joints, cracks, chips), and barely on the rough
  rock (`ROUGH_HOLLOWS` 0.2): wider, it turned the rock's lumps and grain into dark speckles.
* Toon mode: the lamps light the relief flat, the ambient part stays.
* Scenario `tests/scenarios/solved/surface-normal-maps.txt`: one shot per stone (levels 1, 5, 21, 30, 33, 44, 50) and toon.

## Play-test

* `bin/game --level 5` (limestone blocks), `bin/game --level 1` (cave rock) and `bin/game --play
  tests/play/surface-normal-maps.txt` (level 44, basalt, god mode): walls, floors and ceilings catch the torchlight
  from the light's side and shift as you pass.
* Away from the lamps the relief still reads (no flat or speckled patches); no seams between wall styles.
* Toon mode (F1): looks as before.
