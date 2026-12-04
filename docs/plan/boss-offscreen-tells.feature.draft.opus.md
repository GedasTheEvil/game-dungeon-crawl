# Off-screen tells: boss attacks that start outside the view

Status: draft 2026-12-04, size M, needs nothing first.

## Idea

From [boss-fairness-audit](solved/boss-fairness-audit.feature.md) (Off-screen hits): the camera shows about 1.75 tiles either
side of the player (1280x720, measured with Khepri's hitbox: his edge comes on the screen at a 1.5-tile gap), and
about 1.3 rows above. Several boss attacks start farther out:

| Boss | Attack | Reach (tiles) |
|---|---|---|
| Bat of Shezmu (lvl9) | screech, 90° cone; he also flies up to 2 rows above in a 3-row room | 5 |
| Khepri (lvl4) | pounce (the leap starts off the screen) | 1.2 to 3.5 |
| Apep (lvl27) | spit, a fan of three that blinds | 2.5 |
| Anubis boss (lvl54) | fire bolt | 2.0 |
| High Priest (lvl18) | purple bolt | 1.8 |
| Seth (lvl37) | roar (shoves, hurts); his charge starts 2.5 to 7 out, the blow lands on the screen | 2.0 |

Each has a tell (a windup clip, a sound), but the clip plays off the screen. Salt and Sanctuary's arenas got this
complaint.

## Plan

* A marker at the screen's edge on the boss's side (a small arrow or eye in the HUD's look, [ui.md](../ui.md)) while
  the boss is off the screen; it flashes during a windup (screech tell, pounce crouch, ranged clip up to the release).
  Minions' shots too, if cheap.
* Where the sim knows a windup is running: the `Monster` clip state; the screen side from the drawn window
  (`drawnWindow`, `level/view_window.h`) or the camera's projection, not the 10x6 gameplay window (that is wider than
  what the camera shows).
* Or (implementer's choice, cheaper): in a boss fight the camera pulls back a little (the cut-scene camera has a way
  to move, `CutShot`) so 2.5 tiles fit either side. Check the arenas' look at that distance.
* A unit test for the marker's state (side, flashing during the windup); a scenario screenshot per boss above.

## Play-test

* `bin/game --play tests/play/boss-offscreen-tells.txt` (Apep's room): back away from Apep; while he is off the screen
  the edge marker shows on his side and flashes before each spit.
