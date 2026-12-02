# Difficulty setting: multipliers for player health, monster health, XP and drops

Status: solved 2026-12-02 (play-tested by the user). Was: implemented 2026-12-02, waiting for the user's play-test. Was: draft 2026-11-30, size M, needs [character-select](character-select.feature.md) first.

## Idea

The user (2026-11-30): a difficulty is picked at New game, on the character select screen. It is a set of multipliers
for player health, monster health, XP gain and drop rates. Today's balance is "Normal" (all x1).

An older idea, [difficulty-setting](../wont-do/difficulty-setting.feature.md), was dropped on 2026-11-06. It changed monster damage,
potions and traps. This plan uses other knobs and puts the pick on the select screen.

## Plan

* Difficulty table: data in `src/level/tuning/`, next to the character table (character-select), with one row per
  difficulty: id, name, one line for the screen, four game multipliers and a score multiplier. Suggested start values (implementer tunes them):

  | Difficulty | Player max health | Monster health | XP gain | Drop rate | Score |
  |---|---|---|---|---|---|
  | Easy | x1.5 | x0.75 | x1.25 | x1.5 | x0.75 |
  | Normal | x1 | x1 | x1 | x1 | x1 |
  | Hard | x0.75 | x1.3 | x0.85 | x0.7 | x1.5 |

  Any number of rows; no `if (difficulty == ...)` in the rules. Normal is the default.
* Where each multiplier applies:
  * Player max health: on top of the character's multiplier (the guard's +20 %), multiplied together. Levels and
    items that raise max health get the multiplier too, so the ratio holds.
  * Monster health: a monster's max health when it spawns (placed, summoned, generated, bosses too). Damage dealt and
    taken stay as they are.
  * XP gain: one place, `PlayerStats::AddXP` (`level/rules/player_stats.cpp`), on top of the character's XP multiplier
    (the guide's). Every source goes through it (kills, riddles, inscriptions, offerings, stargate).
  * Drop rate: the chances in `RollKillDrop` (`level/loot.cpp`: the weapon drop, the boss drop, `ringDropPercent`),
    clamped to 100 %. If [kill-drop-bundle](kill-drop-bundle.feature.md) or
    [monster-health-drops](monster-health-drops.feature.md) is solved by then, their rolls get it too.
    Containers placed in level files stay as they are: the level files are the source of truth.
* Select screen (character-select): a difficulty row under the character carousel, left/right or a click to change,
  Normal shown first. Its line in plain words ("More health, more drops, weaker monsters"). Keys, mouse and pad like
  the other rows (docs/ui.md).
* Fixed for the run: no change mid-run, no Options row. Stored in the save; old saves load as Normal.
* Hall of Records (`ui/menu/records_view.cpp`, `level/files/leaderboard.h`): the record stores the difficulty id
  (`RunRecord`, `writeRecord` / `readRecords`) and each row shows it. Old records read as Normal.
* Final scores (the user, 2026-11-30): the difficulty's score multiplier applies to every board order
  (`RecordOrder`, `scoreText`, `rankRecords`):
  * XP: the record's XP divided by the difficulty's XP gain multiplier, times the score multiplier, so Easy's extra XP
    does not count twice and Hard's lower XP gain is no penalty.
  * Explored: `explorationScore` times the score multiplier.
  * Time (lower is better): the play time divided by the score multiplier for the rank. The column shows the real
    time, with the difficulty next to it, so the shown time is never a made-up one.
  * Rounded to whole points. A unit test ranks an Easy and a Hard run with the same stats: Hard first in every
    order.
* Level checker and `tools/balance`: always Normal. No level changes. Easy and Hard only move numbers, so levels
  stay passable.
* Player manual: a line for each difficulty on the characters page.
* Glossary row "difficulty" (game setting; not the levelgen's 1-to-10 `campaignDifficulty`, so the two do not get
  mixed up). A `tools/where.py` row for the table.
* Unit tests (`tests/unit/`, naming the plan): each multiplier applies (player max health with the character's
  multiplier, a spawned monster's health, XP through `AddXP`, a drop roll's chance with a fixed seed over many rolls);
  Normal changes nothing; the score multiplier in each board order; save and load keep the difficulty; an old save loads as Normal.
* Boss abilities: no new abilities. Bosses get the monster health multiplier like every monster.

Open points and decisions:
* Names: Easy / Normal / Hard (implementer, 2026-12-02): plain words read at once on the select screen; themed names
  would need a line each to say which is which.
* Unlocks: the difficulty does not affect them, for now (the user, 2026-11-30). A character unlocked on Easy is
  unlocked.

## Implementation notes (2026-12-02)

* Table: `src/level/rules/difficulty.*` (next to the character table in `rules/`, not `tuning/`: it is a table of
  rows like `characters()`), the draft's start values.
* XP: in `PlayerStats::XPGain`, the one gate every XP earned in play passes (kills, riddles, inscriptions,
  offerings, stargate; the status lines show it). `AddXP` stays as given, for the scenario `xp`.
* Monster health: `MonsterLinks::healthPercent` from the player's difficulty, applied in `Monster::Spawn`. The
  journal's creature page shows the HP as met on the run's difficulty.
* Drops: the weapon drop, the ring, the kill potion, the boss's strength potion and the hunter's body part chances,
  each clamped to 100 %. The boss's amulet chest is sure on every difficulty.
* Select screen: the row at the panel's foot (cards a little shorter); Up focuses it, Left / Right choose, a click on
  an arrow steps, a click or Enter on the name goes round.
* Hall of Records: a Difficulty column and a details row. Scenario command `difficulty <id>`.

## Play-test

* `bin/game --play tests/play/difficulty-multipliers.txt` (level 1 on Easy): the HUD says 75 max health; a rat takes
  fewer hits than on Normal, the XP bar fills a quarter faster.
* Main menu, New Game: the difficulty row under the characters, Normal picked. Up then Left / Right, or the arrows
  with the mouse, change it. Start on Hard: 38 max health, monsters need more hits, fewer weapon chests.
* Save, quit, load: same difficulty (the max health stays). After a win the Hall of Records shows a Difficulty
  column, the run's details a Difficulty row, and the XP and Explored scores with the difficulty's share.
