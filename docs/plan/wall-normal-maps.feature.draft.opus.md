# Wall normal maps proof of concept: stone and sandstone walls

Status: draft 2026-12-07, size M, needs nothing first.

## Idea

Wall relief (block joints, chips, cracks) is painted into the colour as fixed light from the upper left
(`relief()` / `finish()` in `tools/textures/surfaces.py`), so cracks look painted on: a torch passing by does not
change them. A normal map built from the same height field lets the per-pixel point lights (`src/render/lighting.cpp`)
shade the relief. Proof of concept on two wall kinds only; if it looks good, later drafts cover the other walls, floors
and ceilings (and maybe props via a bevel bake). Monsters and items are out of scope.

Decided with the user:
* Normal maps are optional: the engine tries `<name>_n.png`; without it the surface draws exactly as today.
* Toon mode does not matter (off by default, rarely used): ignore it there, or turn the map off in toon mode.
* Generated procedurally in `surfaces.py` (numpy), no Blender, no hand sculpting.

## Plan

* Scope, the two kinds whole (variants of one kind share their base and tile next to each other, so converting only
  one variant would leave seams of lit vs painted shading):
  * stone: `wall_stone`, `wall_stone_cracked`, `wall_stone_sand`
  * sandstone: `wall_sandstone`, `wall_sandstone_worn`
* Generator (`tools/textures/surfaces.py`):
  * For these five, write `media/textures/dungeon/<name>_n.png`: tangent-space normal from the gradient of `h`
    (the same `soften` + periodic `np.roll` differences as `relief()`, so it tiles), RGB = n * 0.5 + 0.5. Strength is a
    tunable constant per kind.
  * Their colour texture drops the directional part of `relief()` (else the light counts twice and fights the torches)
    but keeps a cavity darkening in deep parts (joints, crack bottoms): it reads well and no point light gives it.
  * Image top = top of the wall: mind the y sign (image rows go down, wall v goes up).
  * The other textures stay byte-identical (check with `git status` after a full run).
* Engine:
  * Load the optional `_n.png` next to each dungeon texture (`src/graphics/assets.cpp`, `WALL_STYLE_NAMES` in
    `src/level/decor.h`); missing is not an error, not even a log line.
  * Shader (`lighting.cpp`, GLSL 330): a second sampler and a flag "has normal map". Tangent frame per pixel from
    `dFdx`/`dFdy` of position and UV (no tangent attribute needed), or from the wall quad's known facing, the
    implementer's choice. Flag off = today's code path, so models, floors, ceilings and other walls do not change.
  * Toon mode: normal map off (or just left on if it looks fine).
  * Shadow maps and the metal mask keep working on these walls.
* Old saves: not touched (textures only).
* Size: five extra 512 x 512 PNGs.
* Tests: a scenario in `tests/scenarios/` in a room with stone walls and one with sandstone (cracked / worn variant in
  view), a torch or the player's light moving along the wall; screenshots before (`tools/baseline.sh`) and after, at
  the normal camera, plus one close shot. A unit test that a missing `_n.png` loads fine and draws the flag off.

## Play-test

* `bin/game --level N` (pick a level 1 to 5 with stone and sandstone walls; the implementer names it): walk along
  stone and sandstone walls with a torch. Do joints, chips and cracks catch the light and move with it, not look
  painted?
* The stone/sandstone walls next to other wall kinds: no odd brightness jump at the seam.
* Toon mode on: walls still look fine.
* Worth expanding to the other walls, floors and ceilings?
