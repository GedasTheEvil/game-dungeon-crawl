# Wall normal maps proof of concept: stone and sandstone walls

Status: solved 2026-12-07 (play-tested by the user). Was: implemented 2026-12-07, waiting for the user's play-test. Was: draft 2026-12-07, size M, needs nothing first.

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

## Implementation notes

* Stone walls first appear on level 5 (zones 0-1), sandstone on levels 33-41 (Seth's desert).
* The torches and the player's light sit nearly in front of the wall and the shader's Lambert is wrapped (0.3 constant),
  so the map needs steep slopes: `NORMAL_STRENGTH` 16 on the height blurred by `NORMAL_SOFTEN` 2.2 (less blur turns
  the grain into noise), `CAVITY_DEPTH` 2.6, the colour lifted by `NORMAL_LIFT` 1.06 (tilted normals catch less light
  on average).
* Toon mode: the map is off (the cel bands over the relief looked blotchy); toon walls show the cavity darkening only.
* Known seam: `wall_plaster_broken`'s bare stone half keeps the baked light beside a normal-mapped `wall_stone`.
* Scenario `tests/scenarios/solved/wall-normal-maps.txt` (level 5 cracked stone, level 33 worn sandstone, toon).

## Play-test

* `bin/game --play tests/play/wall-normal-maps.txt` (level 33, worn sandstone; god mode) and `bin/game --level 5`
  (stone): walk along the walls past the torches. Do joints, chips and cracks catch the light from the torch's side
  and shift as you pass, not look painted?
* Stone or sandstone walls next to other wall kinds: no odd brightness jump at the seam.
* Toon mode (F1): walls still look fine (flat, as intended).
* Worth expanding to the other walls, floors and ceilings?
