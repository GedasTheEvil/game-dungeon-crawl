# Record a play session as tick-stamped input and replay it headless

Status: draft 2026-11-30, size M, needs nothing first.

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
  the name, the last few kept. The play-test doc ([plans.md](../plans.md#play-test)) asks to attach the journal to a
  bug report.
* Not in scope: rendering the replay faster than real time (scenarios already do), network, a demo viewer.

## Open questions

* Raw key codes or bound actions in the journal: actions survive a rebinding but miss the text fields (riddle answer,
  Hall of Records name); the plan picks the game's calls with key codes, with the bindings in the header.
* A journal of an old version will drift once the rules change; the header's version lets the replay warn, not fail.
