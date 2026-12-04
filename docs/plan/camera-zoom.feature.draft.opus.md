# Camera zoom in and out with the + and - keys

Status: draft 2026-12-04, size M, needs nothing first.

## Idea

The player picks how much of the level the camera shows: `+` comes closer (bigger models, less around), `-` pulls
back (more around). Today the camera sits at a fixed distance (`gMv.translate(0, -20, -70)`, fov 45 in
`game/draw.cpp`) and shows about 1.75 tiles either side of the player and 1.3 rows above (1280x720, measured in
[boss-fairness-audit](solved/boss-fairness-audit.feature.md)). Several boss attacks start farther out than that
([boss-offscreen-tells](boss-offscreen-tells.feature.draft.opus.md)).

## Plan

* A few fixed steps, not a free zoom: e.g. 0.8x, 1x (today), 1.25x, 1.5x of the camera's distance (or of the fov;
  implementer's choice, the distance keeps the perspective). The step eases in over about 0.2 s, no jump.
* Keys: `=` / `+` (main row and keypad) closer, `-` (both) farther; rebindable like the other keys
  (`level/input/bindings.*`, the [controls] names), shown in Options > Controls. Gamepad: none by default unless a free
  button fits. The keys work only while playing (no screen open): the map keeps its own `+` / `-` zoom.
* Saved in `settings.ini` (a game setting, not in the save game: no save format change). Default 1x.
* The farthest step stays inside what the game already handles:
  * the gameplay window (`ViewWindow`, 10x6 cells, `level/view_window.h`): monsters spawn and are seen in it. A camera
    that shows past it shows spawns pop in. Cap the farthest step so the view stays inside it (measure at 16:9 and at
    the widest window size).
  * the drawn window (`drawnWindow`, `DRAWN_EXTRA_*`): no undrawn level at the screen's edges.
  * the rows above and below: no rock face or ceiling gap shown past the level's top or bottom row.
* The edge zone: past 1x, what lies outside the 1x frame is the "edge zone", seen but dimmed. The 1x view stays the
  real view; the rest reads as side vision.
  * The level (walls, floor, decor, traps, items) is dimmed there by about 40-50%, not blacked out: a dark level must
    not turn black at the edges.
  * Monsters and their tells (windup clips, shots, the boss) are not dimmed: a boss's windup stays readable at the
    edge ([boss-offscreen-tells](boss-offscreen-tells.feature.draft.opus.md)).
  * A soft fade about half a tile wide, no hard frame (it should look like light, not a UI box). `MotionFx` already
    has a vignette and a tint: reuse them if they fit, else a pass that dims by screen position before the monsters
    are drawn.
  * The frame follows the 1x view (the player's place on the screen, the look keys' peek), at any window size.
  * At 1x and closer there is no edge zone.
* Cut-scenes (`CutShot`) keep their own camera; the zoom comes back after them.
* Check the look at each step: the HUD stays the same, text over monsters (names, damage numbers) stays readable at
  the farthest step, the toon ink lines and shadows hold up close.
* Balance: the farther view shows traps, ambushes and dark rooms sooner (the edge zone's dimming softens that). Light and darkness keep hiding what they hide
  today (the zoom must not light up unlit cells). If a level's surprise depends on the tight view, note it; don't
  change levels in this plan.
* Recordings and the playback: the zoom is view-only. Either recorded as an input op or not (implementer's choice);
  a playback must not break.
* With this in, [boss-offscreen-tells](boss-offscreen-tells.feature.draft.opus.md) keeps its edge marker (the player
  may play close up); its "camera pulls back" option can use the same zoom code.
* A unit test for the step logic (clamp, the ease, the setting read and written); a scenario screenshot at each step
  in a level 3 corridor and in Khepri's arena (lvl4).

## Play-test

* `bin/game --level 4`: press `-` a few times, then `+`. The view eases out and in by steps, stops at both ends, no
  pop-in of monsters at the screen's edge at the farthest step, no hole at the level's edges.
* Zoomed out: the level outside the normal view is darker, with a soft edge; Khepri stays bright there, and his
  pounce crouch is easy to see.
* Quit and start again: the zoom is the one you left.
* Open the map and press `+` / `-`: only the map zooms.
