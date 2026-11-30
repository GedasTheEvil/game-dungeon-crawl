# Play the recordings in the game: Extras > Recordings, a playback speed, the camera free

Status: solved 2026-11-30 (play-tested by the user). Was: implemented 2026-11-30, waiting for the user's play-test. Was: draft 2026-11-30, size L, needs nothing first.

## Problem

Every session is recorded ([input-journal](../input-journal.feature.md), `saves/recordings/<date>.txt`), but only the
scenario runner plays one back, blind and from the command line. The user wants to watch them in the game: pick one
from a list, watch it at a chosen speed, look around while it plays. The start menu is full (eight buttons with
Continue), so the list goes in a new Extras sub-menu, with the start menu's rarely used entries.

## Plan

* **An Extras sub-menu** (decided with the user): the start menu's Hall of Records, How to Play and Credits move
  under one "Extras" button, with the new Recordings beside them. The start menu becomes Continue, New Game, Load Game,
  Options, Extras, Exit (six; five without a save): it no longer needs `FULL_MENU_PANEL` and the lowered buttons.
  Extras: Hall of Records, Recordings, How to Play, Credits, Back, in the menu's button look (`MAIN_BUTTONS`,
  `ui/menu/menu.cpp`); Esc or Back goes up to the start menu, and Esc on Records, How to Play or Credits back to
  Extras, not to the start menu. The in-game menu keeps its How to Play (no Extras there). Update what names the old
  places: the player manual (`docs/manual/index.html`), the scenarios that walk the start menu by keys or clicks
  (`tests/scenarios/snapshots/snap_ui.txt`, the solved ones that still run: `leaderboard*`, `controls-help`,
  `ui_font_setting`, `win_ending_flow`), `tests/unit/controls_help_test.cpp`, `ending_choice_test.cpp`; the win flow
  that opens the Hall of Records after a run goes on as it does.
* **The Recordings screen** (a menu sub-screen, the shared look of [ui.md](../../ui.md); its rows as the load screen's
  slots, `ui/menu/menu_slots.cpp`): one row
  per `saves/recordings/*.txt`, newest first: the date, the length (the last `# the end at tick N`, or "cut short"
  without one: a crash), the level it ends on and how (the last `expect` lines: alive or dead). A recording of
  another build is marked "other build: may drift" (its `recording` line against `Recording::build()`). Enter or a
  click plays it.
* **The playback runs in the real game loop**, not the scenario runner: the recording's lines parsed with
  `parseScript` (`level/files/scenario_script.*`), a `Playback` that feeds them on their ticks (`wait`, `input` through
  `applyInputOp`, `start` seeds, `recording` sets the clock; a `--play` setup's lines through the scenario commands
  they are). Same start as `startReplay` (`test/scenario.cpp`): move that into a shared place, out of `src/test/`.
* **The player's own state stays safe.** During the playback the save folder and the leaderboard point at a scratch
  copy (`saves/recordings/.playing/`, the recording's folder copied in): its autosaves, quick saves and a won run's
  record never touch `saves/`. The recording's settings apply but the window, the volumes and the bindings stay the
  player's (only the rules matter to the replay; the copied bindings still map the recorded key codes). No recording
  is made of a playback (`Recording` off while it plays). At the end, everything goes back: the folder, the board,
  the settings (as `SettingsFile::Load` has them), and the main menu, not in a game.
* **Speed:** `+` and `-` (and the pad's shoulder buttons) step through 0.5x, 1x (the start), 1.5x, 2x, 3x, 5x:
  `Window::run` runs that many updates per real tick (0.5x: one update every second tick; the catch-up limit scaled
  with it). The clock stays a tick per update, so the replay stays exact at any speed. Music and sounds: at the
  speed's pitch, or the music on and the effects muted above 2x (implementer's choice).
* **Only the camera, the speed and leaving reach the game.** Every other key, click, stick and button is dropped
  (`takeInput` while playing). Esc: a small "Stop playback?" box (the confirm box, `ui/menu/confirm_box.*`), yes ends
  it. Space: pause and go on (speed 0, nice to have).
* **The camera without drift:** `camera.rotW` is not only the view, it is the player's facing (`updateAttack`,
  `Camera::Facing`, `player->rotA`, the first hints). So the viewer's look must not change it: a view-only offset
  (yaw and pitch) added when drawing, turned by the mouse, the look keys and the right stick, that eases back to 0
  when left alone (as `cameraRecenter` does). The recorded `look` inputs still turn the real camera.
* **The look of a playback:** the cut-scene's (plan cinematic-effects, `render/motion_fx.*`): the letterbox bars,
  a light sepia, no vignette or a weak one; in the top bar "Recording 2026-11-30 09:27 · 1.5x" and in the bottom bar
  the keys (`- +` speed, Esc stop, the mouse looks). The HUD stays (HP, items: what the player saw). The menus the
  recording passes through (the start menu, Continue, the inventory) play as they were, under the bars, at speed.
* **Drift:** the recording's `expect` lines are checked as they come (the state a check reads:
  `Recording`'s `stateNow`); the first one that fails shows "The replay drifted at 1:20" in the top bar, and the
  playback goes on.
* **Its end:** the last line played, a few seconds on the last frame with "End of recording", then the menu. A
  recording cut short by a crash ends the same way.
* Tests: a unit test of the speed stepping and the row text (the parse of a recording's head and tail), a scenario
  that opens the tab and shows the rows (screenshot), and one that plays a short committed recording at 5x and
  checks the end state. `tools/recording_check.sh` stays the end-to-end check of the recording itself.

## Done

What the implementation changed against the plan above:

* Extras as planned: the start menu is Continue, New Game, Load Game, Options, Extras, Exit; `FULL_MENU_PANEL` and the
  lower buttons are gone. Esc from Hall of Records, Recordings, How to Play or Credits opened there goes back to Extras
  (`MainMenu::fromExtras`); the win flow's Hall of Records still goes back to the main menu. Icons: Extras the book,
  Recordings the play triangle.
* Recordings: up to ten rows (`Recording::KEEP`), date, length ("cut short" without an end line), "Level N" / "Level N,
  dead" / "Main menu", and "other build: may drift". The whole file is read (`readRecordingInfo`,
  `src/level/files/recording_info.*`). A recording of another build plays without asking.
* `Playback` (`src/game/playback.*`) feeds the lines on their ticks in `Window::run`, as the scenario runner's replay
  does; the `--play` setup lines run through `Scenario::runCommand` (the runner's seed, god and peace kept aside). The
  replay's start (`startReplay`) is now `Recording::replayStart`, shared. The menu is reset at the first update, not
  in the click that starts it.
* The player's state: saves and leaderboard in `saves/recordings/.playing/` (removed at the end), `SettingsFile` off
  meanwhile, the recorded settings with the player's window, sound and (for the viewer) keys and mouse feel. A playback
  ends the session's own recording (`Recording::stop`): none is made of it, and none again that session.
  The recorded window size stays the game's (the clicks are in its pixels); a different window stretches the picture.
* Speed (`PlaybackSpeed`, `src/level/input/playback_speed.h`): 0.5x..5x, Space (pad North) pauses. The effects are
  muted above 2x, the music plays on. The recording's own Exit (`Window::quit`) ends the playback instead of the game.
  On a menu, a frame is drawn between two updates of one real tick when an input comes next, so the menus see what
  they saw at play speed.
* The look: a light sepia (`MotionFx::tint`), no vignette, the bars drawn over every screen by the playback with the
  captions; the HUD stays. The viewer's look is `Camera::viewM` / `viewN`, added when drawn, eased back as the
  recentre does.
* The end: "End of recording" in the top bar for 3 s on the last frame, then Extras > Recordings. Esc and Yes stop at
  once.
* Tests: `tests/unit/recording_playback_test.cpp` (speed steps, updates per tick, the rows), the scenario
  `tests/scenarios/solved/recording-playback.txt` (the screens, a 5x playback of `tests/recordings/`'s hand-written recording
  with its end state, a held move key that does not move the player, Esc and Yes). The scenario runner drives a
  playback too (`playbackTick`), its `input` lines then the viewer's. By hand under Xvfb: a session recorded with this
  build (Continue, walks, jumps, swings, the inventory; 2256 ticks) played back in the game at 5x with no drift.
* Updated: `snap_ui` (and its references: also the HUD, inventory and Options > Display pictures, stale since earlier
  plans), `leaderboard_empty`, `ui_font_setting`. `controls_help_test` and `ending_choice_test` do not walk the menu:
  unchanged. The older recordings walked the old start menu: they drift (they are marked).
* Left out: seeking, the "skip the menus" start.

## Play-test

Play command: `bin/game --level 1`

* Play half a minute, Esc > Main Menu: the start menu has Extras instead of Hall of Records, How to Play and Credits;
  Extras holds those and Recordings, Esc goes back up one step.
* Quit, start the game again, Extras > Recordings: the newest row is that session; Enter plays it from the start
  menu with bars, a light sepia and its date on top.
* `+` / `-` change the speed (shown top right), Space pauses, the mouse looks round and drifts back; your keys do not
  move the player. No "drifted" message.
* Esc asks "Stop playback?": Yes goes back to the list; let another one play out: "End of recording", then the list.

## Open questions

* Seeking (skip ahead, a progress bar to click) is out of scope: a jump means running every tick up to there (5x is
  the fastest). A "skip the menus" start at the first gameplay tick, at full speed, would be cheap and nice.
* A recording of another build plays, with its mark; whether to ask first is the implementer's choice.
