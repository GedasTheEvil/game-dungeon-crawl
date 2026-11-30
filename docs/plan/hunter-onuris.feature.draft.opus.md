# Hunt of Onuris: the hunter's skill, meat from kills, eaten raw or cooked at a flame

Status: draft 2026-11-30, size L, needs first: [unique-skills](unique-skills.feature.draft.opus.md).

## Idea

The hunter's unique skill (plan [unique-skills](unique-skills.feature.draft.opus.md): only the hunter sees and learns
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
  Use the kill-drop path (`Monster::SetDrop`, `dropChest`). If plan
  [monster-health-drops](monster-health-drops.feature.draft.sonet.md) is in by then, it has widened the drop to a
  list: add the part to it. If not, widen it here (that plan then reuses it). Meat in a little chest looks odd:
  plan [kill-drop-bundle](kill-drop-bundle.feature.draft.opus.md) puts kill drops on a linen bundle instead; else,
  if the game has loose items on the floor (`Hazards` / "what lies on the floor", `sim/dungeon/`), lay the meat
  there instead, picked up by walking over or the interact key like other floor items; the implementer decides and
  says why.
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

## Play-test

* `bin/game --play tests/play/hunter-onuris.txt`: the hunter with the skill, rats, bats, a crocodile and a brazier.
* Kill a few: more than half leave raw meat; a mummy or a scarab leaves none.
* Eat raw meat: chewing sound, a little health back.
* Walk to the brazier: "Cook meat" shows; cook: all raw meat turns cooked; eat one: twice the health back.
* Away from any flame the inventory's Cook button is greyed.
