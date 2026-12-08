# Decal normal maps: decals take the wall relief, cracks and carvings get their own

Status: draft 2026-12-08, size M, needs nothing first.

## Idea

The follow-up of [surface-normal-maps](solved/surface-normal-maps.feature.md): every wall now shows its relief under the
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

## Play-test

* `bin/game --level 5` and a level with plaster walls: walk past painted decals with a torch; the wall's joints and
  chips run on through the paint, no flat patch around the decal.
* Cracks and carved glyphs catch the light on the lamp's side and shift as you pass.
* Toon mode (F1): looks as before.
