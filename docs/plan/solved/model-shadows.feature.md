# Shadows for models: monsters, player, decor

Status: solved 2026-12-02 (play-tested by the user). Was: implemented 2026-12-02, waiting for the user's play-test. Was: draft 2026-12-01, size L, needs nothing first.

## Idea

Models (monsters, the player, decor props) cast no shadow now: they float over the floor and the back wall. Give them
shadows so they sit in the scene (user, 2026-12-01: monsters, player, decor).

What is there now: the world shader (`src/render/lighting.cpp`, GLSL 330 core) lights per pixel with up to 16 point
lights (`MAX_LIGHTS`: torches, braziers, oil lamps, the player's light, burning bodies, sun beams) over a zone ambient,
toon bands (F1) and ink outlines. No shadow maps, no blob shadows: "shadow" in `src/` is only UI drop shadows.

## Plan

Pick the approach after a look at the scene and a cost test (llvmpipe in the scenario runs is slow: watch
`SCENARIO_TIMES`, [performance-testing.md](../../performance-testing.md)). Options, cheapest first:

* **Contact (blob) shadows**: a soft dark ellipse on the floor under each model, sized by its footprint, fading with
  its height above the floor (a flyer, a leap, a climber high up: smaller, fainter). Cheap, works with any number of
  lights, reads well in toon mode. Floor only: no shadow on the back wall.
* **Projected shadows from the nearest light**: the model's silhouette flattened onto the floor and the back wall
  (planar projection matrix) from the strongest light near it, darkening and stretching as the model walks past a
  torch. More drama; a second draw of each model; take care on stairs, sub-cell shapes and water.
* **Shadow maps**: real shadows from the lights. Point lights need cube maps per light (16 lights: too costly); only
  worth it for one or two key lights. Heaviest; last resort.

Suggested: contact shadows for all models first (the base), projected or mapped shadows from the one or two nearest
lights on top only if the look calls for it and the cost allows.

Either way:

* Every model kind: monsters (bosses too), the player, decor props (statues, shrines, jars, chests, containers), dropped
  items and balls where they stand on the floor. Not: emissive draws (flames, portals, beams), the inventory's
  orthographic models.
* The shadow lands on what is below: the floor, a step, a platform, a sub-cell shape, not the void below a ledge;
  on water a faint one or none.
* Fits the look: dark and soft, a little cool like the toon's dark band; in toon mode a hard edged one; ink outlines
  do not outline it.
* A Shadows on/off option in Options, required (user, 2026-12-01): saved with the other settings
  ([settings.md](../../settings.md)), the screen per [ui.md](../../ui.md). Off: no shadow draw at all (no cost). Default on.
  A quality level on top is the implementer's choice.
* A scenario with screenshots: a monster by a torch, the player mid-jump, a statue, a flyer, a climber on a wall.

## Implemented

Options > Graphics > Shadows is a choice of three (user, 2026-12-02, after the first play-test: "the circle blob is
not what I had in mind"; keep it as the basic level, so low-end laptops run it too): `shadows = off / basic / realistic`
in `[graphics]` (an old `on` reads as basic), default **basic**; scenario command `shadows off|basic|realistic`.

* **Basic**: contact shadows, one soft patch per model, drawn after the opaque scene with depth writes off (no ink
  lines), premultiplied so the haze takes it far away. Casters: the monsters (not hidden ones under the sand), the
  player, the rolling dung balls, the props (not the web, the water props, the landing heaps), the containers, the
  kill-drop bundles, the dragged stones, the mirror stands. The patch finds the floor under it in the map (a step, a
  platform, sub-cells), shrinks to 45 % and fades out over 2.5 tiles of height, stops at a ledge or a step face, none
  over a shaft or on deep water, under a basin's water at 45 %, on a sand drift's top. Toon: hard edged.
* **Realistic**: shadow maps (`ShadowMaps`, `src/render/shadow_maps.cpp`). Every model draw of the frame (the cells'
  props and objects, the drops, the monsters, the balls, the player and the weapon in hand) is first walked and
  recorded, not drawn (`DungeonView::captureCasters`, `AnimatedModel::draw`); `Lighting::commit` then renders a
  512 x 512 depth cube map round each of the 6 casting lights nearest the view's middle (culled per face), and the
  world shader darkens what a model hides from each light, with an 8-tap soft edge, a normal offset and a bias
  against acne. So the shadows land on the floor, the walls, the ceiling and on the models themselves, long and
  stretched by a torch, turning as the player walks by. Which lights cast (`LightDef::shadow`): torches, braziers,
  oil lamps, light shafts, sun beams at full; the player's own light at 0.8 (its silhouettes on the back wall are what
  reads best from the side camera; at full the club held by the chest blacked out a whole wall patch); burning bodies
  and shots none. A light farther than 260 eye units from the view's middle casts none, fading over the last 70.
  Only the models cast: the level's own walls and blocks do not (the lights still reach through them as before).
  Cost on llvmpipe at 1280 x 720 (worst case, no GPU): about 26 ms a frame off, 30 basic, 60 realistic.
* Scenario `tests/scenarios/solved/model_shadows.txt` (each level side by side); the render snapshots: the Graphics tab, the
  props at Realistic (`world-props_shadows_realistic`).

## Play-test

* `bin/game --level 3`, Options > Graphics > Shadows: Realistic. Walk past the torches: the player, the monsters and
  the props throw shadows on the floor and the back wall that stretch and turn with the lights; a jump lifts them off.
* Basic: a soft patch under each figure and prop instead; Off: none. Each stays after a restart.
* F1 toon mode at each level: the shadows still fit the look (hard edged at Basic).
* Realistic on a weaker machine: the frame rate stays playable (the frame rate cap off shows it).

## Play-test feedback

### Round 1 (2026-12-02)

- [x] The circle blob is not what was meant: realistic shadows of the player, monsters and map objects, from the lights. Keep the blob as Basic: the option is Off / Basic / Realistic, so low-end laptops run it too
