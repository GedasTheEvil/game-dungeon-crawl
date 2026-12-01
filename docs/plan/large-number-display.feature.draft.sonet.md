# Large numbers shortened with k, m, b

Status: draft 2026-12-01, size S, needs nothing first.

## Idea

Numbers of 10000 and more take a lot of room, mostly XP. Show them short: `20k` for 20000, `900k` for 900000, `5m`
for 5000000, `1b` for 1000000000. k thousands, m millions, b billions. Below 10000 nothing changes.

XP is the real case: `levelXP` (`src/level/rules/progression.cpp`) passes 10000 near level 4, about 62k at level 20,
about 130k at level 30. m and b come for free; the game hardly reaches them.

## Plan

* One pure function, e.g. `std::string shortNumber(long long n)` in a shared text helper (near the other UI text
  formatting; `tools/where.py` for the spot), with unit tests: 9999 → `9999`, 10000 → `10k`, 12345 → `12.3k`,
  123456 → `123k`, 999999 → `999k`, 1000000 → `1m`, 5000000 → `5m`, 1234567 → `1.23m`, 1e9 → `1b`, negative numbers
  with their sign.
* Three significant digits, rounded **down** (never up): `24.9k/25k` instead of `25k/25k` just before a level up.
  A trailing `.0` is dropped (`10k`, not `10.0k`). Lower case suffix, no space.
* Use it where XP is shown to the player:
  * the XP line in the inventory stats (`src/ui/inventory.cpp`, `"%d/%d"` of current and next level XP);
  * the leaderboard XP column (`scoreText`, `src/level/files/leaderboard.cpp`); the ranking still sorts by the raw
    value;
  * the status / toast lines with `+N XP` (kills, riddles, inscriptions, offerings, stargate, the merged
    `message_log.cpp` line). Mostly below 10000, so mostly unchanged; use the helper anyway for one rule.
* Not changed: saves, recordings, scenario `expect` values, logs, the level checker: raw numbers only.
* Any other player-facing number that can pass 10000 (gold, score, kills, ...): grep and use the helper there too.

## Play-test

* `bin/game --play tests/play/large-number-display.txt`: a script that gives the player XP past 10000 (e.g. level
  10).
* Open the inventory: the XP line reads like `52.1k/62k`, not `52134/61917`.
* Kill a monster: the XP status line is as before (small number).
* The leaderboard (after death or from the menu) shows XP shortened.
