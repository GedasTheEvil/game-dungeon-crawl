# Shadows for models: monsters, player, decor

Status: implemented 2026-12-02, waiting for the user's play-test. Was: draft 2026-12-01, size L, needs nothing first.

## Idea

Models (monsters, the player, decor props) cast no shadow now: they float over the floor and the back wall. Give them
shadows so they sit in the scene (user, 2026-12-01: monsters, player, decor).

What is there now: the world shader (`src/render/lighting.cpp`, GLSL 330 core) lights per pixel with up to 16 point
lights (`MAX_LIGHTS`: torches, braziers, oil lamps, the player's light, burning bodies, sun beams) over a zone ambient,
toon bands (F1) and ink outlines. No shadow maps, no blob shadows: "shadow" in `src/` is only UI drop shadows.

## Plan

Pick the approach after a look at the scene and a cost test (llvmpipe in the scenario runs is slow: watch
`SCENARIO_TIMES`, [performance-testing.md](../performance-testing.md)). Options, cheapest first:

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
  ([settings.md](../settings.md)), the screen per [ui.md](../ui.md). Off: no shadow draw at all (no cost). Default on.
  A quality level on top is the implementer's choice.
* A scenario with screenshots: a monster by a torch, the player mid-jump, a statue, a flyer, a climber on a wall.

## Implemented

* Contact shadows only (the base the draft suggests): one soft patch per model, drawn after the opaque scene with
  depth writes off (no ink lines), premultiplied so the haze takes it far away. No projected or mapped shadows: the
  contact ones read well from the low camera, cost one quad per model, and stay the same with any number of lights.
  No quality level.
* Casters: the monsters (not hidden ones under the sand), the player, the rolling dung balls, the props (not the web,
  the water props, the landing heaps), the containers, the kill-drop bundles, the dragged stones, the mirror stands.
  Keys and pages float: none.
* The patch finds the floor under it in the map (a step, a platform, sub-cells), shrinks to 45 % and fades out over
  2.5 tiles of height, stops at a ledge or a step face, none over a shaft or on deep water, under the water of a
  basin at 45 %, on a sand drift's top. Toon mode: hard edged, a little lighter.
* Options > Graphics > Shadows (`shadows` in `[graphics]`, default on), scenario command `shadows on|off`.
* Scenario `tests/scenarios/model_shadows.txt`; the render snapshots refreshed, a snapshot of the Graphics tab added.

## Play-test

* `bin/game --level 3`: walk past the torches; the player and the monsters have a dark patch on the floor under them,
  a jump shrinks and fades it.
* Jars, statues and chests sit on the floor with a patch; flames, beams and the floating keys have none.
* F1 toon mode: the patches are hard edged and still fit the look.
* Options > Graphics > Shadows off: they are gone; on again, back; the choice stays after a restart.
