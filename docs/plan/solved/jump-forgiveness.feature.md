# Jump forgiveness: coyote time and a jump buffer

Status: solved 2026-12-03 (play-tested by the user). Was: implemented 2026-12-03, waiting for the user's play-test. Was: draft 2026-12-03, size S, needs nothing first.

## Idea

From the [side-scroller research](../../research/side-scroller-comparison.md#3-forgiveness-windows-in-the-jump): Celeste,
Dead Cells and Blasphemous (patched in after launch) credit these two hidden helps with removing most "the game ate my
jump" deaths. Ours has neither: `Dungeon::StartJump` (`sim/dungeon/dungeon_base.cpp`) refuses while
`jump.falling`, and a press a moment before landing is lost.

## Plan

* **Coyote time:** for COYOTE_MS (about 100 ms, tuning in `level/tuning/gameplay_player.h`) after the feet leave a floor
  by walking off it (not by a jump), a jump press still starts a normal jump from the ledge's height (`start_y` = the
  floor the player walked off, not the current y, so the arc reaches as far as from the floor). Not after a fall from a
  ladder, a rope, a hold, or a dazed state.
* **Jump buffer:** a jump pressed while in the air (falling or the end of a jump) within JUMP_BUFFER_MS (about 120 ms)
  before landing starts the jump on the landing tick. Stamina is checked then, not at the press.
* The jump arc and reach are unchanged, so the level checker's jump model (`level/movement.h`) needs no change.
  Coyote time does let a jump start a few px beyond the ledge; check that `Jump::ARC` reach in the checker stays the
  lower bound (it is measured from the ledge's edge).
* Recordings and scenarios replay by tick: the new timers must use the game clock (`GameClock`), not wall time.
* Unit tests (`src/test/`): walk off a ledge, press jump 60 ms later → jumps; 200 ms later → falls. Press jump 80 ms
  before landing → jumps on landing; 300 ms → no jump.
* Consider the stamina refusal while airborne in the buffer: no "too tired" status until the landing tick.

## Play-test

* `bin/game --level 2`: run off a ledge edge and press jump a hair late: the jump still happens.
* Hold nothing, fall onto a floor and tap jump just before touching it: the player jumps straight on landing.
* Jumps over the usual gaps feel the same as before.
