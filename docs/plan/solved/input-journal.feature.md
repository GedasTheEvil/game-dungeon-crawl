# Record a play session as tick-stamped input and replay it headless

Status: solved 2026-11-30 (play-tested by the user). Was: implemented 2026-11-30, waiting for the user's play-test. Was: draft 2026-11-30, size M, needs nothing first.

## Problem

A bug found in a play-test arrives as a description ("the hippo got stuck after I jumped near the ladder"). An agent
then has to guess the steps and write a scenario that may never hit the bug again. Quake 3 solved this with its
journal: every input went through one event queue (`eventQue`), and `+set journal 1` wrote each event to
`journal.dat`; `journal 2` read them back instead of the devices, and the session came out the same
([Fabien Sanglard's Quake 3 review](https://fabiensanglard.net/quake3/), Carmack's .plan of 1998-10-14).

Most of what that needs is already here:

* the world steps on a fixed tick (`Window::run`, `UPDATE_TICK_NS`); events are polled once per loop, before that
  loop's ticks;
* one game random (`GameRandom`), seeded from `time(nullptr)` in play (`src/game/game.cpp`) and by `seed N` in a
  scenario;
* every device event goes through one funnel, `handleInputEvent` (`src/input/input.cpp`), down to `keyPressed`,
  `padPressed`, `lookBy`, `processMouse`, ...: the same calls a scenario makes;
* scenarios and `SimWorld` already run the game without a window.

What is missing is only the record and the replay. The Quake ring buffer itself is not needed: SDL has its own event
queue, and the input already has one funnel.

## Plan

* `bin/game --record FILE`: write a journal. A header (version, `.version`, the seed, the start: the level or the save
  it loaded, the settings and key bindings that touch play), then one line per input as it reaches the game's input
  functions, stamped with the update tick it comes before: `T key 97 down`, `T pad a up`, `T stick left 0.4 -0.1`,
  `T look 3.5 -1.0`, `T mouse 1 down 640 360`. It records the game's input calls with raw key codes, not
  bound actions (the screens read raw keys), and not SDL events, so the replay needs no SDL event and no window size.
* A journal is a scenario: the replay is a script the scenario runner plays (`bin/game journal.txt`, `make test
  SCENARIO=...`), with new commands only for what the scenario commands cannot express yet (a raw look delta, a key
  by code at a tick). Then a recording can be cut down by hand and kept as a regression scenario, with `expect` lines
  added.
* Write the journal as the game runs (flush per tick or per second), so a crash still leaves it; the last line
  holds the tick of the crash.
* Determinism check (the core of the plan): a unit or scenario test records a short scripted run, replays the journal,
  and compares the state dumps (`dump`, player position, HP, monsters) tick by tick at the end. Find and fix what
  breaks it: wall-clock reads in the sim (`SDL_GetTicks` in `src/audio/sound.cpp` must stay audio only), settings that
  change the rules, `MAX_CATCH_UP` (drop the ticks it skips from the journal's count, or count only the run ticks),
  the blood effect streams, float paths that depend on the frame rate.
* Options: a "Record play sessions" switch (off by default), files in `saves/journals/` with date and version in
  the name, the last few kept. The play-test doc ([plans.md](../../plans.md#play-test)) asks to attach the journal to a
  bug report.
* Not in scope: rendering the replay faster than real time (scenarios already do), network, a demo viewer.

## Done

What the implementation changed against the plan above ([testing.md](../../testing.md#recordings) is the reference):

* Named "recording" in the code and the docs (`Recording`, `saves/recordings/`), not "journal": the game has a
  Journal. On by default (Options > Display > Record sessions, `record_sessions` in settings.ini, from the next
  start), so a bug seen in play always has one; `--record` records whatever the option says. A `--no-sound` run (an
  agent's or a tool's) records only with `--record`, so it never pushes out the player's ones. The newest 10 stay.
* The game's clock was real time in play: timers fired on different ticks each run, so no recording could replay.
  Now it moves a tick per update once the assets are loaded, as in a scenario (`Window::run`); a drawn frame adds the
  real time since the last update, at most a tick (`GameClock::setLead`), so the figures still move smoothly. Behind
  (a stall, `MAX_CATCH_UP`), the game now slows instead of jumping ahead.
* Every SDL input goes through `takeInput(InputOp)` (`src/input/input.cpp`): recorded, then run by `applyInputOp`,
  the same function the replay's `input` lines call. The ops (`src/level/input/input_op.*`) hold the game's calls
  (key codes after the layout, pixels after the density, the look's float pixels, the pad's family), so typed text and
  rebound keys replay too.
* The start: the first update after the assets are loaded (on the menu, or after a `--play` / `--level` setup, whose
  lines go in), the clock then, a fresh 64-bit seed (`start`), and a copy of the save folder (keeping the files' times:
  Continue picks the newest), the leaderboard and the settings in the folder named as the script. The window's size
  goes in the `resolution` line, its changes as `size` inputs.
* Checks: every 10 s of play and at the end, `expect` lines of the level, position, HP, XP and life. The lines go out a
  tick late, so the inputs of the quit come after the final checks; a crash leaves all but the last tick. A replay
  lifts the time limit and the death failure; another build adds a line to the result.
* The test: no unit test can record (that needs the main loop and real events). `tools/recording_check.sh` records a
  session of the real game under Xvfb played by xdotool (`--level 9`: walks, swings, jumps, a look, the inventory, a
  death and a Retry) and replays it: PASS 591/591. A recording with one key release dropped fails at the first check
  after it. Also checked by hand: a session from the main menu (menu keys, Continue, the inventory, combat) replays.
  `tests/unit/input_op_test.cpp` checks the text of the ops, bit-exact floats included.
* Left out: `--record FILE` (the name is the date, in `saves/recordings/`), and a last line with the crash's tick (the
  file just ends a tick before it; the inputs are flushed each tick). The play-test doc now says to replay the
  recording of a bug seen in play ([plans.md](../../plans.md#play-test)).
* Left: state that only the drawing changes and the rules then read would drift a replay (a scenario draws once per
  tick, the game as its frame rate wants); none showed in the sessions above.

## Play-test

Play command: `bin/game --level 9`

* Play a minute (walk, fight, jump, open the inventory), then quit: the figures, fires and water move as smoothly
  as before, the game runs at the same speed.
* `saves/recordings/` holds the session's `<date>.txt` and its folder; `make test SCENARIO=saves/recordings/<date>.txt`
  ends with PASS.
* Options > Display shows "Record sessions: On"; turn it off, restart and quit: no new recording.

## Open questions

* Raw key codes or bound actions: key codes (the game's calls), the bindings in the copied settings. Decided.
* A recording of an old build drifts once the rules change: the replay names both builds in its result. Decided.
