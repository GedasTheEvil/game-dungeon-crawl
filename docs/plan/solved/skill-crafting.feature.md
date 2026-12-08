# Crafting skill, weapons past level 4, rings and amulets past tier 3 and away from a shrine

Status: solved 2026-12-08 (play-tested by the user). Was: implemented 2026-12-08, waiting for the user's play-test. Was: draft 2026-12-08, size L, needs first: [weapon-copies-spent](../weapon-copies-spent.feature.md),
[shrine-upgrade-pairs](shrine-upgrade-pairs.feature.md).

## Idea

From the user: a new skill, Crafting, one rank. Without it the weapon cap drops from level 5 to 4; with it there is
no cap. Without it rings and amulets stop at tier 3 (Gold, Normal). With it, they also upgrade away from a shrine, for 3 instead of 2. At a shrine, a Crafting
upgrade may jump two steps.

## Plan

* Skill: "Crafting", one rank (`nullptr` rank-2 text, like Hunt of Onuris), in every character's set (not a unique
  one). Add it like the last skills (plan hunter-onuris, plan skill-regeneration): `SkillId`, `SKILLS`, the icon, the
  lore and texts, the journal id, the save of learnt skills (new tag or the existing skill bits; old saves: not
  learnt). Name: "Crafting" unless a god fits better (Ptah is the craftsmen's god but "Djed of Ptah" is taken; the
  implementer may name it, e.g. "Hands of ..."). Rank text: "Weapons past level 4; upgrade rings and amulets
  anywhere".
* Weapon cap: `MAX_WEAPON_LEVEL` becomes 4 without Crafting, none with it (the cost stays L copies from L to L + 1,
  plan weapon-copies-spent). The cap now depends on the player's heka: `CanUpgrade` and `Spares` take it (a flag or the
  cap). The UI "Max level" row and spares follow. A weapon already at level 5 (an old save, no Crafting) keeps level
  5 and cannot go higher; the save load clamp (`item_bag_legacy.cpp`, `topWeaponLevel`) must not cut it to 4.
* Ring and amulet cap (from the user): without Crafting, upgrades stop at the third step: an amulet at Normal, a ring
  at Gold. Grand amulets and Sky iron rings come only from Crafting upgrades (or found in the levels, as now). The
  details row says why ("Crafting needed" in place of "n / 2" at the cap, the Upgrade button disabled). Old saves keep
  the Grand amulets and Sky iron rings they have.
* Away from a shrine with Crafting: a ring or an amulet upgrades from 3 of a kind (not 2). The Upgrade button shows
  (today Offer/Merge show only at a shrine) and asks first (the shared confirm box). The story (from the user): every
  ring and amulet upgrade needs a god's blessing; at a shrine the god gives it for the pair, away from one the third
  copy is given up to call the blessing from afar. The box says so, e.g. "No shrine here: a third <name> is given
  up to call the blessing from afar. Upgrade?"; the skill's lore and rank text tell the same. Without Crafting: as now (shrine only, the amulet's disabled "Only at a shrine" hint).
* At a shrine with Crafting, any upgrade (weapon, ring, amulet) has a 10% chance to go up two steps for the cost of
  one: a weapon +2 levels, a ring two metals, an amulet two tiers. At the top it goes up one (no grand + 1). The roll
  uses the game's seeded random (the sim's, so scenarios are repeatable). A toast or message says so ("Ptah guides
  your hands: two steps"). Weapons still upgrade anywhere; the jump is only at a shrine.
* Tuning constants (3 copies, 10%) in the gameplay tuning header with the other skill numbers.
* Boss abilities: none. Balance: weapons past level 5 now grow without cap (L copies per step, decided with the
  user); count the copies of each weapon in the 54 levels and note in the plan how far a weapon can get.
* Save: learnt skill (see above); no other new data. Old saves: no Crafting, levels kept.
* Unit tests: Gold and Normal cap without Crafting; cap 4 without, 6 reachable with; level 5 kept on load without Crafting; 3 rings away from a shrine;
  the jump with a forced roll, and not past the top.

## Implementation notes

* Name: Hands of Ptah (`SkillId::Crafting`, appended: the save's skill bits, old saves have it not), one rank, every
  character's; icon in `tools/textures/skill_icons.py` (a potter's wheel, two hands shaping a gold ring); lore
  `skill.hands-of-ptah`, field note `note.hands-of-ptah` (`FieldNote::Crafting`, `FIELD_NOTE_COUNT` 101 + ...).
* Rules (`item_bag.*`): `Crafting` flag on `CanUpgrade` / `Upgrade` / `CanMerge` / `Merge` (default No for the
  tests); `WEAPON_CAP` 4, `weaponCap`; `WEAPON_LEVEL_LIMIT` 99 only bounds a save's number (the load clamp,
  `topWeaponLevel`), so an old level 5 stays. Rings and amulets share `CanStep` / `TakeForStep` (`upgradeStep`,
  `nextStep`, `needsCrafting`, `upgradeTakes`): 2 at a shrine, 3 away with Crafting. `Upgrade` / `Merge` return the
  steps gone up; `steps` 2 is the jump, one at the top.
* The jump: `craftSteps` (player_actions) rolls `CRAFT_JUMP_PERCENT` on the game's gameplay random at a shrine with
  Crafting, for weapons, rings and amulets; the toast starts "Ptah guides your hands: two steps.".
* Inventory: away from a shrine with Crafting a ring shows the shrine row (Offer greyed, Upgrade); an amulet's
  Upgrade button. Both ask first (`AskAway`, the box text of the draft). At the cap the ring's Upgrade and the
  amulet's button say "Crafting needed", the amulet's row too (the ring card has no "n / 2" row; its button tells).
* Balance (weapons, from the chests placed in the 54 levels; a weapon chest's bonus copy, mimics and kill drops add
  some): to reach level L takes 1 + L(L - 1) / 2 held. Club 33 placed + the start one and Flint Knife 35: level 8
  (29 held), 9 with a few bonus copies; Bronze Sword 25, Nubian Bow 25: 7; Medjay Spear 20, Khopesh 18: 6; Medjay
  Javelin 14: 5; Pear Mace 8, Epsilon Axe 7: 4; Chariot Bow 5, Duckbill Axe 4: 3 to 4. A level 8 club hits 3.8x its
  base (+40 % a level), a level 7 sword 1.6x (+10 %). The was-sceptre's top no longer beats every bow at every level
  with Crafting (the lector-priest test compares at level 5, the top of before).

## Play-test

* `bin/game --play tests/play/skill-crafting.txt`: Crafting not yet learnt, heka to learn it, a level 4 club with 10
  copies, 3 copper rings, 3 lesser armor amulets, 2 gold rings, near a shrine.
* At the shrine, I: the gold ring says "Crafting needed". Away from it: the club at "Max level"; the copper ring has no Upgrade. Learn Crafting (K).
* I: the club upgrades to 5 and 6. The ring's Upgrade asks about 3 rings; yes: a silver ring, 0 copper left.
* At the shrine, upgrade the amulet pairs a few times (give more): now and then two tiers at once, with the message.
