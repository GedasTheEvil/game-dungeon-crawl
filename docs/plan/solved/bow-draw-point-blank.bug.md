# Bow: a draw already started fires even if a monster comes too close

Status: solved 2026-12-07 (play-tested by the user). Was: implemented 2026-12-07, waiting for the user's play-test. Was: draft 2026-12-07, size S, needs nothing first.

The too-close rule ([ranged-weaker-than-melee](ranged-weaker-than-melee.md)) is checked twice: when the draw
starts (`PlayerControl::BeginAttack` → `Dungeon::ShotRefused`) and again at the draw's end (`Dungeon::ShootWeapon`,
called from `PlayerControl::UpdateAttack`). The second check cancels a draw the player already committed to. The user
wants it gone: once the draw has started, the shot leaves, even at point-blank.

## Repro

1. Hunter (or any bow), a monster walking toward the player, a little farther than the minimum range.
2. Start the draw; the monster steps inside the minimum range before the draw ends.

## Expected

The arrow leaves at the draw's end and hits the monster (one shot spent, normal damage).

## Actual

"Too close to shoot", the dull knock, the swing ends, nothing spent, no damage.

## Fix

* `Dungeon::ShootWeapon`: no `TooClose` refusal. The start-of-draw check in `BeginAttack` stays as is (a draw cannot
  start with a monster already too close). The `Empty` check at the end may stay (a shot cannot go mid-draw anyway).
* Update the comments that promise the mid-draw stop: `dungeon.h` (`ShootWeapon`), `player_control.cpp`
  (`UpdateAttack`), `player_control.h` if it says so.
* Check the point-blank arrow really hits: it spawns at the hand, possibly already inside the monster's hitbox. If the
  projectile skips a target it starts inside, make it hit that one (the nearest in the facing).
* Same for every ranged weapon (bow, sling, throwing ones), not only the bow: they share `ShootWeapon`.
* Eye of Horus (plan skill-eye-of-horus) only shrinks the start check now; nothing else changes.

## Fixed when

* A test that names the plan fails before the fix and passes after it: draw started with the monster out of the
  minimum range, the monster moved inside it before `hitMs`, the shot leaves and the monster loses HP.
* The test that checks the old mid-draw stop (if any) is changed to the new rule.

## Play-test

* Hunter, a monster walking in: start the draw while it is still a few steps away, let it close in. The arrow fires
  and hits; no "Too close to shoot".
* With a monster already at your feet, pressing attack still gives "Too close to shoot".
