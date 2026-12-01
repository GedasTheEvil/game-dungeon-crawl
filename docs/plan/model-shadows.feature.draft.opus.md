# Shadows for models: monsters, player, decor

Status: draft 2026-12-01, size L, needs nothing first.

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

## Play-test

* `bin/game --level 3` (or a play script by a torch-lit room with a monster and a statue).
* Walk past a torch: the player and the monsters have a shadow on the floor under them; a jump shrinks and fades it.
* Statues, jars and chests sit on the floor with a shadow; flames and beams have none.
* F1 toon mode: the shadows still fit the look.
* Options: turn Shadows off, they are gone; on again, back. The choice stays after a restart. 
