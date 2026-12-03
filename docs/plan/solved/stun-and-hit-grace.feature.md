# Grace after a daze and after a hit: no stun-lock, no damage chains

Status: solved 2026-12-03 (play-tested by the user). Was: implemented 2026-12-03, waiting for the user's play-test. Was: draft 2026-12-03, size M, needs nothing first.

## Idea

From the [side-scroller research](../../research/side-scroller-comparison.md#4-stun-lock-and-taking-control-away):
being stun-locked by enemies into pits was among Blasphemous' "cheap death" complaints; WoW and most action games
make the target immune to the same stun for a while after one ends. Ours: the player can be dazed (head bump
`HEAD_BUMP_DAZE_*_MS`, the giant bat's screech, the baboon's coal, a charge `CHARGE_STUN_MS` 2500, see
`Player::Daze`) and gets no window of any kind after a hit (`Player::TakeHit`, `sim/player.cpp`): a second daze can
start on the tick the first ends, and a pack's bites stack on one tick. Our monsters already have the boss rule
("not again within BOSS_STUN_COOLDOWN_MS (no stun-lock)", `gameplay_skills.h`): this gives the player the same.

## Plan

* **Daze grace:** after the player's daze ends, DAZE_GRACE_MS (start: 2000) in which a new daze does not land (the
  hit still hurts). A daze that lands while one runs extends it as today (`at least what is left`), but never past
  DAZE_MAX_CHAIN_MS (start: 3000) from the first one's start. Tuning in `gameplay_player.h`.
* **Hit grace:** after a monster's blow that took HP (`TakeMonsterHit`), HIT_GRACE_MS (start: 250, a blink of the
  model or a red flash) in which further monster blows deal a share (start: 50 %) instead of all. Traps, poison,
  bleeding and fire are not affected (traps already tick on `TRAP_HURT_INTERVAL_MS`). Keep it short: the goal is no
  two bites on one tick, not invulnerability frames to dodge through.
* **Balance:** a pack (giant rat pack call, scarab swarms with Khepri) gets weaker. Check `bin/balance` (or the
  balance tool's per-zone tables, `tools/balance/`) before and after; if a zone drops a lot, raise that pack's
  damage rather than drop the grace.
* **Monsters:** not part of this plan (bosses have their own stun rule; a plain monster stun-locked by the player is
  the player's reward).
* Unit tests: two dazes in a row within the grace → only the first; a bite and a second bite on the same tick → the
  second takes the share.
* Journal: the Daze field note's last line ("after a daze, the head clears for a moment") if it fits.

## Implementation notes

* Every player daze goes through `Player::Daze` (screech, head bump, coal, the scenario's `daze`); its end is
  `Vitals::OutUntilMs`, so `ComeTo` (a death, a new life) clears the grace too.
* The hit grace starts only on a full blow; a blow in the grace takes half and does not start a new window.
* Left out: a blink of the model or a red flash in the 250 ms (the blood splash already shows the hit; 250 ms is
  hard to see). The Daze field note: there is none to add a line to.
* Balance (`bin/balance table`, tank HP lost): plain monsters unchanged; fights with swarms or minions drop about
  15 %: the scarab boss 198 % to 164 %, the Mother of Webs 170 % to 144 %, Babi 111 % to 92 %, Sobek 70 % to 62 %,
  the vampire bat 122 % to 111 %. No damage raised (balance call left to the user).

## Play-test

* `bin/game --play tests/play/stun-and-hit-grace.txt` (giant bats in a low hall): get screeched at twice in a row: after the
  first daze, the next screech does not stop you for about two seconds.
* Let three giant rats bite at once: the health drops in steps, not in one block.
