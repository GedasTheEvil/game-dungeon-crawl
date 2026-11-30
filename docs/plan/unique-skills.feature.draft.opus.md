# Unique skills: one Heka skill per character only they can learn

Status: draft 2026-11-30, size L, needs first: [character-select](character-select.feature.draft.opus.md).

## Idea

The archeologist has a skill no one else can learn: Words of Thoth (character-select turns it off for the others). The
guard, the hunter and the local guide each get one too: a Heka skill only that character sees and can learn,
named for a god like the other skills.

New skills or a rank III of an old one? New skills (the agent's proposal, 2026-11-30):

* A rank III would cost three of the ten heka in one skill: late in a run, and easy to miss. A new skill can be
  learnt with the first heka and changes how the character plays from the start.
* A rank III means a third rank everywhere (Heka screen, save, `Heka::Rank`, `SkillDef`) for one row per character.
* Each unique skill has a rank II like the other upgradable skills, so it is still worth more heka later.

The three skills, each matching what the character is:

| Character | Skill | In short |
|---|---|---|
| Guard | Wrath of Sekhmet | being hit makes the next blow hit harder |
| Hunter | Eyes of Wepwawet | monsters nearby are outlined, even through walls |
| Local guide | Charm of Bes | snakes, scorpions and spiders leave the guide alone until hit |

Learnt with a heka like any skill. Not given at the start (the archeologist starts with Words of Thoth because the
journal needs it; the others already have their start bonus). The implementer may change the numbers below; the
gist stays.

## Plan

* Character table (character-select's, `src/level/tuning/`): a "unique skills" column, a list of `SkillId`s. The
  archeologist's row lists Words of Thoth, which replaces character-select's own "disabled for the others" rule for
  it: one rule for all, "a unique skill is only learnable by a character that lists it". No `if (character == ...)`.
* Heka screen: a unique skill shows only for its character. The others don't see it at all (not greyed: four
  characters' unique rows would clutter the screen). Its row marks it as the character's own (a small tag or a
  different frame, docs/ui.md look). `Heka::CanLearn` and the forced learn (scenario `learn`, cheats) refuse it for
  any other character, like a sealed skill. `SKILL_COUNT` and the heka-surplus count (glossary "heka") stay right:
  each character sees 22 - 3 = 19 skills, still more than the 10 heka of a campaign.
* Wrath of Sekhmet (guard; Sekhmet the lioness, goddess of war):
  * A monster hit that takes HP from the guard lights wrath for 3 s (rank II: 4 s). The next melee hit in that time
    deals +50 % damage (rank II: +80 %), then wrath ends. A new hit taken restarts the timer, it does not stack.
  * Melee only (not a ranged shot, not a thrown weapon). Stacks with a power hit (both bonuses add).
  * A HUD status card (yellow, blessing) with a lioness sign while wrath is lit; the hit shows a red spark and the
    power hit's thump.
  * Not lit by a trap, fire, poison, bleed or a fall: a monster's own blow or bite (or its shot) only.
* Eyes of Wepwawet (hunter; Wepwawet the wolf, the scout who opens the ways):
  * Monsters within 6 tiles (rank II: 10) get a contour, also through walls and in the dark, like the Disarm trap
    contour (`DungeonView::queueContour`) but its own colour (pale gold). The player sees where they are, not what
    they do.
  * Not shown at rank I: a monster that hides (a lurker, a crocodile or hippo under water, a disguised Chest of
    Seth, a burrowed sand worm). Rank II shows those too.
  * Bosses are outlined like the rest.
* Charm of Bes (local guide; Bes, the household guard who wards off snakes and scorpions):
  * Charmed kinds: scorpion, giant scorpion, cobra, giant cobra, camel spider (a `charmable` flag on
    `MonsterKind`, `src/level/rules/monster_kinds.cpp`; not a boss, never Apep or the scorpion queen, not the egg
    cluster).
  * A charmed kind does not notice the guide (no chase, no attack) until the guide comes within 1.5 tiles (rank II:
    1 tile) or hurts it, or it is hurt by anything of the guide's (a trap the guide sprang counts). Once roused it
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
  Thoth); the Heka screen hides the others' unique skills; Wrath lights on a monster hit, not on a trap or
  poison, and ends on the next melee hit or the timer; Wepwawet's radius per rank and the hidden-monster rule; Bes
  keeps a charmed kind calm until the range, a hit or its own hurt, never a boss; a save with a foreign unique skill
  loads with it dropped and the heka back.
* Boss abilities: no monster gets a new ability; nothing to give the bosses.

## Play-test

* As each character, open Heka: only that character's unique skill is there (with its tag), the other three are not;
  the archeologist sees Words of Thoth.
* Guard: learn Wrath of Sekhmet, take a hit from a monster, strike back at once: the status card shows, the blow is
  harder; wait 3 s and it's gone.
* Hunter: learn Eyes of Wepwawet: monsters behind walls glow gold within a few tiles; a crocodile under water
  shows only at rank II.
* Local guide: learn Charm of Bes, walk past a scorpion and a cobra: they stay calm with the Bes sign until the
  guide comes close or hits one; a boss is not charmed.
