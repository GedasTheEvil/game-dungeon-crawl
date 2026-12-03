# Character select: the characters hold their starting weapon

Status: solved 2026-12-03 (play-tested by the user). Was: implemented 2026-12-03, waiting for the user's play-test. Was: draft 2026-12-03, size M, needs nothing first.

## Idea

On the new game's character select (`ui/menu/character_select.cpp`, `drawModels`) each card shows its model in the
Idle clip, fists raised in front of the chest, and nothing in them: they look a bit silly. Give each the weapon it
starts with in hand (`CharacterDef::inHand`, none: the club), drawn as the game draws it (`drawWeapon` in
`game/draw.cpp`).

Rejected: a select-only clip (a hero pose). One more clip per character model, used on this screen only; the Idle
clip already has the fists where a weapon goes. Not worth it unless the held weapon still looks off.

## Plan

* Per character model, its fist vertices: `PlayerView::findFists` searches only the current `Model()`. Keep one
  `fists` pair per model (found at load, as now), so the select can ask for any row's.
* A fist position without a `Player`: split `PlayerView::Fist` so the vertex lookup (clip, frame, side) works from a
  model, a clip playback and a side; the game's `Fist(player, dir)` calls it, unchanged in result.
* `drawModels`: after the model, in the same transform (the card's translate, scale, turn), draw the weapon at the
  fist nearer the viewer, with its `WeaponMotion` rest pose (`swingPose(motion, -1, ...)`: grip, tilt, no thrust)
  and `Item::DrawHeld`. It turns with the picked model. Mind the scale: the game's fist is in the player's scale
  (`player.scale * Ink::figureScale()`), the card's model is 1 tall scaled by `MODEL_HEIGHT`; size the weapon to
  the model as in play.
* The flat side faces the viewer as in play (`rotA` 0 or 180 by facing): pick by the model's turn, so a model
  turned left holds it as a player facing left does. Restore the shared item's `rotA` after (the pickups spin).
* A locked character: the weapon in the same black tint as its silhouette.
* A scenario screenshot of the select (every card, the picked one mid-turn) under `tests/scenarios/`.

## Done

* `PlayerView` keeps the fists per model (found at load); `FistOf(character, state, frame, side)` gives the vertex in
  the model's units, `Fist(player, dir)` calls it.
* `drawHeldWeapon` (`ui/menu/character_select.cpp`): always the right fist (the model's -x), drawn in the model's
  turned frame, so it turns with the model and never changes hands (play-test round 1: the game's nearer-fist pick
  made it jump hands mid-turn). At rest (`swingPose(motion, -1)`), sized as in play, the flat side to the viewer when
  the model faces it, under the card's tint (a locked one black). Scenario `tests/scenarios/solved/select-hold-weapons.txt`.
* Play-test round 2: the guard's khopesh floated over the fists. The item models are centred on their box, so a
  weapon whose blade or head sticks out to one side had its grip off the fist, in play too: `Item::HoldAt` (at load,
  from `WeaponMotion::grip`) finds the grip's centre and `DrawHeld` moves it onto the fist. Moved: the khopesh 0.26 of
  its length, the throwing stick 0.19, the epsilon and duckbill axes 0.1; the others about 0.
* Left as is: the lector's sceptre is longer than the card and pokes out over its top edge (as long as in play).

## Play-test

* `bin/game --level 1`, Esc, New game: every character holds a weapon in the raised fist (the lector priest his sceptre, the
  others the club, or what their def gives).
* Pick each: the weapon turns with the model and stays in the right fist, never jumping hands; locked ones show it black.
* The guard's khopesh sits in his fist; in play the khopesh, the axes and the throwing stick are held at the grip
  too, facing either way.
