# Character select: the archeologist is one of four, each with a starting bonus

Status: solved 2026-12-01 (play-tested by the user). Was: implemented 2026-11-30, waiting for the user's play-test. Was: draft 2026-11-30, size L, needs nothing first.

## Idea

A new game opens a character select. The archeologist is one choice among four, each with a starting bonus (the
user's picks, 2026-11-30):

| Character | Bonus |
|---|---|
| Archeologist | the journal (only the archeologist has one) and Words of Thoth learnt (reads hieroglyphs) |
| Guard | a khopesh (in hand) and a sling, max health up |
| Hunter | a self-bow and a knife, one archer skill learnt |
| Local guide | XP gain up |

The fear was that every new character means modelling and animating everything the archeologist does again. Most of
that is free: `tools/blender/models/archeologist.py` keeps the rig and all the poses and clips (`build_rig`,
`idle/walk/die/jump/crouch/crouch_walk/crouch_down/drag*_poses`, `climb_action`, IK for climb and drag) apart from the
look (`build_body`, `build_gear`, `build_head`, `build_hat`, `materials`). A new character is a new body, gear, head
and headwear on the same rig with the same joints: every clip comes for free.

Decided with the user (2026-11-30): the hunter starts with Arrows of Satet; +20 % health (guard) and XP (guide) as
the start values; no log or riddle screen for the others (no journal means none); the characters go by their role
names (Archeologist, Guard, Hunter, Local guide); the few lines outside the journal that name the archeologist are
reworded to fit anyone; no locked character in this plan (the first one comes with a later plan). The user
(2026-11-30): Wisdom of Seshat is the archeologist's only too, disabled for the others like Words of Thoth (not
learnt at the start: the archeologist learns it with a heka as now).

## Plan

* Character table: data in `src/level/tuning/` (next to `gameplay_player.h`), one row a character (any count): id, name, one line
  of who they are, model base name, has journal, max health multiplier, XP gain multiplier, start skills, start items
  (and which one is in hand), unlock condition. No `if (character == ...)` in the rules beyond the journal flag.
  * Everyone starts with the spare club (as now, `item_bag.cpp`, "everyone starts with the club"); the table adds
    the rest.
  * Archeologist: journal, Words of Thoth (rank I) learnt. Club only.
  * Guard: `ItemKind::Khopesh` (in hand) and a sling, max health +20 %.
  * Hunter: a self-bow and a knife (the knife in hand, the bow its ranged twin); one archer skill at rank I. Arrows of Satet (sharp arrows).
  * Local guide: XP gain +20 %. Club only.
  Numbers are a start: tune them so no character makes the first levels trivial.
* The journal is the archeologist's alone. For the others:
  * No journal screen: the journal button (HUD and menu) is shown disabled, tooltip "Archeologist only"; the journal
    key does nothing (or shows the same hint); no "added to the journal" toasts.
  * The `Journal` data keeps working underneath where rules need it (the riddle deck deals riddles "while not in the
    journal", the run's log, counters): only the screen and what it shows go. Check every `Journal` user
    (`src/level/rules/journal.cpp`, `src/ui/journal/`) and list in this plan which ones change.
  * Intro and outro: the diary prologue (new game) and epilogue (win) are the archeologist's only. The others start
    straight in the level and, at the win, go straight on to the Hall of Records (or the main menu) without a
    diary page (`game_state.cpp` `OpenDiary`, `win_entry.cpp`). The ending choice (Renounced) keeps working for them.
  * Inscriptions: the archeologist reads them as now (and with Words of Thoth learnt from the start, the copy
    mechanic is never needed by the archeologist). The others (user's decision, 2026-11-30):
    * Interact on an inscription (the same prompt, "Look" or similar instead of "Read") shows a short line in that
      character's own voice: one per character (a column of the table, the text in `content/texts/`, so a new
      character brings its own), or a few per character picked at random. The implementer writes them; the user's
      example was "I can't read that! But it's pretty". Ideas:
      * Guard: "Bird, eye, bird, snake. Means nothing to me. Looks like it took someone a long time."
      * Hunter: "No tracks I know. But whoever cut this had a steady hand."
      * Local guide: "My grandfather could read these. I only know they are worth looking at."
    * It gives 20 % of the XP that reading it with Words of Thoth would give (rounded, at least 1), once per
      inscription like a read. No bonus stats, nothing into the journal.
    * Words of Thoth is disabled for them: not offered, not learnable (skill list, Heka, any item or reward that
      grants it).
  * Wisdom of Seshat (riddle hints, the royal name, sealed rooms on the draft map) is disabled for the others the
    same way: not offered, not learnable. The archeologist learns it with a heka as now. Nothing on the exit path
    needs it (glossary), so the others lose only its help: no sealed rooms on the map, no riddle hints.
  * Name gates are the archeologist's only (the user, 2026-11-30): only the archeologist can speak a royal name. For
    the others a name gate stays sealed for good: interact shows a short line in that character's own voice (like
    the inscription look, a column of the table, text in `content/texts/`; e.g. guard "Sealed. No lever, no lock,
    nothing to force.") instead of the riddle scroll (`Riddle::AskName`, `Dungeon::useGate`). Its plasma still
    breathes. So their secret rooms (and lvl48's Ring of Seven Marks behind its name gate) stay out of reach: the
    archeologist's advantage. Nothing on the exit path needs one (glossary "secret room", `checkNameGates`), so the
    level checker needs no change; the secrets count (`RunStats::secrets`) just stays 0 for them. The name cartouches
    stay on the walls: a look at one gives the look line and XP like any inscription.
    * Exploration score: a look counts half a read (x5 instead of x10, `explorationScore`).
  * Things that only point to the journal (monster notes, field notes, the creature pages) are simply missing for the
    others: that is the archeologist's advantage.
  * The few texts outside the journal that name the archeologist (`content/riddles/stargate.txt`, `pop.txt`,
    `content/inscriptions/campaign.txt`, `content/texts/expedition.txt`, `monsters.txt`, one or two lines each):
    reword to fit any character, or leave them if only the archeologist can see them.
* Models: refactor `archeologist.py` so the rig, poses and clips live in a shared module (e.g.
  `tools/blender/models/humanoid_player.py`) and each character script gives only its look. Keep the joint positions
  (or close enough that `plant_feet`, `floor_fix`, `climb_targets`, the drag hold and `PLAYER_CLIMB_DEPTH` still fit).
  The archeologist's export must look the same after the refactor (renders before and after). Three new looks,
  original (no known film or game hero), Egyptian-dig era:
  * Guard: a dig escort, sturdier build, headcloth or helmet, leather armour bits.
  * Hunter: lighter build, quiver on the back, short cloak.
  * Local guide: robe (galabeya) and turban or scarf, satchel.
  Check every clip of each new character in renders (docs/modeling.md): idle, walk, die, jump, climb, crouch, crouch
  walk, drag.
* Engine: the player model base name comes from the character, not the hard-coded `archeologist`
  (`src/graphics/assets.cpp`, `src/state/game_state.cpp`, `src/state/game_loop.cpp`). The jump sound stays shared.
* Select screen: a menu sub-screen after "New game" (docs/ui.md, the shared look): turning model previews, name, one
  line of who they are, the bonus in plain words ("Keeps a journal, reads hieroglyphs"). Keys and mouse like the other
  screens.
  * Room for more: more characters will come later (unlocked by finishing the game one way or another). The screen
    must take any number of rows from the table, not a fixed four: a scrolling carousel or row (left/right, mouse
    wheel, arrows at the edges when more are off screen), the picked one centred. Test it with a dummy table of 8+.
  * Unlocks: each row has an unlock condition (none for the first four). Locked characters show as a dark silhouette
    with the condition ("Finish the campaign as the guard") and cannot be picked. Unlocks are kept per install (the
    same place as other cross-run progress, e.g. the Hall of Records), not in a save game. This plan adds the field
    and the locked look only; no locked character yet.
* Save and load: the character id in the save. Old saves load as the archeologist.
* Test hooks (the user, 2026-11-30; the later character plans need them: hunter-onuris, hunter-stingers, lector-priest,
  unique-skills). Optional: with none given, the player is the archeologist, so every existing scenario, play script
  and recording runs as now. The script is the only way in (the user, 2026-11-30): no `--character` flag, since
  `bin/game --level N` alone is rarely playable past the first levels (a fresh level 1 player), so tests go through a
  play script anyway, and one way in needs no rule for which wins.
  * Scenario and play-script command `character <id>` (`test/scenario*.cpp`, its group function, docs/testing.md):
    the player becomes that character with its start state (stats and multipliers, skills, bag, item in hand, journal
    flag, model). Put it before the commands that build on the player (`give`, `learn`, `wear`, ...); if it comes
    after them, it resets the player, and the docs say so. An unknown id fails the scenario with the list of ids.
  * `--play` with a `character` line skips the select screen (the script picked); without one, also no select
    screen: the archeologist, as now.
  * A scenario `tests/scenarios/solved/character-clips.txt`: each character in turn on a small level, a screenshot per state
    (idle, walk, jump, climb a ladder, crouch, crouch walk, drag a mirror, die) into `tests/out/character-clips/`, so
    the clips of every character (and of later ones: add a row) can be checked side by side without playing.
* Level checker: it must stay right for the weakest character. If it models the player's stats or skills, it uses the
  base ones (no bonus, no start weapon beyond the archeologist's), so no level gets easier in the checker than in play.
  If a level needs the journal (an inscription the player must read to pass), the checker or a test flags it.
* Player manual: a page for the characters and their bonuses, with renders.
* Glossary rows: "character", each character's name, "starting bonus". `tools/where.py` row for the select screen and
  the character table.
* Unit tests (`tests/unit/`, naming the plan): each character's start stats, skills and bag; the multipliers apply
  (max health, XP gain); only the archeologist has the journal; save and load keep the character; an old save loads
  as the archeologist; the `character` command gives the same start state as picking that character on the select
  screen; no `character` command means the archeologist.
* Boss abilities: no monster changes, no boss changes.

## Implementation notes

* Models: `tools/blender/models/humanoid_player.py` holds the rig, poses, clips, build and export; `archeologist.py`,
  `guard.py`, `hunter.py`, `guide.py` give a `Look` each (parts in `player_parts.py`). The archeologist's export
  stayed byte-identical through the refactor. The new looks' headwear stays on in the death (`hat_drops=False`).
* Table: `src/level/rules/characters.*` (`CharacterDef`, `startAs`), texts `content/texts/characters.txt` (who, bonus,
  three look lines and a gate line each), the numbers in `gameplay_player.h`. Start skills are granted (`Heka::Grant`,
  no heka spent, saved in the HEKA line); Words of Thoth and Wisdom of Seshat are barred for the others
  (`Heka::Bar`, from the character, not saved). XP: `PlayerStats::XPGain` at every gain in play (kills,
  inscriptions, riddles, offerings, Stargate, the Thoth translation); the scenario `xp` stays as given.
* Words of Thoth is the archeologist's start skill only on a New Game (and `character archeologist`); a script
  without `character` plays as before, without it.
* Journal users that change for the others: the screen tab (disabled, "Archeologist only", no click), the journal key
  (a status line), the in-game menu's Journal button (disabled, tooltip, toast), the HUD's "new in the journal" tile,
  the diary prologue (`GameState::NewGame`) and epilogue (`WinEntry::openEpilogue` goes straight on), the "Journal: ..."
  toasts (resistances, poison, the kill's photo) and the torn page's "(journal)". Unchanged underneath: `Journal` itself
  (field notes, creatures, riddles, `ReadInscription` as the once-record of a look, the run's log, the save). The
  inscription glint still marks an inscription not looked at yet.
* Inscriptions and name gates: `Interaction::Look` (`Dungeon::lookAtInscription`, `RunStats::looks`, leaderboard
  `looks`, `EXPLORE_LOOK_POINTS` 5); a name gate for them says the gate line and stays shut (no `AskName`).
* Leaderboard: `RunRecord::character` (who won), `characterUnlocked` reads the records; `Unlock::WinAsArcheologist`
  is there for the first locked character, unused yet.
* Level checker: it models no player stats, skills or start weapon, and nothing on an exit path needs an inscription
  read or a name gate (sealed name gates are closed to it already), so no change.
* Texts naming the archeologist outside the journal: only the journal's own lines and the riddles about Daniel Jackson
  and Indiana Jones; none changed. The manual's opening line now fits anyone; its new Characters section has renders
  (`tools/manual/images.py characters`).
* Recordings of a New Game made before this go through the select screen now and may drift.

## Play-test

* New game: the select screen shows all four with their model, line and bonus; pick each in turn. Scrolling works
  (keys, wheel, mouse) even with only four.
* With each one: walk, jump, crouch, climb a ladder, drag a mirror, die. Every clip looks right, no clipping hands on
  rungs or the mirror.
* The bonus is there: guard holds the khopesh and has more health; hunter has the bow and the skill in the skill
  list; guide levels up faster; the archeologist opens the diary and reads an inscription translated.
* With a non-archeologist: the journal button is greyed with the tooltip "Archeologist only"; a new game starts in
  the level with no diary; an inscription shows that character's own line and gives a little XP once (not twice) and
  half the exploration score; Words of Thoth and Wisdom of Seshat are not offered; a name gate gives that character's own line and stays shut; the win goes on with no epilogue page.
* Start bags: everyone has the club; the guard holds the khopesh and has the sling; the hunter holds the knife and
  has the bow.
* Save, quit, load: still the same character.
* `bin/game --play tests/play/character-select.txt`: a small level with a ladder, a mirror, an inscription and a name
  gate, its line after `level` is `character guard`; the run starts as the guard with no select screen. Change the line to
  `hunter`, `guide`, or remove it (the archeologist) and run again.
* `tests/out/character-clips/`: every character's screenshots look right next to each other.
