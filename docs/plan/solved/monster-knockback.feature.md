# Heavy monsters knock the player back (never into a pit)

Status: solved 2026-12-03 (play-tested by the user). Was: implemented 2026-12-03, waiting for the user's play-test. Was: draft 2026-12-03, size M, needs nothing first.

## Idea

The user (2026-12-03): some monsters get a chance to knock the player back; which ones is the implementer's choice.
Related: [skill-knockback](../skill-knockback.feature.md) (the player knocks monsters back).

The [side-scroller research](../../research/side-scroller-comparison.md#4-stun-lock-and-taking-control-away) warns that
being knocked into a pit is the genre's most hated death (NES Castlevania's Medusa heads, Mega Man, Blasphemous). So
this knockback is a threat to position, not a death sentence: it never ends in a pit or a death trap.

Today the player can already be shoved (`Dungeon::ShovePlayer`, `sim/dungeon/dungeon_charge.cpp`: Seth's roar,
chargers, wall spikes); no plain monster blow shoves.

## Plan

* **Who** (a `knockback` rule per kind in `level/rules/monster_kinds.cpp`: chance, tiles; the boss of each kin gets a
  stronger one, AGENTS.md Boss abilities):

  | Monster | Blow | Chance, tiles | Its boss (kin) | Boss's |
  |---|---|---|---|---|
  | giant scarab | a ram with the head | 25 %, 0.8 | Khepri | 40 %, 1.2, and his dung ball knocks too |
  | mummy | a two-handed swing | 30 %, 1.0 | High Priest | 40 %, 1.5 |
  | hippo | a head toss | 35 %, 1.2 | Seth | every third blow, 1.8 (on top of his roar) |
  | lesser Anubis statue | a sweep of the staff | 30 %, 1.0 | Anubis | 45 %, 1.6 |

  A giant kind only (not rats, bats, snakes): small things bite, big things shove.
* **The push:** a blow that hits and rolls the chance shoves the player away from the monster by its tiles
  (`ShovePlayer`), with a short stagger (no attack, no jump for about 300 ms; not a daze: no stars, no Daze card).
* **Never into death:** before the shove, the path is walked cell by cell: the shove stops at the last safe floor
  before a pit edge, a death trap, spikes, a rock fall's warned cell, quicksand or deep water (the player keeps their
  feet at the edge). A shove that would only cross a ledge down (a drop of 1 cell, no trap below) may drop them. If
  there is no room at all, the blow does the knock's share as extra damage instead (start: +20 %).
* **Not on a ladder, not while held, not in water** (wading: half).
* **Readable:** these blows use their wind-up as today (`MELEE_WINDUP_PCT`); a knocking blow has a heavier sound and a
  dust puff where the player lands. The journal's creature notes get a line ("Its blow throws you back").
* **Balance:** a shove away from a monster is also a free step back. Check that the four kinds' damage per minute in
  `bin/balance` stays about the same; the shove is the threat, not a damage boost.
* Ties: with [stun-and-hit-grace](../stun-and-hit-grace.feature.md), the shove counts as a hit for the grace.
* No save change (the shove is short-lived).
* Unit tests: a mummy's knocking blow by a pit edge → the player stops at the edge; on open floor → the full tiles;
  Seth's every-third blow.

## Done

* `KnockRules` per kind (`monster_kinds.cpp`): giant scarab 25 % 0.8, mummy 30 % 1.0, hippo 35 % 1.2, lesser Anubis
  30 % 1.0; also the Anubis guard (the Anubis boss's kin, AGENTS.md) as the lesser statue. Bosses throw farther, not
  more often: Khepri 40 % 1.2 (his ball 1.2 on every hit), High Priest 30 % 1.5, Seth every fourth blow 1.8,
  Anubis 35 % 1.6. Deviation from the table: with Seth's every third blow and the priest's and Anubis's higher
  chances, `bin/balance table` (30 seeds) put Seth at 73 % of max HP lost against 44 % before; a throw out of reach
  gives his charge, the priest's bolt and the minions their room. Now (30 seeds): the four kinds unchanged, Khepri
  ~same, Seth 44 → 61 %, priest 113 → ~136 % (his knocking mummies), the Anubis guard 73 → 81 %. Worth a look in
  [boss-fairness-audit](../boss-fairness-audit.feature.draft.opus.md).
* A knocking blow costs the monster its next attack (its attack timer and ranged cooldown restart): the knock is no
  damage boost.
* The throw (`Dungeon::knockPlayer`, `knockReach`, `knockSafe`): probed in 0.05-tile steps; stops at a wall, and
  `KNOCK_EDGE_MARGIN` (0.2) short of a drop of more than a cell, a spike or death trap, quicksand or a rock fall under
  way (the body tipped over a pit's edge when stopped right on it). A one-cell ledge may drop them. Less than 0.1 tiles
  of room: `KNOCK_NO_ROOM_PERCENT` (20 %) of the blow's lost HP again. Not on a ladder, held or travelling; wading half
  the tiles. Deep water is solid: a wall.
* Stagger `KNOCK_STAGGER_MS` (300): `AttackAllowed` and `JumpAllowed` refuse, silently. The thump is the power hit's
  sound (no new sound file), a dust puff where they land. `CreatureMove::Knock` in the journal; the creature notes of
  the nine kinds say it.
* Hit grace: the blow itself starts it (`TakeMonsterHit`), the throw adds no hit.
* No save change (`CreatureMove::Knock` is a new bit in the journal's moves; old saves: not seen yet).
* Tests: `tests/unit/monster_knockback_test.cpp` (open floor, the pit's edge, no room, Seth's fourth blow, every
  knocking kin's boss knocks farther, a lesser Anubis fight by the pit).

## Play-test

* `bin/game --play tests/play/monster-knockback.txt` (god mode): mummy and lesser Anubis statues on open floor and by a
  spike pit. Let them hit you: some blows throw you back a step with a thump and a puff of dust, never into the pit.
* `bin/game --play tests/play/monster-knockback.priest.txt`: the High Priest's staff throws you farther than a mummy's.
* Right after a throw, attack and jump wait a moment (about a third of a second).
