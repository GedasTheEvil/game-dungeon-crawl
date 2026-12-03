# Heavy monsters knock the player back (never into a pit)

Status: draft 2026-12-03, size M, needs nothing first.

## Idea

The user (2026-12-03): some monsters get a chance to knock the player back; which ones is the implementer's choice.
Related: [skill-knockback](skill-knockback.feature.draft.opus.md) (the player knocks monsters back).

The [side-scroller research](../research/side-scroller-comparison.md#4-stun-lock-and-taking-control-away) warns that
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
* Ties: with [stun-and-hit-grace](stun-and-hit-grace.feature.draft.opus.md), the shove counts as a hit for the grace.
* No save change (the shove is short-lived).
* Unit tests: a mummy's knocking blow by a pit edge → the player stops at the edge; on open floor → the full tiles;
  Seth's every-third blow.

## Play-test

* `--play tests/play/monster-knockback.txt`: mummies on open floor and by a spike pit. Let them hit you: some
  blows throw you back a step, and never into the pit.
* The High Priest's blows throw you farther than a mummy's.
