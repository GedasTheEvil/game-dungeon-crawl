# Old save fixtures

Plan old-saves-load: `tests/unit/old_saves_load_test.cpp` loads each and checks its level, character, HP and bag.
Never edit one: it stands for a save a player has.

* `v<tag>.sav`: a save of each released tag from 1.6.1 on: the tag built in a worktree, then
  `bin/game --no-sound fixture.txt` (below) wrote it. Add one per release.
* `format-v3.sav`: the format of v3 (`WEAPONKEYS`, plan weapon-key-last-held), written by this build with the scenario
  below plus `give ranged 0`, `equip self-bow`, `equip short_sword` after `give melee 1` and `savegame` to this path.
* `format-v4.sav`: the format of v4 (`INV10`, plan weapon-copies-spent: a weapon's count is the copies not spent),
  written by this build with the scenario below with `give melee 1 3` and `upgrade short_sword` in place of
  `give melee 1`.
* `user-save3.sav`, `user-save4.sav`, `user-save5.sav`: the user's own (slots 4, 5 and 6), from before 1.0.0:
  October's INV8 and INV4 bags, the second without the `SAVEGAME` tag.
* `user-leaderboard.txt`: the user's leaderboard of 1.0.0.

The scenario that wrote the tags' saves:

```
level 3
wait 30
give potion 0 3
give melee 1
xp 300
hurt 7
walk right 2
wait 30
savegame /tmp/osl/out.sav
```
