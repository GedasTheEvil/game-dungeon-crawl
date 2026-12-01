# Unique skills: one Heka skill per character only they can learn

Status: implemented 2026-12-01, waiting for the user's play-test. Was: draft 2026-11-30, size L, needs first: [character-select](solved/character-select.feature.md).

## Idea

The archeologist has two skills no one else can learn: Words of Thoth and Wisdom of Seshat (character-select turns
them off for the others). The
guard and the local guide get one here, the hunter in [hunter-onuris](hunter-onuris.feature.draft.opus.md): a Heka
skill only that character sees and can learn, named for a god like the other skills.

New skills or a rank III of an old one? New skills (the agent's proposal, 2026-11-30):

* A rank III would cost three of the ten heka in one skill: late in a run, and easy to miss. A new skill can be
  learnt with the first heka and changes how the character plays from the start.
* A rank III means a third rank everywhere (Heka screen, save, `Heka::Rank`, `SkillDef`) for one row per character.
* Each unique skill has a rank II like the other upgradable skills, so it is still worth more heka later.

The skills, each matching what the character is:

| Character | Skill | In short |
|---|---|---|
| Guard | Wrath of Sekhmet | being hit makes the next blow hit harder |
| Hunter | Hunt of Onuris | slain beasts leave meat and parts: eat, cook, coat a weapon (its own plan) |
| Local guide | Charm of Bes | snakes, scorpions and spiders leave the guide alone until hit |

Learnt with a heka like any skill. Not given at the start (the archeologist starts with Words of Thoth because the
journal needs it; the others already have their start bonus). The implementer may change the numbers below; the
gist stays.

The hunter's skill is its own plan, [hunter-onuris](hunter-onuris.feature.draft.opus.md) (the user's idea,
2026-11-30; it replaced the agent's Eyes of Wepwawet). This plan builds the unique-skill rule, the guard's and the
guide's skills.

## Plan

* Character table (character-select's, `src/level/tuning/`): a "unique skills" column, a list of `SkillId`s. The
  archeologist's row lists Words of Thoth and Wisdom of Seshat, which replaces character-select's own "disabled for
  the others" rule for them: one rule for all, "a unique skill is only learnable by a character that lists it". No `if (character == ...)`.
* Heka screen: a unique skill shows only for its character. The others don't see it at all (not greyed: four
  characters' unique rows would clutter the screen). Its row marks it as the character's own (a small tag or a
  different frame, docs/ui.md look). `Heka::CanLearn` and the forced learn (scenario `learn`, cheats) refuse it for
  any other character, like a sealed skill. `SKILL_COUNT` and the heka-surplus count (glossary "heka") stay right:
  the archeologist sees 22 (20 shared, Thoth and Seshat), the others 21 (20 shared and their own), still more than
  the 10 heka of a campaign.
* Wrath of Sekhmet (guard; Sekhmet the lioness, goddess of war):
  * A monster hit that takes HP from the guard lights wrath for 3 s (rank II: 4 s). The next melee hit in that time
    deals +50 % damage (rank II: +80 %), then wrath ends. A new hit taken restarts the timer, it does not stack.
  * Melee only (not a ranged shot, not a thrown weapon). Stacks with a power hit (both bonuses add).
  * A HUD status card (yellow, blessing) with a lioness sign while wrath is lit; the hit shows a red spark and the
    power hit's thump.
  * Not lit by a trap, fire, poison, bleed or a fall: a monster's own blow or bite (or its shot) only.
* Charm of Bes (local guide; Bes, the household guard who wards off snakes and scorpions):
  * Charmed kinds: scorpion, giant scorpion, cobra, giant cobra, camel spider (a `charmable` flag on
    `MonsterKind`, `src/level/rules/monster_kinds.cpp`; not a boss, never Apep or the scorpion queen, not the egg
    cluster).
  * A charmed kind does not notice the guide (no chase, no attack) until the guide comes within 1.5 tiles (rank II:
    never by nearness, the user's play-test round 1) or hurts it, or it is hurt by anything of the guide's (a trap the guide sprang counts). Once roused it
    stays roused for the level. Another monster's alarm does not rouse it.
  * Their poison lands at half the chance on the guide (rank II: a quarter), also once roused.
  * Mark: charmed and calm monsters show a small Bes sign over their head when the guide is near (so the player can
    tell why they stand still).
* Field notes: each skill gets its field note on learning, like the archer skills (only the archeologist has the
  journal: the note stays in the data, no screen).
* Texts: skill names, short lines, rank II lines in `skills.cpp`; lore in `content/texts/` (one line in the
  character's own voice, like the inscription lines of character-select).
* Icons: one Heka screen icon per skill (the skill icon sheet, as the other skills' icons).
* Level checker: it models the weakest character (character-select). These skills only make play easier, so no
  checker change; check that nothing in the checker assumes a fixed skill list.
* Save and load: the learnt skills save as now. A save whose character does not list a learnt unique skill (a
  hand-made or old save) drops that skill and gives the heka back.
* Player manual: the characters page names each unique skill.
* Glossary rows: "unique skill", each skill's name. Skill names row: add the three. `tools/where.py` row for the
  unique-skill rule.
* Unit tests (`tests/unit/`, naming the plan): only the listed character can learn each unique skill (also Words of
  Thoth and Wisdom of Seshat); the Heka screen hides the others' unique skills; Wrath lights on a monster hit, not on a trap or
  poison, and ends on the next melee hit or the timer; Bes
  keeps a charmed kind calm until the range, a hit or its own hurt, never a boss; a save with a foreign unique skill
  loads with it dropped and the heka back.
* Boss abilities: no monster gets a new ability; nothing to give the bosses.

## Implemented

* The rule: `CharacterDef::unique` (`characters.cpp`), `isUniqueSkill` / `mayLearn`; `PlayerStats::SetCharacter` bars
  every unique skill not in the row (`needsJournal` is gone). `Heka::LoadDump` drops a barred learnt skill.
* Heka screen: the cards are `Heka::Shown` (the barred left out), the layout takes the card count
  (`SkillsLayout::rows`, `maxScroll`); an own card has a faience frame inside, its papyrus ends "Guard's own: no one
  else can learn it". The "Archeologist only" refusal is gone (a barred skill is never a card).
* Wrath: `Player::TakeMonsterHit` (every monster's bite, sting, grab, charge, shot, screech, roar, dung ball) lights
  `PlayerStats::LightWrath`; `Player::MeleeDamage` (was `PowerDamage`) adds it to the power hit's bonus;
  `Dungeon::AttackNearest` spends it on a hit that finds a monster (red spark, the thump). Not saved. HUD card: a
  lioness (`Icon::SekhmetWrath`).
* Charm: `MonsterKind::charmable` (scorpion, giant scorpion, cobra, giant cobra, camel spider, tiny spider: "spiders"),
  `Dungeon::updateCharm` before the attack phase. Any hurt rouses it (the implementer's simplification of "hurt by
  anything of the guide's": a trap's hurt rouses it too), so does a bite or grab already under way; a boss's
  minion is never charmed. Roused lasts for the monster's spawn: one sent back to its tile (all slots taken, out of
  sight, `freeMonsterSlot`) comes back calm unless hurt. A calm one is no threat (`Threatens`, `PlayerSafe`). The poison thinning covers the bite,
  the giant scorpion's sting after a hold and the cobras' spit (`besPoisonLands`, no roll taken without the skill).
  The Bes card shows over a calm monster where its health bar would be (no bar: it has not noticed the guide).
* Field notes `FieldNote::WrathOfSekhmet`, `CharmOfBes` (no journal for these characters: data only), texts in
  `skills.txt` and `journal.txt`, icons in `skill_icons.py` and `hud_icons.py`, manual, glossary, where-is-x.
* Tooling: `tools/plan.py` lists and removes extra play scripts `tests/play/<slug>.<variant>.txt` (here the guard's).
* Note: the view shows about 1.7 tiles each side of the player, so at rank I (1.5 tiles) a calm one is at the screen's
  edge when it wakes.

## Play-test

* `bin/game --play tests/play/unique-skills.txt` (the guide, 2 heka): open Heka (K): Charm of Bes is the last card,
  framed; no Wrath of Sekhmet, Words of Thoth or Wisdom of Seshat. New Game as the archeologist: Thoth and Seshat
  there, neither Wrath nor Bes.
* Guide: learn Charm of Bes, walk right: the scorpion, cobra and spiders stand still with Bes's face over them until
  the guide comes within about 1.5 tiles or hits one; then they fight. The scorpion queen at the end is not charmed.
  Learn rank II (the second heka): walk right up to a calm one and stand there: it never attacks until you hit it.
* `bin/game --play tests/play/unique-skills.guard.txt` (the guard): learn Wrath of Sekhmet, let a rat bite, strike back
  at once: a red spark and the lioness card; the card is gone 3 s after the bite.

## Play-test feedback

### Round 1 (2026-12-01)

- [x] Charm of Bes rank II is useless next to other skills: at rank II snakes and scorpions should not attack the guide unless attacked
