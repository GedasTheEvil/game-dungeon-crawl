# Large numbers shortened with k, m, b

Status: solved 2026-12-01 (play-tested by the user). Was: implemented 2026-12-01, waiting for the user's play-test. Was: draft 2026-12-01, size M, needs nothing first.

## Idea

Numbers of 10000 and more take a lot of room, mostly XP. Show them short: `20k` for 20000, `900k` for 900000, `5m`
for 5000000, `1b` for 1000000000. k thousands, m millions, b billions. Below 10000 nothing changes.

Real numbers, from the hall of records (`saves/leaderboard.txt`, the user's full run 2026-11-19, level 95):
XP 19429820 (`19m`), damage dealt 1063336, damage taken 164849, treasures 886, max HP 8492, stamina 2496, biggest
hit 1954. The XP curve (`levelXP`, `src/level/rules/progression.cpp`): 62k at level 20, 412k at 40, 2.66m at 60,
18.7m at 95. Riddle XP is a third of a level gap (`riddleXP`), so `+N XP` lines pass 10000 early and reach ~270k at
level 95. Max HP is close to 10000 at level 95 and passes it in a longer run.

## Plan

* One pure function, e.g. `std::string shortNumber(long long n)` in a shared text helper (near the other UI text
  formatting; `tools/where.py` for the spot), with unit tests: 9999 → `9999`, 10000 → `10k`, 20100 → `20k`,
  123456 → `123k`, 999999 → `999k`, 1000000 → `1m`, 5000000 → `5m`, 19429820 → `19m`, 1e9 → `1b`, negative numbers
  with their sign.
* Whole units only, no decimals (user, 2026-12-01: precision not needed): 20100 → `20k`, 1234567 → `1m`. Rounded
  **down** (never up), so 24999 is `24k`. Lower case suffix, no space.
* Use it where XP is shown to the player:
  * the XP line in the inventory stats (`src/ui/inventory.cpp`, now `"%d/%d"` of total XP and the next level's
    total): show the XP gained in this level against the XP this level needs, `levelXP(level + 1) - levelXP(level)`
    (e.g. `610k/810k` at level 95, not `19m/19m`), like the XP bar's fill (`levelProgress`). Hovering the line shows
    the total XP in a tooltip (`ui::tooltip`, [ui.md](../../ui.md#tooltip)), full number with thousands separators,
    e.g. `Total XP: 19,429,820` (user, 2026-12-01);
  * the leaderboard XP column (`scoreText`, `src/level/files/leaderboard.cpp`); the ranking still sorts by the raw
    value;
  * the status / toast lines with `+N XP` (kills, riddles, inscriptions, offerings, stargate, the riddle screen's
    reward line, the journal's late answer label, the offering question in the inventory, the merged
    `message_log.cpp` line). Riddles and inscriptions pass 10000 by mid game.
* Also the other run stats that grow large: damage dealt / taken on the death screen and in the hall of records,
  and HP (`cur/max`) in the inventory, the HUD and the journal, so a long run past 10000 HP stays short.
* Not changed: saves, recordings, scenario `expect` values, logs, the level checker: raw numbers only.
* Any other player-facing number that can pass 10000 (gold, score, kills, ...): grep and use the helper there too.

## Play-test

* `bin/game --play tests/play/large-number-display.txt`: a level 60 player (2.7m XP) three steps left of an unanswered riddle.
* Open the inventory (`i`): the XP line shows this level's XP like `35k/203k`, not `2700000/...`. Hover it: a tooltip
  shows `Total XP: 2,700,000`.
* Walk right 3, `e` at the riddle: the scroll says `Reward 61k XP`. Answer 42: the status line says `got 61k XP`.
* Main menu, hall of records (needs a finished run): XP and damage dealt show short (`19m`, `1m`).
