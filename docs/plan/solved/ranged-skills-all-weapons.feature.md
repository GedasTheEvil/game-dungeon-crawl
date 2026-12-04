# Arrow skills work with every ranged weapon, flaming bolts for the sceptre

Status: solved 2026-12-04 (play-tested by the user). Was: implemented 2026-12-04, waiting for the user's play-test. Was: draft 2026-12-04, size M, needs nothing first.

## Idea

The user (2026-12-04): the arrow skills should work with all ranged weapons, not just bows. Flaming arrows on the
was-sceptre: an additional +50% of the sceptre's current total damage, as fire, at rank I (the user: "the sceptre gets
the +50% on Tier 1").

Today (1.20.0) three skills check `MissileKind::Arrow` / `HitBy::Bow` (`src/sim/dungeon/dungeon_arrows.cpp`
`Dungeon::Shoot`, `src/sim/dungeon/dungeon_monsters.cpp` `bleedRoll`, `venomHit`):

* Flaming arrows (`SkillId::FlamingArrows`): +40% (rank II +80%) of the shot on top, as fire, for stamina.
* Arrows of Satet (`SkillId::SharpArrows`): +5 (10) cut, may bleed.
* Sting of Serket (`SkillId::PoisonArrows`): may poison.

Eye of Horus and Quiver of Neith already say "ranged weapons". The ranged weapons: self-bow, composite bow, sling,
throwing stick, javelin, the was-sceptre (and the test bow).

## Plan

* **One test for "a ranged shot":** every missile the player's ranged weapon throws (`Dungeon::Shoot`, all
  `MissileKind`s), not `kind == MissileKind::Arrow`. Rename `HitBy::Bow` to `HitBy::Ranged` and set it for every
  player missile in `dungeon_arrows.cpp` (around line 250). Monster and trap missiles (darts, the Anubis fire bolt)
  stay out: they are not the player's.
* **Flaming arrows:** every ranged weapon. Bows, sling, stick, javelin: as today, +40% / +80% as fire.
  **The was-sceptre, rank I: +50% of its current total damage as fire** (the shot's damage after the shrine growth and
  might, what `Shoot` gets), the same stamina cost. Rank II: the implementer's choice, the bow's ratio says +100%
  ("twice the fire"). New tuning constants next to `FLAMING_ARROW_BONUS_PERCENT` (`src/level/rules/skills.h`), a
  per-weapon bonus (a `WeaponDef` field, or a check on `MissileKind::Bolt`) is the implementer's choice. The sceptre's
  own fire share (`mix = {40, 0, 20, 40}`) keeps its proportions as the bow's mix does: the bonus goes on top as fire.
* **Arrows of Satet, Sting of Serket:** every ranged weapon. A blunt stone or stick then cuts and may bleed too
  (the user, 2026-12-04: yes).
* **Brazier fire arrows** (`Player::fireArrows`, `dungeon_interact.cpp` lights them only with a bow owned): bows
  only, as today (the user, 2026-12-04). A shot lit at a brazier still neither gets the skill's bonus nor costs.
* **The looks:** a flaming shot of a sling, stick or javelin burns as the flaming arrow does
  (`dungeon_render_effects.cpp`); the sceptre's bolt: a hotter, redder bolt or flames on it, the implementer's choice.
* **Names** (the user left the rename to the agent; decided 2026-12-04): "Flaming arrows" becomes **Fire of Ra**
  (the sun's fire, the uraeus on his brow spits it; fits a bolt or a stone as well as an arrow). "Arrows of Satet"
  becomes **Edge of Satet** (Satet, she who shoots, still the archer goddess; the edge is the cut, on any missile).
  "Sting of Serket" stays (a sting fits every shot). `SkillId` names may stay or follow (`FlamingArrows`,
  `SharpArrows`, `PoisonArrows`), the implementer's choice; the saves store the skills as bits by `SkillId` number (`Heka::Dump`), so a rename loads
  old saves.
* **Texts:** "Bow shots" becomes "Ranged shots" (or "Shots") and the new names in `src/level/rules/skills.cpp`, the lore
  and `rank2` lines in `content/texts/skills.txt`, the manual (`docs/manual/index.html`), the journal field notes
  (`src/level/rules/journal.cpp`), the HUD stamina-skill sign if it names the skill, the character select text (the
  hunter starts with Arrows of Satet, `src/level/rules/characters.cpp`). Glossary rows: `sharp arrows`,
  `flaming arrows`, `skill names`, `Hunter`, `starting bonus` (`docs/glossary.md`); grep the docs for the old names.
* **Tests:** unit tests for a sling and a sceptre shot with each skill (damage, fire share, the sceptre's +50%), a
  monster missile not touched by them.
* No save format change (the skills and weapons are saved as before).

## Done (2026-12-04)

* `HitBy { Melee, Arrow, OtherShot }` with `isRanged(by)` instead of a rename to `Ranged`: the archer skills test
  `isRanged`; the stinger's coat (plan hunter-stingers) stays a bow's and a blade's ("a stone does not"), the Horns of
  Khnum's knockback stays the sling's (`OtherShot`).
* `SkillId::FireOfRa`, `EdgeOfSatet`, `StingOfSerket` (and the field notes); `FIRE_OF_RA_PERCENT`,
  `FIRE_OF_RA_BOLT_PERCENT` 50, `FIRE_OF_RA_BOLT_PERCENT_2` 100 (the bow's ratio). Text keys `skill.fire-of-ra`,
  `skill.edge-of-satet`, `note.fire-of-ra`, `note.edge-of-satet`. The skill icons and manual images keep their file
  names. Old leaderboard records keep the old names (stored as text, history).
* The bolt with Fire of Ra: an orange-red core, a size bigger. Other missiles: the flaming arrow's tip fire.
* Tests: `tests/unit/ranged_skills_all_weapons_test.cpp`, `archer_skills_test.cpp` (stones cut, bleed, poison now);
  looks: `tests/scenarios/solved/ranged-skills-all-weapons-looks.txt`.

## Play-test

* `bin/game --play tests/play/ranged-skills-all-weapons.txt`: Fire of Ra, Edge of Satet and Sting of Serket learnt; a
  sling, a throwing stick, a javelin and the was-sceptre given; giant rats, giant bats and a mummy in a row. Q turns
  Fire of Ra on.
* The Heka page (K): the names read Fire of Ra, Edge of Satet, "Ranged shots ...".
* Sling and javelin shots with the stamina skill on: they burn, cut and sometimes poison the monsters.
* The sceptre with the stamina skill on: the bolt hits about half again harder, the extra as fire.
