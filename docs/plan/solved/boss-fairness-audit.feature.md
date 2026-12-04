# Boss fairness audit: safe spots, off-screen hits, run-up length

Status: solved 2026-12-04 (play-tested by the user). Was: implemented 2026-12-04, waiting for the user's play-test. Was: draft 2026-12-03, size M, needs nothing first.

## Idea

From the [side-scroller research](../../research/side-scroller-comparison.md#6-difficulty-spikes-especially-bosses):
boss spikes were the top complaint in Lost Crown, Salt and Sanctuary, Spelunky 2 and Silksong (patched within weeks).
Salt and Sanctuary's arenas held the player in but let the boss fly off-screen and hit from there; Spelunky 2's Olmec
had a safe spot on a ladder that made the fight dull. With two players we cannot see a spike in the numbers, so audit
each boss by hand.

## Plan

For each zone boss (Khepri, Bat of Shezmu, Mother of Webs, High Priest, scorpion queen, Apep, Sobek, Seth, Rerek, and
the act IV bosses up to Anubis; `src/level/rules/monster_kinds.cpp`, the boss rooms in `content/levels/`):

* **Off-screen hits:** can the boss or its minions hit the player from outside the view (a ranged shot, a summon from
  a wall, a flyer above the top of the screen)? A scenario with screenshots at the moments the player takes damage.
* **Safe spots:** a ladder, a ledge, a crawl space or a cell where the player can hit (a bow, a sling) and the boss
  cannot reach. Each one found: fix (the boss gets a way to reach it, or the room changes) or keep on purpose and say so.
* **Run-up:** cells and seconds from the autosave before the fight to the boss (ties in with
  [autosave-boss-and-gates](autosave-boss-and-gates.feature.md); without it, from the level start).
* **Spike vs. neighbours:** with `bin/balance` (or `tools/balance/`), the fight's expected damage taken against the
  player's expected level and gear at that zone, next to the bosses before and after. A boss far above its neighbours
  gets tuned.
* **Death log:** if [death-log](death-log.tooling.md) exists, use its per-boss deaths.
* Output: a table per boss in this plan (findings, fix or keep), then fix the small things here; a big fix gets its own
  draft. Boss abilities stay paired with their kin (AGENTS.md).

## Findings (2026-12-04)

Sim: `bin/balance table --gear play` (the user's play-through gear) and `--gear gen`, tank HP lost and time; a boss's
target is 150% in 30 s (`targetOf`, `tools/balance/balance.cpp`). Run-up: `tests/unit/boss_run_up_test.cpp`.

| Boss (lvl) | Room | Off-screen | Safe spot | Run-up (save to boss) | Tank, play / gen | Verdict |
|---|---|---|---|---|---|---|
| Khepri (4) | flat, 1 row | pounce from up to 3.5 | none | 8.5 cells | 192% 27 s p4 / 173% | **fixed**: 2 scarabs alive at most (were 3): 146% 24 s |
| Bat of Shezmu (9) | flat, 3 rows high | screech reach 5; flies 2 rows up | none (a flyer) | 7.5 | 106% / 111% | keep; tells: draft |
| Mother of Webs (13) | flat, 2 rows | none (melee, webs near) | none | 7.5 | 108% / 144% | keep |
| High Priest (18) | flat, 1 row | bolt 1.8 | none | 7.5 | 145% 38 s / 164% (a death) | keep: on target in play gear |
| Scorpion queen (22) | flat, 2 rows | none | none | 7.5 | 113% / 132% | keep |
| Apep (27) | flat, ladders up to the arrival ledge | spit 2.5 | the ledge: **no**, his cobras dig out beside the player there (probe: 260 HP lost in 10 s) | 8.5 | 130% / 131% | keep; tells: draft |
| Sobek (32) | flat, 2 rows | none | none | 7.5 | 79% / 62% (kite 203%) | keep: below, not unfair |
| Seth (37) | flat, 2 rows | charge starts 2.5 to 7 out (the blow lands on the screen); roar 2.0 | none | 8.5 | 107% / 63% | keep; roar tell: draft |
| Rerek (41) | flat, 1 row | dives under the sand, comes up next to the player | none | 7.5 | 154% / 85% | keep |
| Babi (45) | flat, 2 rows, two pits | coal 1.4 (on the screen) | none | 8.5 | 174% 45 s / 92% | keep: above target, not above his neighbours (Rerek 154%, Anubis) |
| Anubis boss (54) | flat, 2 rows | bolt 2.0 | none | 8.5 | **dies** / **dies** (also with no guards) | **fixed on Easy** (the user): 3000 HP on Easy, 7200 on Normal, 9360 on Hard |

* **Off-screen:** the camera shows about 1.75 tiles either side (1280x720; Khepri's hitbox comes on the screen at a
  1.5-tile gap). Six bosses start an attack from farther out. Not a small fix: draft
  [boss-offscreen-tells](../boss-offscreen-tells.feature.draft.opus.md) (an edge marker that flashes on a windup, or the
  camera pulled back in a boss fight).
* **Safe spots:** every boss room is a flat hall on row 2, the arrival teleporter at one end, the boss gate at the
  other. Only Apep's has a ledge (the arrival); his DigOut summons reach it. None found.
* **Run-up:** the arrival teleporter is 9 cells from every boss; the boss-ahead autosave comes after 0.5 to 1.5 cells
  of walking, 7.5 to 8.5 cells before the boss, before it spawns: a reload is 2 to 3 s from the fight. The unit test
  keeps it so for every campaign boss.
* **Anubis boss:** his 7200 HP (3x, plan lesser-anubis-guard) is what kills in the sim: 2400 HP gives 155% 23 s, 3600
  253% 34 s, 4200 and up a death; his damage changes little. The user: lower to 3000 on Easy only. A boss HP cap per
  difficulty row (`DifficultyDef::bossMaxHp`, `spawnHealth`, `level/rules/difficulty.*`), 3000 on Easy; at Easy's 75%
  only he reaches it (Rerek 2550). The journal's HP field shows the same.
* **Death log:** [death-log](death-log.tooling.md) is new: no deaths logged yet. Read `tools/deaths.py`
  per cause after a few runs; a boss far above the others there is the next tuning.
* Old saves: nothing saved changes (a monster's max HP is worked out at its spawn, a saved boss fight's HP is clamped to
  it).

## Play-test

* `bin/game --play tests/play/boss-fairness-audit.txt` (Khepri's room, a level-7 player with a spear): walk right to
  him; no more than two scarabs at a time, the fight a little shorter.
* `bin/game --play tests/play/boss-fairness-audit.anubis.txt` (the Anubis boss's room on Easy, necropolis gear): walk
  right; his health bar starts at 3000 and drops visibly with each hit.
