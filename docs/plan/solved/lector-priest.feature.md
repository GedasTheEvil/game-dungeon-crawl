# Lector priest: an unlockable character with a staff that grows at shrines

Status: solved 2026-12-02 (play-tested by the user). Was: implemented 2026-12-01, waiting for the user's play-test. Was: draft 2026-11-30, size L, needs first: [character-select](character-select.feature.md),
[unique-skills](unique-skills.feature.md).

## Idea

The user's idea (2026-11-30): a fifth character, unlocked by finishing the game. A priest who reads the sacred texts,
fights with a staff like the Anubis's and has a journal of inscriptions only.

The name: **Lector priest** (Egyptian *kheri-heb*, "the one who carries the ritual book"). The lector priest read the
sacred texts aloud in the temple and in the tomb rites, and was the magician of Egyptian stories. He reads
hieroglyphs, so the name explains why he has Words of Thoth. "Priest", "shaman" and "wizard" were the user's working
names; the implementer keeps Lector priest unless the user says otherwise.

What makes the character different:

* **Unlock:** finishing the campaign (any ending, Renounced too) with any character unlocks him for the install.
  This is the first locked row in character-select's table and the first use of its unlock field and locked look.
* **Weapon: the was-sceptre** (the forked staff with an animal head the gods hold, the one the Anubis boss swings,
  `ANUBIS_MIX` in `monster_kinds.cpp`). A ranged weapon only he has:
  * Its shot is a bolt, like the Anubis's fire bolt, with a damage mix of blunt, fire and pierce (e.g. 40 / 40 /
    20; the implementer picks it). The mix means no monster resists all of it.
  * At its top level it is the strongest ranged weapon in the game (damage per second over a fight, `shots`
    included), stronger than a top-level composite bow. At the start it is about a self-bow, so the first levels stay
    fair.
  * It is never found: not in a chest, a container, a kill drop or any loot table, and never a copy that raises its
    level. A `unique`/`neverDropped` flag on the weapon def; the loot code and a unit test check it.
  * **Upgraded only at shrines, once per shrine:** at any shrine (Isis, Montu, Ptah, Amun, Serket), Pray (or a
    separate "Raise the sceptre" button next to the shrine's Upgrade) raises it one level, once per shrine placed in
    the campaign (the save remembers which shrines did it: level number and shrine position). The campaign has about
    17 shrines (Isis about one level in four, four of each other god): the top level should come in the last zones.
    Count the shrines in `content/levels/` and spread the levels so the curve fits; a level per shrine is not a must
    (e.g. a level every second shrine).
  * Melee twin rule (glossary "twin"): his melee weapon is the club everyone starts with; the sceptre is not a melee
    weapon (the implementer's pick, 2026-12-01). The ranged-weaker-than-melee rule is not for it.
* **Skill: Words of Thoth from the start**, like the archeologist. Through unique-skills' rule: his row lists Words
  of Thoth as a unique skill too (a unique skill is learnable by any character that lists it, not one only).
  Wisdom of Seshat: not his (stays the archeologist's). Name gates: not his either (character-select: the
  archeologist's only), unless the user decides otherwise.
* **Journal: inscriptions only.** He has a journal, but it holds the read inscriptions and nothing else: no diary,
  no monster pages, no field notes, no creature notes, no log. The journal screen opens on the inscriptions page and
  shows no other tabs. Toasts "added to the journal" only for inscriptions. Prologue and epilogue: none, as for the
  other non-archeologists.
  * Character-select has a "has journal" flag. Make it a set of journal parts (`JournalPart` or the screen's tabs)
    per character: the archeologist all, the lector priest inscriptions, the others none.
  * Inscriptions read give the full XP and exploration score, like the archeologist.

## Plan

* Character table: a row for the lector priest: name, one line ("A temple reader of sacred books. The walls speak to
  him."), model base name, journal parts = inscriptions, unique skills = Words of Thoth, start skills = Words of
  Thoth, start items = the club and the was-sceptre (in hand), unlock = campaign finished.
* Unlock: when a run ends with a win (`win_entry.cpp`, any `RunEnding`), set the unlock in the cross-run progress (the
  same place as character-select's unlocks). The select screen shows him as a dark silhouette with "Finish the
  campaign" until then.
* Weapon: a new `ItemKind` for the was-sceptre, its `WeaponDef` (ranged, bolt, damage mix, range, shots, level
  curve), the never-dropped flag, the shrine upgrade (Interaction at a shrine, the per-shrine flag in the save).
  Shrine UI: the button or the Pray line says what happened ("Ptah's power runs into the sceptre. It is level 4.");
  a shrine that already gave its level says so.
* Bolt look: reuse the Anubis's fire bolt look, tinted or smaller; the hit spark shows the mix.
* Models: a new look on the shared player rig (character-select's `humanoid_player.py`): shaved head, white linen
  kilt and robe, a leopard skin over one shoulder (the priest's mark) or the lector's sash across the chest. Original,
  no known film or game priest. The sceptre as a held item model (a new Blender script, docs/modeling.md); its shot
  needs a cast pose or clip (raise the sceptre, the bolt leaves its head), or reuse the bow's shoot clip if it reads
  right. Check every clip in renders.
* Journal: the per-character journal parts (see Idea). Check every `Journal` user again (character-select listed
  them) for what the inscriptions-only journal shows.
* Level checker: it models the weakest character (character-select); the sceptre only makes play easier, no checker
  change.
* Save and load: the character id (character-select), the sceptre's level, the shrines that raised it.
* Texts: the look/name-gate lines in his voice (character-select's columns), the sceptre's name and line in the
  items texts, a lore line.
* Player manual: his row on the characters page, the sceptre and the shrine rule.
* Glossary rows: "Lector priest", "was-sceptre" (the player's weapon; the Anubis's is the same word), "unlock".
  `tools/where.py` row for the shrine upgrade.
* Unit tests (`tests/unit/`, naming the plan): locked until a win, unlocked after (both endings); no loot table, chest
  or drop ever gives the sceptre; a shrine raises it once and only once; the same shrine twice does not; save and
  load keep the level and the used shrines; at top level its DPS beats the top composite bow; his journal shows only
  inscriptions.
* Boss abilities: no monster changes.

## Implementation notes

* Numbers: damage 8, growth 25% a level, 5 shots, range 3 tiles, min range 0.3 (was 0.6, halved after review), mix blunt 40 / fire 40 / pierce 20,
  top level 22 (`WeaponDef::topLevel`; others keep `MAX_WEAPON_LEVEL` 5). One level per shrine: the campaign has 29
  shrines (lvl7 to lvl54), so the top (21 raises) comes at the 21st shrine (lvl43) if he prays at every one, later
  with some missed. Over a 20 s fight with the shot recovery: level 1 within 80..130% of a self-bow, level 22 past a
  level-5 composite bow (`tests/unit/lector_priest_test.cpp`).
* Shrine raise: Pray as for anyone (the blessing), then `Dungeon::raiseSceptre`: the shrine's place (level number,
  col, row) once (`PlayerStats::ShrineRaised`, saved as a `SHRINES` line), `ItemBag::RaiseAtShrine`. No separate
  button. Lines: "The power of Ptah runs into the sceptre. It is level 4." / "Ptah has given the sceptre all this
  shrine holds." / at the top "The sceptre holds all the power it can.". Copies never raise it (`CanUpgrade` refuses),
  never offered (`Spares` 0); the inventory card shows "Shrines: Pray to raise, next N dmg".
* Never found: `isLootWeapon` (not a test weapon, not shrine-raised) in the chest, trapped chest, kill drop, mimic,
  levelgen and balance rolls; the level checker errors on one in a chest; the editor does not offer it.
* Bolt: `MissileKind::Bolt`, a near-flat arc, no model: the Anubis's fireball (`FIRE_BOLT` look) at 0.8 size with a
  pale gold core, and its light. It fizzles on a wall (`FireHiss`). It does not burn webs (no level change).
  Sounds `sceptre_raise`, `sceptre_bolt` (`tools/audio/weapon_sounds.py`). HUD icon: the atlas's last cell
  (`Icon::Sceptre`).
* Journal parts: `CharacterDef::journal` is a set (`JournalParts`, a bit per `JournalPart` plus the log). Diary: the
  prologue and epilogue. Inscriptions: reading (else the look). Creatures: the "Journal: ..." toasts. Riddles: the
  royal names, so the name gates (he gets a gate line). Expedition: the torn page's "(journal)". The screen shows only
  the kept sections and opens on the first one; the "new" marks count kept sections only (`anyNewKept`). The
  greyed-out journal's tooltip names the keepers ("Archeologist and Lector priest only").
* Unlock: `Unlock::CampaignFinished`, true with any Hall of Records run or the per-install `saves/unlocks.txt` line
  `campaign-finished`, written by `WinEntry::Follow` at any campaign win (also when the name entry is skipped).
* Words of Thoth is listed as unique by the archeologist and the lector (both may learn it); Wisdom of Seshat stays
  the archeologist's.
* Models: `tools/blender/models/lector.py` (shaved head, bare chest, knee-length pleated kilt, the lector's white sash
  with red edges, a broad collar, gold armlets, a papyrus roll case on the hip; no headwear), the sceptre
  `build_was_sceptre` in `items.py`. The shot reuses the generic weapon swing (raised back, swung forward), no clip.
* Scenarios: `tests/scenarios/solved/lector_priest.txt` (shrines, inscription, journal, bolts),
  `tests/scenarios/solved/lector_priest_select.txt` (the locked card).

## Play-test

* Main menu, New Game (no campaign won on this install): the lector priest, the fifth card, is a dark silhouette with
  "Finish the campaign"; Enter refuses him. Then `bin/game --play tests/play/lector-priest.txt`: he starts with the
  sceptre in hand (Shrine of Ptah at col 4, inscription at col 7, Shrine of Isis at col 30).
* Shoot a few monsters with the sceptre: the bolt flies, hits with the mixed spark, a fire-resistant monster still
  takes the blunt and pierce part.
* Pray at a shrine: the sceptre goes up a level, the line says so; pray again: no second level.
* Read an inscription: translated at once; open the journal: only the inscriptions page.
* Save, quit, load: the sceptre level and the used shrine stay.
