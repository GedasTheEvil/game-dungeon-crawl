# Horns of Khnum: a skill to knock monsters back, full XP for a push into a trap

Status: solved 2026-12-03 (play-tested by the user). Was: implemented 2026-12-03, waiting for the user's play-test. Was: draft 2026-12-03, size M, needs nothing first.

## Idea

The user (2026-12-03): a knockback skill. Melee weapons and the sling get a chance to knock a monster back, in the
direction of the hit. An injured monster pushed into a trap that dies from it gives the full XP.
Related: [monster-knockback](monster-knockback.feature.md) (monsters that knock the player back).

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

## Done

* `SkillId::HornsOfKhnum` at the end of the enum (old saves' skill bits unchanged), its card and rank II, its lore
  (`content/texts/skills.txt`), its icon (a ram's head, `tools/textures/skill_icons.py`), the manual's Heka list.
  It is the last card on the Heka screen (cards follow the id order).
* Chance (`knockbackChance`): 20 % + 20 % of the blunt share (a knife 20 %, a club 40 %), rank II +15 points, twice at
  a full power hit (`Player::SwingShare` 1), at most 100 %. Melee hits and sling stones only; a hit that kills does
  not knock.
* The push (`Monster::Push`, `Dungeon::updateMonsterPush`, its own phase before the attack): 0.8 tiles (rank II 1.3)
  over 200 ms, away from the player; stops at a wall, a closed gate or a shape it does not pass; not at a trap. Over
  a gap it falls to the floor below (the fall of one killed on the rungs, `DropTo`). Its bite under way is spent and
  its attack timer restarts. Not the monster's own move: the player's shove and this are separate rules (the
  monster's has no safe-floor check, the player's does).
* Who resists: bosses never move ("Khepri stands firm", once); `knockResist` hippo 60 %, crocodile 50 %, giant
  scorpion 40 %, mummy 40 %, sand worm 100 %; flyers slide in the air and do not fall; rooted, lurking, hidden,
  burrowing, climbing, leaping, charging or holding ones are not moved; a swimmer in the water half.
* Credit: `KNOCK_CREDIT_MS` (5 s) from the push; a death the player was not already rewarded for (a trap, a pit's
  fall, a trap's poison, fire, a rock) pays `rewardKill` with the status "Pushed to its death: N XP" (XP, journal
  kill, drops, the run's slay count). Poison, bleeding and fire the player gave already counted as theirs.
* Feedback: the dung ball's thud, a dust puff, "<Name> is knocked back" the first 3 times (per game session).
* No save change: push and credit are not saved; the skill is a new bit.
* Tests: `tests/unit/skill_knockback_test.cpp` (chance by weapon, rank and power; a rat into spikes: XP; into a pit:
  falls; a wall stops it; Khepri stands firm; club swings knock only with the skill).

## Play-test

* `bin/game --play tests/play/skill-knockback.txt` (god mode, the skill, a mace): three giant cobras, each on the edge
  of a pit behind it (spikes, spikes, a death trap). Walk right up to one and hit it: some blows stun it (stars), some
  knock it back with a thud; knocked into the pit it dies there, "Pushed to its death: N XP".
* The Heka screen: no Stun card; the Horns of Khnum is the first card, with both effects.
* `bin/game --play tests/play/skill-knockback.khepri.txt`: hit Khepri: he does not move, "Khepri stands firm"; his
  scarabs do fly back.

## Play-test feedback

### Round 1 (2026-12-03)

- [x] knockback works, but is not as great as other skills. Merge the Stun skill into it: one skill, the effects combined
  (also asked: the play script needs the ideal case, a monster with high HP next to a pit with spikes)

  Done: Stun is gone as a skill of its own; the Horns of Khnum took its place and save bit (`SkillId::HornsOfKhnum`
  is id 0, the Stun's; a save with Stun learnt has the Horns, its rank too), so 25 skills again. A hit rolls the stun
  (blunt share, as before) and the knockback, each on its own. Card "Blows may stun and knock foes back", rank II
  "Stuns and knocks more often, farther"; the lore merged; the ram icon in the Stun's cell; the manual's Stun entry
  is the Horns'. A Hall of Records run that names "Stun" shows the ram. A dev save with the short-lived id 25 drops
  it, its heka back (`Heka::LoadDump` masks the bits).
  The pit made right: a knock off a ledge carries the body to the middle of the gap's cell (it landed on the edge,
  out of the spikes' reach); the landing on spikes or a death trap deals a whole walk's hit at once
  (`Monster::TrapLanding`, shared with the ceiling spikes); a monster knocked into a pit stays the player's kill there
  however late it dies (the credit's 5 s ran out before a death trap killed a giant cobra). Play level
  `tests/levels/skill_knockback_pit`: three giant cobras (690 HP, coiled until near) on pit edges, spikes, spikes, a
  death trap; one knocked in dies in about 3.5 s on the spikes, at once in the death trap.
