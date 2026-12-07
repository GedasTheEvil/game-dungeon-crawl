# Off-screen tells: boss attacks that start outside the view

Status: draft 2026-12-04, size M, needs nothing first.

## Idea

From [boss-fairness-audit](solved/boss-fairness-audit.feature.md) (Off-screen hits): at 1x the camera shows about 1.75
tiles either side of the player (1280x720, measured with Khepri's hitbox: his edge comes on the screen at a 1.5-tile
gap), and about 1.3 rows above. Several boss attacks start farther out:

| Boss | Attack | Reach (tiles) | Seen at the 150 % zoom (about 2.5 tiles at 16:9)? |
|---|---|---|---|
| Bat of Shezmu (lvl9) | screech, 90° cone; he also flies up to 2 rows above in a 3-row room | 5 | no |
| Khepri (lvl4) | pounce (the leap starts off the screen) | 1.2 to 3.5 | partly |
| Apep (lvl27) | spit, a fan of three that blinds | 2.5 | at the edge |
| Anubis boss (lvl54) | fire bolt | 2.0 | yes |
| High Priest (lvl18) | purple bolt | 1.8 | yes |
| Seth (lvl37) | roar (shoves, hurts) 2.0: yes; his charge's windup 2.5 to 7 out (the blow lands on the screen) | 2.0 / 7 | roar yes, charge no |

Each has a tell (a windup clip, a sound), but the clip plays off the screen. Salt and Sanctuary's arenas got this
complaint. No play data: the death log ([death-log](solved/death-log.tooling.md)) is empty so far, and the user has not
reported it; the reaches are measured.

[camera-zoom](solved/camera-zoom.feature.md) (solved) already gives most of a fix: the zoom steps (80 / 100 / 125 /
150 %), the ease, the cap at the gameplay window, and the edge zone where monsters and their tells are not dimmed.
This plan uses it in boss fights and adds an edge marker for what the zoom cannot show (the zoom's cap keeps it
inside the gameplay window, and the player may play at 100 % or closer).

## Plan

Two parts, both in. No new tool or package needed: the zoom code, `toScreen`, the HUD parts and the scenario
screenshots cover it.

### 1. The boss-fight pull-back (small)

* While a boss fight runs (`Dungeon::Boss()` not null, no cut-scene), the camera eases to the farthest step this
  window allows (`cameraZoomFarthest`), or stays at the player's setting if that is farther. After the fight (the
  boss dead, the player out of the room, a load) it eases back to the setting. View only: the setting in
  `settings.ini` is not changed, nothing is saved.
* Where: the zoom target in `drawGameplay` (`game/draw.cpp`, the `gZoom.Step` call); the target choice as a pure
  function next to `cameraZoomTarget` (`level/input/camera_zoom.*`), e.g. `cameraZoomFightTarget(setting, farthest,
  inFight)`. The ease (`CameraZoomEase`, about 0.2 s) and the cut-scene's jump to 1x stay as they are.
* The zoom keys in a fight: they change the setting as today; the fight target is still the farther of the two.
  (Implementer's choice: let `-` in a fight lower the pull-back for that fight; then say so in the manual.)
* At 32:9 the cap is 100 %: no pull-back there (already sees 3.7 tiles).
* An option in the options screen ("Pull back in boss fights", on by default), saved in `settings.ini` with a default
  for old files (`level/files/settings_ini.cpp`). Implementer's choice to leave the option out if the pull-back looks
  fine in every arena.

### 2. The edge marker (the bulk)

* A marker at the screen's edge on the boss's side while the boss is off the screen (its body's centre outside the
  drawn frame, or above the top). A small arrow or eye in the HUD's look ([ui.md](../ui.md)), at the boss's screen
  height clamped into the frame. It flashes while the boss winds up.
* The screen point: `toScreen` (`game/draw.cpp`) of the boss's centre, the same projection the world was drawn with
  (so it follows the zoom, the peek and the shake). Not the 10x6 gameplay window: that is wider than the screen.
* The windup, one query on the sim: `Monster::Telling()` (`sim/monster/monster.h`), true while any tell runs:
  * the screech tell: `Screeching()`;
  * a ranged clip before its release: `AttackingRanged() && !ShotReleased()` (Apep's spit, the bolts);
  * a charge's windup: `charge.phase == ChargePhase::Windup` (Seth; Sobek gets it free);
  * a pounce: `pouncing()`. There is no crouch before the leap today, so the marker flashes from the take-off; adding
    a crouch is a gameplay change, not in this plan (a new draft if the play-test still finds Khepri unreadable);
  * a roll's windup and a grab's tell, if cheap (the bosses above do not need them).
* The marker's state as a pure function, header only (e.g. `ui/hud/edge_tell.h`): from the screen point and
  `Telling()` it gives none / left / right / top, the clamped position and whether it flashes. Drawn in the HUD pass
  next to `BossBar::draw` (`game/draw.cpp`, `ui/hud/boss_bar.*`); not in cut-scenes, not on the death screen.
* Minions' shots too: only if it falls out of the same code (a shot from off the screen, `Telling()` on the minion).
  Otherwise leave them.

### Tests

* Unit: the fight target (setting, cap, in a fight or not, 32:9); the marker's state (on the screen: none; left,
  right, top; the clamp; flashes only while telling).
* A scenario per boss in the table (`tests/scenarios/boss-offscreen-tells-*.txt`, play scripts that set the stats and
  gear for the deep ones): a screenshot at a windup with the boss off the screen at 100 % without the pull-back (the
  marker flashing), and one with the pull-back on (the boss in view where the table says so). Check the arenas' look at
  the farthest step (walls, the room's ends, the edge zone's dimming).

### Old saves

Nothing saved changes: the pull-back and the marker are view state. A new `settings.ini` key, if the option is added,
defaults to on for old files.

## Play-test

* `bin/game --play tests/play/boss-offscreen-tells.txt` (Apep's room, lvl27): with the zoom at 100 %, walk in: the
  camera pulls back as the fight starts and goes back after. Back away from Apep until he is off the screen: the edge
  marker shows on his side and flashes before each spit.
* `bin/game --level 4` (Khepri): at 100 % the camera pulls back in the fight; when he pounces from off the screen,
  the marker flashes on his side.
