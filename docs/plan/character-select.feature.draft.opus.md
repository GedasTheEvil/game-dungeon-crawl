# Character select: the archeologist is one of several, each with a starting bonus

Status: draft 2026-11-30, size L, needs nothing first.

## Idea

A new game opens a character select. The archeologist is one choice among several. Each character has one small
starting bonus:

* a stat multiplier (max health, stamina or XP gain), or
* a skill already learnt, or
* a weapon already in the bag.

The fear was that every new character means modelling and animating everything the archeologist does again. Most of
that is free: `tools/blender/models/archeologist.py` keeps the rig and all the poses and clips (`build_rig`,
`idle/walk/die/jump/crouch/crouch_walk/crouch_down/drag*_poses`, `climb_action`, IK for climb and drag) apart from the
look (`build_body`, `build_gear`, `build_head`, `build_hat`, `materials`). A new character is a new body, gear, head
and headwear on the same rig with the same joints: every clip comes for free. The real costs are elsewhere: the
story text, the select screen, and balance.

## Plan

* Characters, 3 to start with (the implementer picks the final names and looks; keep them original, no known film or
  game hero). One bonus each, small (10-20 %, or one early skill or weapon):
  * The archeologist: as now, no bonus or a small XP gain bonus (scholar).
  * A guard or soldier of the dig (e.g. a former officer of the dig's escort): max health up, starts with a weapon
    in the bag that the player otherwise finds in the first levels.
  * A porter or guide (local guide who knows the tombs): stamina up, or a skill already learnt (a movement one).
  All bonuses as data in one table (`src/level/tuning/`, next to `gameplay_player.h`), one row a character: id,
  name, model base name, the multipliers, the start skill, the start items. No `if (character == ...)` in the rules.
* Models: refactor `archeologist.py` so the rig, poses and clips live in a shared module (e.g.
  `tools/blender/models/humanoid_player.py`) and each character script gives only its look. Keep the joint
  positions (or close enough that `plant_feet`, `floor_fix`, `climb_targets`, the drag hold and
  `PLAYER_CLIMB_DEPTH` still fit). Check every clip of each new character in renders (docs/modeling.md). The
  archeologist's export must stay byte-equal or visually the same after the refactor.
* Engine: the player model base name comes from the character, not the hard-coded `archeologist`
  (`src/graphics/assets.cpp`, `src/state/game_state.cpp`, `src/state/game_loop.cpp`). Sounds that are named after the
  archeologist (`archeologist_jump.wav`) stay shared unless a character needs its own voice.
* Select screen: a menu sub-screen after "New game" (docs/ui.md, the shared look): the characters side by side as
  turning model previews, name, one line of who they are, the bonus in plain words. Keys and mouse like the other
  screens.
* Save and load: the character id in the save. Old saves load as the archeologist.
* Story: the journal, expedition texts, riddles and inscriptions talk about or as the archeologist
  (`content/texts/journal.txt`, `expedition.txt`, `monsters.txt`, `content/inscriptions/campaign.txt`,
  `content/riddles/`). Pick one, implementer's choice, say which in the plan:
  * all characters are members of the same expedition and the texts are reworded to fit any of them ("you", "the
    expedition"), or
  * keep the archeologist's diary as the found diary of the lead, and the others read it.
  No per-character copy of the story.
* Level checker: it must stay right for the weakest character. If it models the player's stats, it uses the base
  stats (no bonus), so no level gets easier to pass in the checker than in play.
* Player manual: a page for the characters and their bonuses, with renders.
* Glossary rows: "character", each character's name, "starting bonus". `tools/where.py` row for the select screen and
  the character table.
* Unit tests (`tests/unit/`, naming the plan): each character's start stats, skill and bag; the multipliers apply
  (XP gain, max health, stamina); save and load keep the character; an old save loads as the archeologist.
* Boss abilities: no monster changes, no boss changes.

## Play-test

* New game: the select screen shows every character with its model, line and bonus; pick each in turn.
* With each one: walk, jump, crouch, climb a ladder, drag a mirror, die. Every clip looks right, no clipping hands on
  rungs or the mirror.
* The bonus is there: health or stamina bar longer, XP faster, the skill in the skill list, the weapon in the bag.
* Save, quit, load: still the same character.
* Read a few journal pages and riddles with a non-archeologist: the text fits.
