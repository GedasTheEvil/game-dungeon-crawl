# Hunt of Onuris: the hunter's skill, meat from kills, eaten raw or cooked at a flame

Status: implemented 2026-12-01, waiting for the user's play-test. Was: draft 2026-11-30, size L, needs first: [unique-skills](solved/unique-skills.feature.md). Needs first: [kill-drop-bundle](solved/kill-drop-bundle.feature.md).

## Idea

The hunter's unique skill (plan [unique-skills](solved/unique-skills.feature.md): only the hunter sees and learns
it). The user's idea (2026-11-30, working name "hunting"): slain monsters leave body parts the hunter can use. Named
for Onuris (Anhur), the divine huntsman. This plan does the skill, the drop rule and meat; scorpion stingers (a
weapon coating) are the next plan, [hunter-stingers](hunter-stingers.feature.draft.sonet.md). More parts can come
later on the same table.

* With the skill, a kill of a kind that has a part leaves it at 60 % (the user's number).
* Raw meat: eaten like a potion is drunk (the Use button, a quick key), its own sound (a bite and chew, not the
  drink's gulp). Heals 10 % of max HP.
* Cooked meat: next to a flame (brazier, wall torch, oil lamp) a "Cook" button appears; it turns raw meat into cooked
  meat. Heals 20 % of max HP.

## Plan

* Skill `SkillId::HuntOfOnuris` ("Hunt of Onuris", short line "Slain beasts leave meat", rank II line), listed as the
  hunter's unique skill in the character table. Rank II: parts drop at 80 % and cooked meat heals 25 %.
* Parts per kind: a `part` field on `MonsterKind` (`src/level/rules/monster_kinds.cpp`, next to `ringDropPercent`),
  an `ItemKind` or none. Flesh and blood only: no part from a `bloodless` kind (mummies, statues, ushabti, lotus,
  chests), none from insects and spiders bar the scorpions (their stinger, plan hunter-stingers). Start table
  (implementer's pick, report it):
  * raw meat: rat, giant rat, bat, giant bat, crocodile, hippo, cobra, giant cobra, baboon;
  * none for now: scarabs, camel spider, tiny spiders, sand worm, egg cluster;
  * a boss leaves its kin's part every time (100 %), two pieces of meat (Sobek, Bat of Shezmu, Apep, Babi, ...).
  * Minions (a boss's summoned bats, scarabs) leave nothing: no farming an endless summoner.
* The drop: on its own roll in `Dungeon::rewardKill`, after the other drops, only while the player has the skill.
  Use the kill-drop path of plan [kill-drop-bundle](solved/kill-drop-bundle.feature.md): add the roll where
  that plan put the kill's rolls (no minions: the rule above), append the part to the kill's drop list; `dropLoot`
  lays it on a linen bundle (a boss's two pieces: two bundles side by side).
* Items: `ItemKind::RawMeat`, `ItemKind::CookedMeat` (`src/level/rules/items.*`), a new "food" use like the potions
  (stack in the bag, Use eats one). Eating goes through `PlayerActor` (`src/level/rules/player_actions.cpp`, beside
  `drinkPotion`): `eatFood`, its own `WorldSound::Eat` (a new sound, made as the other sounds are; docs/development.md
  or where the sounds are built). Heals at once, like a health potion (no regeneration safe rule). Counts in the run's
  stats as food eaten (not as a potion drunk).
* Cooking: when the player stands within 1 cell of a flame (`Dungeon::Lit` knows the flames; a brazier, a wall torch,
  an oil lamp; not a burning floor or a burning monster) and has raw meat:
  * the interact prompt "Cook meat" on the flame, and a "Cook" button on the inventory's meat (greyed with the hint
    "Needs a flame" when none is near).
  * Cooking turns all the raw meat in the bag into cooked meat at once, with a sizzle sound and a short smoke puff at
    the flame.
* Icons: raw meat, cooked meat (the item icon sheet, the other items' style). A floor model if the meat lies on the
  floor (Blender 5, docs/modeling.md: a small joint of meat, raw red, cooked brown).
* Texts: item names and lines, the skill's lore in `content/texts/` in the hunter's voice ("Nothing that bleeds goes
  to waste.").
* Save and load: the items as the others; a pending drop as `drop` is saved now.
* Level checker: no change (it models the weakest character); `bin/balance` and the loot tables never hand out meat
  (it comes only from kills with the skill).
* Glossary rows: Hunt of Onuris, part (body part), raw meat, cooked meat, cook. `tools/where.py` row: parts and food.
* Player manual: the hunter's skill, meat and cooking, a render of both.
* Unit tests (`tests/unit/`, naming the plan): no part without the skill; the drop rate per rank over seeded kills;
  no part from bloodless kinds and minions; a boss's two pieces; eating heals 10 % / 20 % (25 % at rank II) and plays
  the eat sound; cooking needs a flame within 1 cell and turns every raw piece; save and load keep the meat.
* Boss abilities: no monster gets an ability.

Open points (implementer's choice, report them):

* 60 % with swarms of rats and bats is a lot of healing; if the first levels get easy for the hunter, lower the small
  kinds' rate, not the big ones'.
* Meat spoiling (raw meat rots after a few minutes) was not asked for; leave it out unless the healing is too much.

## Done

* Start table: raw meat from rat, giant rat, bat, giant bat, crocodile, hippo, cobra, giant cobra, baboon; their bosses
  (Bat of Shezmu, Sobek, Seth, Apep, Babi) leave two pieces. None from scarabs, scorpions, spiders, the sand worm, the
  egg cluster and every bloodless kind (`monsterPart`). The giant scorpion and the scorpion queen wait for
  [hunter-stingers](hunter-stingers.feature.draft.sonet.md).
* Meat is two potion kinds at the end of the potions' group (`ItemKind::RawMeat`, `CookedMeat`, file ids potion 13
  and 14, `isFood`): the bag, the save, the inventory's tab and slots come with it. Eat (not Drink), its own card line
  ("Food, raw / cooked"), rank II's 25 % on the card; no offering (the gods want no scraps); not found yet, its slot
  says "Only a hunter's kill leaves it". Chests, levels, the editor, mimics and `bin/balance` never hand it out
  (weight 0, `mimicLoot` false, no chest bonuses round a kill's meat).
* The quick key: no new binding. H eats meat (cooked first) while health is over 60 %, a potion below, meat when no
  potion is left (`quickHeal`); the HUD's heal slot shows the joint then.
* Cooking: the flame within a cell along the row, a brazier first among as near ones (`Dungeon::FlameNear`). "Cook
  meat" comes before the brazier's "Light arrows": a hunter with a bow cooks, then lights. Sizzle, a puff of grey
  smoke over the flame (`Fire::COOK_SMOKE`, 1.2 s), the status line.
* The run's stats count food apart (`RunStats::EatenTotal`, the Hall of Records' "Food" list).
* Open points: the rates stay as asked (60 %, 80 %); no spoiling. Play-test the early levels for too much healing.
* Assets: `build_meat` (`tools/blender/models/items.py`, textures `meat_raw`, `meat_cooked`), the HUD's meat cell and
  the skill icon (`tools/textures/hud_icons.py`, `skill_icons.py`), `tools/audio/meat_sounds.py` (eat, sizzle).
* Tests: `tests/unit/hunter_onuris_test.cpp`, the screenshot scenario `tests/scenarios/hunter_onuris.txt`.

## Play-test

* `bin/game --play tests/play/hunter-onuris.txt`: the hunter with the skill (a heka left for rank II), a little hurt.
* Kill the rats and the bat: more than half leave raw meat on a bundle; the scarab and the mummy leave none.
* Eat raw meat (inventory: Eat, or H): a chewing sound, 10 % of health back; away from a flame its Cook button is greyed.
* Walk to the brazier (col 18): "Cook meat" shows; cook: all raw meat turns cooked, a sizzle and a puff of smoke; eat
  one: twice the health back.
* Kill the cobra, the crocodile and the giants: meat again; learn rank II on the Heka screen: 80 %, cooked heals 25 %.
