# Horns of Khnum: a skill to knock monsters back, full XP for a push into a trap

Status: draft 2026-12-03, size M, needs nothing first.

## Idea

The user (2026-12-03): a knockback skill. Melee weapons and the sling get a chance to knock a monster back, in the
direction of the hit. An injured monster pushed into a trap that dies from it gives the full XP.
Related: [monster-knockback](monster-knockback.feature.draft.opus.md) (monsters that knock the player back).

Name (implementer may change): **Horns of Khnum**, the ram-headed god; a ram's butt is the knockback. A plain Heka
skill every character can learn, with rank II.

Today: a monster killed by a trap gives no XP (`dungeon_spikes.cpp`, "no XP for a trap's kill"); most monsters stop
at a trap's edge (only reckless walkers and the dead walk in, plan same-hazards-for-all). The player's shove exists
(`Dungeon::ShovePlayer`, `sim/dungeon/dungeon_charge.cpp`, `SHOVE_SPEED`), monsters have none.

## Plan

* **Skill:** `SkillId::HornsOfKhnum` (`level/rules/skills.*`, its card and journal text, the Heka screen; manual's
  Heka list). Rank I: a hit by a melee weapon or a sling stone knocks back with KNOCKBACK_PERCENT (start: 20 %) plus
  the weapon's smash share (as the Stun skill reads the blunt share, `gameplay_skills.h`): a club or a mace knocks
  most, a knife least. A power hit (plan skill-power-hit) at full charge doubles the chance. Rank II: the chance up
  (start: +15 %) and farther.
* **The push:** the monster slides KNOCKBACK_TILES (start: 0.8 tiles; rank II 1.3) away from the player over about
  200 ms (a monster `Shove`, as the player's, shared through the vitals or the walker step: one rule for both,
  plan same-hazards-for-all). It stops at a wall, a closed gate, a solid sub-cell. It does **not** stop at a trap's
  edge or a pit: that is the point. It can push off a ledge (the monster falls, as walkers do). While pushed, it does
  not attack; its attack wind-up is cancelled (a knock spends its bite).
* **Who resists:** bosses never move (they shrug: a "Stands firm" status the first time); heavy kinds (hippo,
  crocodile, giant scorpion, sand worm, mummy; a `knockResist` percent per kind in `monster_kinds.cpp`) take less
  distance or none; flyers (bats) are knocked in the air as far, and do not fall. A rooted monster (plant, mimic)
  does not move. Swimmers in water: half the distance.
* **Credit:** a monster the player knocked back keeps "pushed by the player" for KNOCK_CREDIT_MS (start: 5000).
  If it dies of a trap, a pit's fall, fire or a rock fall in that time, `rewardKill` as if the player had slain it:
  full XP, the journal kill, the drops, the run's slay count. Poison or bleeding the player gave already count as
  the player's? (check `rewardKill` callers; keep whatever rule exists for them).
* **Feedback:** a thud sound, a small dust puff, the status line "Knocked back" the first few times; a "Pushed to its
  death: N XP" status when the credit pays.
* **Balance:** the levels have many trap rows next to monsters: watch for an easy XP farm (a monster that respawns?
  — monsters do not respawn on load, plan no-respawn-on-load, so no farm).
* **Save:** the push and the credit are not saved (short-lived). The learnt skill is saved like every skill: a new
  `SkillId` at the end of the enum keeps old saves' skill ids.
* Unit tests: the chance by weapon; a pushed rat into a spike row dies → XP given; a boss does not move; the push
  stops at a wall.

## Play-test

* `--play tests/play/skill-knockback.txt`: the skill learnt, a mace, a row of rats with a spike trap behind them.
  Hit them: some fly back a step; one pushed into the spikes dies there and the status shows its XP.
* Hit Khepri: he does not move.
