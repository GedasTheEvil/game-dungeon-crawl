# Decal normal maps: decals take the wall relief, cracks and carvings get their own

Status: solved 2026-12-08 (play-tested by the user). Was: implemented 2026-12-08, waiting for the user's play-test. Was: draft 2026-12-08, size M, needs nothing first.

## Idea

The follow-up of [surface-normal-maps](surface-normal-maps.feature.md): every wall now shows its relief under the
lamps, but the decals are drawn with no normal map (`drawDecalTile` after `drawCellSurfaces`, which ends with
`Lighting::setNormalMap(0)`). A decal is a flat lit patch on a relief wall: the joints and chips stop at its edge and
painted glyphs, stains, vines and the Duat scenes read as stickers, most of all as a torch passes.

Two steps:

1. Paint follows the stone: a decal is lit with the normal map of the wall it is on, sampled at the wall's UV (not
   the atlas UV), so the relief runs on under it unbroken.
2. Decals with depth of their own (cracks: grooves; glyph columns and rows, cartouche, wedjat, winged sun: sunk
   relief; roots) add their own relief on top, from a decal normal atlas.

Props (the 3D decor models) are out of scope: they are drawn textured only with baked lighting
(`drawDecorTile`), so a map would show nothing until they move to the dynamic lights, a separate change.

## Plan

* Shader (`render/lighting.cpp`): a second UV for the normal sample. Smallest form: a uniform `vec4 uNormalUv`
  (scale xy, offset zw) mapping `vUv` to the normal texture's UV, identity by default; `mappedNormal` takes the
  derivatives of that UV. Or a second vertex attribute if the uniform does not fit; implementer's choice.
* `wallQuad` (`graphics/dungeon/dungeon_render_decor.cpp`): bind the cell's back-wall normal map (`DecorSet::wallNormal`
  of the wall style there, as `bindWall` does) and set the mapping from the decal quad's atlas rect to the wall face's
  UV over the same rectangle (`cell.x`, `cell.y`, `size`; the mirror swaps u in the atlas only, not on the wall).
  Reset to identity and `setNormalMap(0)` after. Floor- and ceiling-anchored decals still sit on the back wall: same
  map. A cell without a wall map (if any) keeps the flat decal.
* Step 2, `tools/textures/decals.py`: a height per decal (cracks and carvings: sunk where painted, the rest flat),
  written as `media/textures/decorations/decals_n.png` in the atlas layout; the decal's own relief combined with the
  wall's in the shader (e.g. a second normal texture, or whiteout blend, only when a decal map is bound). Missing file:
  step 1 only, not an error. Inscription plates and the composed inscriptions (`drawInscription`) the same way if
  cheap, else a later draft.
* Toon mode: as the surfaces (lamps flat, ambient relief kept).
* Old saves: not touched (rendering and textures only).
* Tests: a scenario with decals on several wall kinds (plaster, limestone, basalt), a torch moving past, before and
  after (`tools/baseline.sh`); a crack and a glyph column close up.

## Implementation notes

* Shader: `uNormalUv` (vec4: scale, offset) maps `vUv` to the wall map's coordinates; `uOwnNormal` / `uOwnNormalTex`
  (unit past the wall map's) is the decal's own map on `vUv`, whiteout-blended over the wall's, its x / y flipped with
  the sign of the mapping (a mirrored decal, a mirrored wall). Own map without a wall map: alone.
* `Lighting::setNormalPlane` (the wall's u, v over the cell's x, y) + `mapNormalQuad` (per quad, from its corners and
  atlas rect): `wallQuad` and the inscription's quads (`render/inscription_draw.cpp`) call it, so composed
  inscriptions get the wall's relief too (no own map: the hieroglyph sheet has none). `DungeonView::beginWallNormal` /
  `endWallNormal` around the decal and the inscription.
* `tools/textures/decals.py` writes `decals_n.png` beside the atlas (`RELIEF`: per decal height in px and blur; cracks
  from their dark core only, the impact hole deeper; carvings sunk; growth raised; stain and the Duat scenes flat).
  The colour atlas is byte for byte the same.
* New scenario command `decal COL NAME|none [mirror]` (`Dungeon::PlaceDecal`), for the test and the play script.
* Tests: `tests/unit/surface_normal_maps_test.cpp` (the atlas's size, scenes flat, cracks and cartouche not),
  `scenario_script_test.cpp` (the command); scenario `tests/scenarios/solved/decal-normal-maps.txt` (limestone, plaster,
  sandstone, toon). Before / after (the two binds off): the panel of a scene and a glyph column take the wall's grain
  and joints; with the player's light head-on the change is subtle, a side torch shows it best.
* Old saves: not touched (rendering, textures and a test command only).

## Play-test

* `bin/game --play tests/play/decal-normal-maps.txt` (level 5, a row of decals, a torch at their right end): walk
  past them; the wall's joints and grain run on through the painted scenes and glyph panels, no flat patch.
* The cracks, the glyph column and the cartouche look carved, the roots stand out; their lit side follows the torch and
  your light as you pass.
* Toon mode (F1): looks as before.
