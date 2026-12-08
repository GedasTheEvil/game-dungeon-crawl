# Tests

Two kinds: unit tests of the GL-free library code, and scenario tests of the running game. `make test` runs both
(the unit tests first).

## Unit tests

[doctest](https://github.com/doctest/doctest) (one header, `external/doctest/doctest.h`). `tests/unit/*_test.cpp`
link `build/librender.a`, `build/libsim.a`, `build/liblevel.a` and `build/libbase.a` only: no window, no GL
context (`gl_core_test.cpp` checks `Mat4`, `MatrixStack`, `Batch` and the wide lines on the CPU). Besides them the
audio mixer (`src/audio/mixer.cpp`, SDL3) for `mixer_test.cpp`, on SDL's dummy driver (silent), and the key map
(`src/input/keymap.cpp`, SDL's scancodes) for `keymap_test.cpp`. `make unit` builds
`bin/unit` and runs it in parallel shards (`tools/unit_shards.sh`: one seeded random order cut into windows, each
shard through the load gate; a failed shard's output in full, then one summary line). Every test case runs once, in
one shard, in its own process with other cases: a test must not depend on another one's state or order, and a file
it writes needs its own path. `make unit-serial` runs `bin/unit` in one process; `bin/unit -tc="*gate*"` runs the
matching test cases. A new file in `tests/unit/` is picked up by the makefile. Test the rules there first;
a scenario is for what needs the game running (drawing, timing, input).

`tests/unit/sim_world.h` (`SimWorld`) runs the world without the game: it loads a level as `level path` does, steps
it one tick at a time on the virtual clock as the game loop does (`Tick`, `Wait`, `WaitTicks`), presses the keys as
the scenario commands do (`Walk`, `WalkTo`, `HoldWalk`, `Climb`, `Jump`, `Interact`, `Attack` and `HoldAttack` (a power hit) with the weapon `Equip`
put in hand, `Wear` for an amulet, `OpenChest`, `SaveAndLoad`), and reads the player, the monsters (`dungeon.Boss()`,
`NearestMonster()`, `Monsters()`), the journal (`Saw`, `JournalTried`) and the world events (`said`, `Told`). Monster
AI, missiles, mechanisms, traps and the bosses are tested there (`sim_test.cpp`, `monster_rules_test.cpp`,
`world_rules_test.cpp`, `reach_test.cpp`, `clip_state_test.cpp`, and a file per monster or feature: `hippo_test.cpp`,
`climb_test.cpp`, `wall_spikes_test.cpp`, ...). A scenario is for what needs the drawing or the input path.

Golden dumps (`golden_test.cpp`): every campaign level's decorations and fires as text, diffed against
`tests/unit/golden/decor_lvlNN.txt`. A change to the decor scatter or to a level shows up as a diff. After a wanted
change, `GOLDEN_UPDATE=1 bin/unit -tc="*golden*"` writes the files anew; review them with `git diff`.

## Scenario tests

Scripted game runs for agents and regression checks. The game reads a script, plays it on a
fixed-step virtual clock, saves screenshots and state, then exits with a status code.

```
make test                                      # every tests/scenarios/*.txt
make test SCENARIO=tests/scenarios/smoke.txt   # one script
make test SCENARIO=tests/scenarios/solved/x.txt  # a parked one (not in `make test`)
JOBS=4 make test                               # at most 4 at a time (default: (nproc - RESERVE_CORES) * 4 / 5, at least 1)
RESERVE_CORES=6 MIN_FREE_MB=4096 make test     # start a new one only while 6 cores idle and 4 GB free (default 4, 4096)
MIN_SWAP_FREE_MB=2048 make test                # and 2 GB of swap free (default 4096)
HEADLESS=0 make test                           # real windows instead of Xvfb, one at a time
bin/game tests/scenarios/smoke.txt               # direct run, real window
bin/game a.txt b.txt ...                         # a batch: one load, each script in a fork (no screenshots)
SCENARIO_DRAW_ALL=1 bin/game tests/scenarios/smoke.txt  # the same, watchable
```

`tests/scenarios/solved/` parks the scenarios of solved plans that need a screenshot (the rest became unit tests).
`make test` skips them; run one by name to look at its screenshots. `make test` skips `tests/scenarios/snapshots/` too:
`make snapshots` runs those ([Render snapshots](#render-snapshots)). They are kept for history: a parked scenario may
fail once the rules have changed since, which is no bug and needs no fix.

### Kept scenarios

What stays in `make test`. Do not solve these away while their plan is open; solving a plan turns its scenarios into
unit tests or parks them (above). Each has a one-line why in its first comment.

| Scenario | Guards | Why a unit test cannot |
|---|---|---|
| `smoke` | level 1 loads, the player walks both ways, frames render | needs the whole game and a window (cheap guard, always run) |

`tools/run_scenarios.sh` runs the scripts in parallel, each under its own `xvfb-run` when it is installed.
Each game starts through the load gate `tools/load_gate.sh`, the one `make tidy` and the build use too: before a
start it samples CPU idle (0.5 s, `GATE_SAMPLE_S`), available memory and free swap, and waits while any is short or `JOBS` jobs run.
The jobs of all runs at once count together. A game started less than `GATE_LOAD_S` seconds ago (default 15) still
counts as `GATE_LOAD_MB` (default 1500) more memory to come: it loads its models and textures for several seconds.
Gated jobs run on the last `GATE_CPUS` cores (default: the job cap), so the first cores stay free for the desktop.
Each game runs niced with one llvmpipe thread (`LP_NUM_THREADS=1`). The last lines report peak parallel runs,
seconds held back, minimum idle cores, minimum free memory (and at the start), minimum free swap and the wall time.
Headless, the scripts without a `screenshot` (the path scripts) run in batches, as many as the job cap, the longest
scripts spread first: `bin/game a.txt b.txt ...` loads the assets once, then runs each script in a fork of the loaded
game, one after another ([plan](plan/solved/scenario-light-startup.md); `make paths` ~4x faster). A fork never draws: a
script that comes to a frame a lone run draws (a menu, the inventory, the journal: their `Draw()` keeps the UI state
the next key reads) stops there and runs again alone, after the batches. So every `result.txt` is the same as a lone
run's. Run from the repo root. `SCENARIO_TIMES=file` writes the time and ticks of each scenario; profiling and the
other measuring recipes: [performance-testing.md](performance-testing.md).

## Behaviour in test mode

- The start menu is skipped. User keyboard and mouse input is ignored. `key esc` opens the in-game menu; drive it
  with `mouse` / `click` (`tests/scenarios/solved/menu.txt`, `credits.txt`).
- Sound uses the SDL dummy driver (silent).
- One tick = 16 ms of game time. Each tick runs due commands, then `Update()`, then `Draw()`.
  All `timer` objects read the virtual clock (the game's too: it moves a tick per update), so a script with the same
  seed gives the same frames on every run.
- Ticks run back to back, not every 16 ms of real time. Only frames with a screenshot are drawn in full. In a
  script without a `screenshot` (the path scripts) the other frames on the gameplay and death screens skip `Draw()`
  (this made `make paths` ~25x faster, [plan](plan/solved/scenario-skip-world-draw.md)); in a script with one
  (particles and easing advance in `Draw()`) and on the UI screens they run `Draw()` with a 1x1 scissor (the UI
  screens advance their own animations there, such as the inventory's turntable).
  `SCENARIO_DRAW_ALL=1` (set by `HEADLESS=0`) draws every frame at the normal pace, to watch a run.
- Window size comes from `resolution` (default 1280x720).

## Play by hand

Two flags start a normal, hand-played game: play speed, sound, `saves/settings.ini`, a time-based seed, your own
keyboard and mouse, no main menu. Nothing is written to `saves/` unless you save, but the autosave (`saves/autosave.sav`, [autosave](plan/solved/autosave.md)): after the setup and at the game's own safe moments, so the death screen's Retry works there; and the session's [recording](#recordings), with the setup in it.

```
bin/game --level 7                       # campaign level 7, a fresh player
bin/game --level content/levels/lvl3             # a map file
bin/game --level gen:42:5                # a generated level (seed 42, difficulty 5)
bin/game --play tests/scenarios/solved/skills.txt  # a scenario's setup, then you
bin/game --no-sound --level 7            # the same, silent (any flag combines with it)
```

`--level` takes what the `level` command takes. The exit leads on as in the campaign (level N+1 by the level
number; after a map file or a generated level, whatever the dungeon's level number gives).
A fresh level 1 player rarely survives past level 5: for a deeper level, write a `--play` script that also sets the
stats and gear (`xp`, `gear`, `give`, `learn`) or `god` ([plans.md](plans.md#implemented)).

`--play` runs the script's setup commands at once in the first frame: `resolution` (ignored, the settings' size wins),
`seed`, `god`, `peace`, `level`, `give`, `equip`, `upgrade`, `wear`, `xp`, `gear`, `heka`, `learn`, `curse`, `campaign`, `character`, `difficulty`, `poison`, `hurt`, `tire`, `stamina`, `firehit`, `blind`, `daze`, `prop`,
`torch`, `decal`, `flatdecal`, `mirror`, `container`, `riddles`, `inscriptions`, `names`, `chest`, `camera`, `motion`, `toon`, `toonblurfirst`, `cutscenes`, `pullback`, `hitboxes`, `hints`, `gifts`, `killboss`, `killmonster`, `hurtboss`, `monsterhp`, `bosshp`, `poisonboss`, `poisonmonster`, `bleed`, `bleedmonster`, `loadgame`. At the first
other command (`wait`, `walk`, `jump`, `key`, `screenshot`, `expect`, `quit`, ...) the script stops and you take over.
The setup needs a `level` or `loadgame`, else the game prints why and exits with 2. A bad flag prints the usage, exit 2.
`--no-sound` mutes music and sound effects (SDL's dummy audio driver), e.g. for runs in the background.
`tests/play/` holds play-test scripts for plans waiting for the user's play-test, one per plan (`<plan-slug>.txt`),
for `--play` only; `make test` does not run them. `tools/plan.py solve` removes a plan's script
([plans.md](plans.md#solved)).
`bin/game SCENARIO.txt` (no flag) is the scenario run described above; it is always silent.

## Commands

One command per line. `#` starts a comment.

A new command is a row in `commandDefs()` (`src/level/files/scenario_script.cpp`: name, argument parser, usage), its run in the group function it belongs to
(`src/test/scenario.cpp`: `runSetupCommand`, `runInputCommand`, `runItemCommand`, `runProgressCommand`, `runMonsterCommand`,
`runPlayerCommand`, `runWorldCommand`, `runDataCommand`) plus its `case` in `runInstant`'s list (`-Wswitch` asks for it), an example line in
`tests/unit/scenario_script_test.cpp` and a row in the table below. A new `expect` field is a row in `fieldDefs()` and
its getter in `src/test/scenario_fields.cpp`. The unit tests fail until this page lists both.

| Command | Meaning |
|---|---|
| `resolution W H` | Window size. Only before `level`. |
| `seed N` | Seed of the game's random streams (`GameRandom`: loot, the riddle deck, clip start frames), applied at each `level`. Default 1. Each blood effect has its own stream. |
| `god` | The player takes no damage (`Player::TakeHit`). Death tiles still kill. |
| `peace` | The monsters leave the player alone, as after the win (`Dungeon::SetPeace`): no attack, step, shot or summon, so no hold, daze or curse either. Kept over `level`. For the scripts of `make paths`: the checker does not model the monsters. |
| `level N` / `level path` / `level gen:SEED:D` / `level gen:SEED:D:ZONE` / `level gen:SEED:D:ZONE:boss` | Load campaign level N (`content/levels/lvlN`, [levels.md](levels.md)), any map file, or a generated level with that seed and difficulty 1-10 (with a zone's slug, `necropolis`: a zone level, [levels.md](levels.md#levelgen-random-levels); with `:boss` after it, the zone's boss level; a zone level carries its zone's inscriptions). The player starts fresh, like New Game. Required before gameplay commands. `... at COL ROW` starts in that cell instead of the entrance (on its floor; a cell sealed off from the entrance, like a boss room, too). |
| `wait T` | Wait T ticks, or `500ms`, or `2s`. |
| `waittraps COL N left\|right` | Wait until the player, walking from here that way at `WALK_SPEED`, gets through the run of N rhythm traps on their row from column COL (its leftmost) without one coming out on them (`rhythmRunClear`, as the checker's crossing walk, with a margin). Fails after 1200 ticks. `levelcheck --script` writes one before each run with wall spikes in it. |
| `waittell` | Wait until the boss in play winds up a tell (`Monster::Telling`: a screech, a ranged clip before its shot, a charge's windup, a pounce, a roll's windup, a grab's; [boss-offscreen-tells](plan/solved/boss-offscreen-tells.feature.md)). Fails after 1200 ticks. |
| `walk left\|right\|up\|down N` | Hold the walk key until the player is N tiles away on that axis: the play speed (`WALK_SPEED`, one step a tick, `stepHeldWalk`). `up`/`down` work on ladders only. The command fails if the player does not move for 30 ticks. Float steps can stop a hair short (4.9999 for 5): walk a bit past a cell edge you need to be in. |
| `walk to X` | Walk along the row until the player's map x reaches X, whichever way it is. Fails like `walk` when blocked. `levelcheck --script` uses it, so its steps do not add up errors. |
| `hold left\|right\|up\|down T` | Hold the walk key for T (ticks, `500ms`, `2s`), whether the player moves or not. Never fails: for walking into a wall. |
| `sprint on\|off` | Shift down / up (sprint). It stays down until `sprint off`. |
| `crouch on\|off` | The down key held / let go off a ladder ([plan](plan/solved/crouch.md)): the player crouches on the floor, and stays down with the key up under a ceiling too low to stand. |
| `jump`, `attack`, `interact` | Same as the key press (interact = open a chest, take its item once open (a second press, after its clip), a riddle, ...). |
| `attack up` | The attack key let go: a [power hit](plan/solved/skill-power-hit.md)'s charge (begun by `attack` with the skill and the stamina-skill toggle on) swings on the next tick. |
| `camera M N` | Set the camera `rotM`/`rotN` (not clamped). |
| `motion on\|off` | Options > Graphics > Motion effects (sprint blur, FOV kick, vignette). On by default; scenarios never read or write `saves/settings.ini` ([settings.md](settings.md)): they run with the default settings and key bindings. |
| `toon on\|off` | Toon shading (F1): cel-banded lights and ink outlines. |
| `shadows off\|basic\|realistic` | Options > Graphics > Shadows ([model-shadows](plan/solved/model-shadows.feature.md)): none, a soft patch under each model, or the default: the shadows the nearest lights cast (shadow maps). |
| `uifont parchment\|dejavu` | Options > Display > Text font: the body and small text in parchment (default) or DejaVu, TrueType at the drawn pixel size (plan sharp-text-ttf). Not saved. |
| `toonblurfirst on\|off` | Toon mode's sprint blur before the ink lines (on) or over the finished picture (off, default); plan sprint-toon-blur-and-extras. |
| `cutscenes on\|off` | Options > Graphics > Cut-scenes: a lever or a boss's death that opens a gate off the screen shows it ([cinematic effects](plan/solved/cinematic-effects.md)). Off in scenarios, so their timings stay; any `key` skips a cut-scene playing. |
| `pullback on\|off` | Options > Graphics > Boss pull-back: a boss fight pulls the camera back to the farthest zoom step this window allows ([boss-offscreen-tells](plan/solved/boss-offscreen-tells.feature.md)). On by default. |
| `hitboxes on\|off` | Debug outlines (F3 with `--debug`): monster hitboxes red, the player's green, the equipped weapon's reach yellow. Only after `level` (a level load keeps it). |
| `hints on\|off` | The first hints ([controls-help](plan/solved/controls-help.feature.md)) in this run, though it is no campaign run; also their switch. Off by default in scenarios (no campaign run). |
| `gifts on\|off` | Every shrine offering brings a gift ([offering-gift](plan/solved/offering-gift.feature.md)); the god's weights still pick which. Off by default. |
| `screenshot name` | Save the next frame as `NNN_name.png`. |
| `key C` | Key press, as typed: one character or `enter`, `esc`, `space`, `tab`, `backspace` (`key i` opens the inventory), or a special key by its name in [settings.md](settings.md) (`key left`, `key f12`, `key f1`). |
| `pad B [up\|ps]` | A gamepad button goes down (`up`: lets go), by its name in [settings.md](settings.md) without `pad_` (`pad a`, `pad lt`, `pad dpad_up`; plan sdl3-gamepad): in the game its binding, on a screen the d-pad is the arrows, `a` Enter, `b` Esc; `start` is Esc. The HUD shows the pad's key caps after it, a PlayStation pad's with `ps`. |
| `stick left\|right X Y` | A gamepad stick moves to X, Y (-1..1 each, y down): the left one past the dead zone holds the walk and climb keys (on a screen: an arrow), the right one turns the look each tick until it is back at 0 0. |
| `hurt N` | The player loses N HP straight away (no armour, ignores `god`), to test healing and the HUD. |
| `stamina inf\|off` | `inf` keeps the player's stamina full (every spend is refilled at once, as `god` cancels damage); `off` ends it. Off by default; a level load keeps it, as `god` does. The HUD and the stamina potions behave as usual (the bar just stays full). `tire N` while `inf` is on drains for one tick only (it refills the next). |
| `stamina N` | Set the stamina to N straight away (clamped to the max), for tests of the low-stamina rules. |
| `tire N` | The player loses N stamina straight away (down to 0), to test the stamina potions and the HUD. It regenerates as usual. |
| `firehit N` | The player takes an N HP fire hit, as from a fire attack: armour does not stop it, the fire guard cuts it, and it sets them burning for a few seconds ([fire damage](plan/solved/fire-damage.md)). No damage in `god` mode, but the burning shows. |
| `blind MS` | The player is blinded for MS milliseconds, as by a blinding spit ([plan](plan/solved/giant-cobra-blinding-spit.md)): the dark green edges, the blur; wading clears it twice as fast. Works in `god` mode too. |
| `daze MS` | The player is dazed for MS milliseconds, as by a giant bat's screech ([plan](plan/solved/giant-bat-screech.md)): half the walk speed, no sprint, no jump, a ladder let go of; the view wobbles (with motion effects on). Works in `god` mode too. |
| `poison weak\|medium\|strong` | The player is poisoned with that tier, as by a poisoned bite: it (re)starts that tier's timer ([poison](plan/solved/poison-and-antidote.md)). Works in `god` mode too, only the damage is not taken. |
| `grab` | The living monster nearest the player starts a grab's tell now, as when its bite rolls one (`MonsterKind::hold`, plans [crocodile-hold-bite](plan/solved/crocodile-hold-bite.md), [giant-scorpion-grab](plan/solved/giant-scorpion-grab.md)): the jaws or claws open, the lunge follows; `expect held` tells whether it caught the player. Fails if it does not grab or is grabbing already. |
| `stun` | The level's boss while it lives, else the living monster nearest the player, is stunned for 1.5 s (a boss for half, not again within 5 s), as by a blunt hit with the Horns of Khnum ([skill-stun](plan/solved/skill-stun.md)): it stands, its clip paused, stars over its head; a flyer drops to the floor. Fails when it cannot be (lurking, hidden, in a leap or a charge). |
| `poisonmonster weak\|medium\|strong` | The living monster nearest the player is poisoned with that tier, as by the player: its kill by the poison gives the XP. It may shrug it off (`MonsterKind::poisonResistPercent`, [monster poison](plan/solved/monster-poison.md)); `expect nearest_poison` tells. |
| `prop COL NAME` | Put the prop NAME (`DECOR_NAMES` in `src/level/decor.h`: `cat`, `osiris`, `thoth_ibis_standing`, ...) on column COL of the player's row, over whatever the level's scatter picked there. For props the scatter would only place by chance. |
| `torch COL on\|off` | Put a wall torch on column COL of the player's row, or take the scattered one away: its light (a light shunner keeps out, `Dungeon::Lit`). |
| `decal COL NAME\|none [mirror]` | Put wall decal NAME (`DECAL_DEFS` in `src/level/decor.h`, spaces as `_`: `crack`, `glyph_column`, `night_barque`, ...) on the back wall of column COL of the player's row, centred, at its anchor's height (the middle for a free one), or take the scattered one away ([decal-normal-maps](plan/solved/decal-normal-maps.feature.md)). |
| `flatdecal COL floor\|ceiling NAME\|none` | Put floor or ceiling decal NAME (`FLAT_DECAL_DEFS` in `src/level/decor.h`, spaces as `_`: `crack`, `moss`, `sand_dust`, `root_tips`, ...) in column COL of the player's row (a ceiling one: under the first ceiling up the column), centred (grass and flowers against the back wall), or take the scattered one away ([floor-ceiling-decals](plan/solved/floor-ceiling-decals.feature.md)). |
| `mirror COL ROW WAY` | The mirror in cell (COL, ROW) points WAY at once (`down`, `left`, `up`, `right` or 0 to 3; plan sunlight-mirrors); `levelcheck --script` sets the mirrors a beam needs with it. |
| `container COL KIND [STANCE]` | The treasure on column COL of the player's row looks like KIND (`CONTAINER_NAMES` in `src/level/containers.h`: `chest`, `coffer`, `basket`, `canopic`, `jar`, `table`, `coffin`; `cursed_coffin`: a coffin with the execration text), standing as `STANCES[STANCE]` (0 facing the camera, the default; 1-2 angled, 3-4 side-on, 5 at the back wall, 6-7 against a side wall), over whatever the level's scatter picked. |
| `riddles PATH` | Load the riddles from one file or a directory instead of `content/riddles/` ([riddles.md](riddles.md)). |
| `speakname` | Type the level's royal name (`Dungeon::LevelName`, [names.md](names.md)) into the open name gate scroll, key by key, as the player would; `key enter` speaks it. Fails when the scroll is not open or no names are loaded. |
| `inscriptions PATH` | Load the wall inscriptions' texts from one file or a directory instead of `content/inscriptions/` ([inscriptions.md](inscriptions.md)). Fails on a problem in the files. |
| `names PATH` | Load the royal names of the name gates from one file or a directory instead of `content/names/` ([names.md](names.md)); a file of one name gives every level that name. Fails on a problem in the files. |
| `give TYPE ID [N]` | Add N (default 1) items to the inventory. TYPE: `melee` (0 club, 1 short sword, 2 spear, 3 dagger, 4 khopesh, 5 epsilon axe, 6 duckbill axe, 7 mace, and the test weapons 8 smash test, 9 stab test, 10 cut test, 11 fire test, [test weapon](glossary.md)), `ranged` (0 self-bow, 1 composite bow, 2 sling, 3 throwing stick, 4 javelin, 5 bow test), `potion` (0 small health, 1 large health, 2 might, 3 armor, 4 life, 5 small stamina, 6 large stamina, 7 antidote, 8 lesser resistance, 9 greater resistance, 10 water blessing), `amulet` (its place among the amulets: 0-3 strength lesser .. grand, 4-7 armor, 8-11 health, 12-15 poison guard, 16-19 trap guard, 20-23 smash, 24-27 cut, 28-31 stab guard, 32-33 regeneration normal, grand, 34-37 venom, 38-41 fire guard, 42-45 crushing, 46-49 cleaving, 50-53 piercing, 54-57 shots, 58-61 quick shots; then the Blessed one of each type in that order: 62 strength .. 77 quick shots, only by `give`, [blessed tier](glossary.md); [tools/editor/readme.md](../tools/editor/readme.md)), `ring` (its place among the rings, copper, silver, gold per gem: 0-2 garnet, 3-5 lapis, 6-8 feldspar, 9-11 jasper, 12-14 crystal, 15-17 amethyst; then sky iron, one per gem in that order: 18-23; then Blessed, likewise: 24-29). |
| `select ITEM` | In the open inventory, select the item and open its tab, like a click on its slot. ITEM: its label with `_` for spaces (`club`, `short_sword`, `spear`, `self-bow`, `small_health`, `large_health`, `might`, `armor`, `life`, `small_stamina`, `large_stamina`, `antidote`, `lesser_resistance`, `greater_resistance`, `water_blessing`). Fails when the inventory is not open. Scenarios pick items with it, not by slot position. |
| `sort found\|name\|strength\|recent` | In the open inventory, sort the open tab's found items that way, like a click on its button (`found`: the default, `ItemKind` order; [plan](plan/solved/inventory-sort-orders.md)). The selection stays. Fails when the inventory is not open. |
| `equip WEAPON` | Take the weapon in hand, like a click on its slot in the inventory: `club`, `dagger`, `short_sword`, `khopesh`, `epsilon_axe`, `duckbill_axe`, `mace`, `spear`, `smash_test`, `stab_test`, `cut_test`, `fire_test`, `self-bow`, `composite_bow`, `sling`, `throwing_stick`, `javelin`, `bow_test`. The test weapons take exactly 1 HP a hit (`smash_test` blunt, `stab_test` stab, `cut_test` cut, `fire_test` fire, `bow_test` pierce, never out of shots): for scenarios that need many hits on one monster. Fails when the weapon is not held. Scenarios equip with it, not with the number keys (they cycle per class). |
| `upgrade WEAPON [N]` | Upgrade the weapon N times (default 1), like the inventory's Upgrade button: each level spends its copies ([weapon-copies-spent](plan/solved/weapon-copies-spent.feature.md)). WEAPON as in `equip`. Give the copies first (`give melee 0 7` and `upgrade club 3`: a level 4 club, 1 copy left). Fails when the copies run out or the weapon is at its top level. |
| `wear AMULET` / `wear off` / `wear RING left\|right` | Put the amulet on, like a click on its slot and the Wear button (one at a time: the worn one comes off), or take the worn one off. AMULET: its label with `_` for spaces (`lesser_amulet_of_strength`, `amulet_of_health`, `grand_amulet_of_trap_guard`). A ring goes on that hand like its card's hand button (the ring there comes off); RING: its label (`gold_ring_of_regeneration`, `copper_ring_of_speed`). Fails when it is not held. |
| `xp N` | Gain N XP, like killing monsters. Each level up adds max HP and refills HP and stamina (level 2 at 1000). |
| `gear A M P` | Add A armour, M might and P % max HP, as the potions do (for a player of a later level, with `xp`; plan monster-balance). |
| `savegame FILE` / `loadgame FILE` | Save / load the game. A bare file name is in the output directory; a path is taken as is. Never load from `saves/`: those are real games, not committed, overwritten by play. |
| `autosave` | Write the autosave as at a level start ([autosave](plan/solved/autosave.md)), into the output directory as every autosave of a scenario: a scenario never writes `saves/autosave.sav`. Fails if it was not written (the player is dead). |
| `chest TYPE ID [N]` | Open N (default 1) treasure chests holding that item: the item plus the random bonus loot, like a pickup. |
| `mouse X Y` | Move the mouse to X% Y% of the window, Y from the bottom (hover). |
| `press X Y` / `release X Y` / `click X Y` | Move there, then left button down / up; `click` does both in one tick. |
| `dump` | Write the state line (x, y, hp, stamina, level, screen, alive, won; screen is `menu`, `inventory`, `riddle`, `map`, `journal`, `skills`, `death` or `gameplay`) to the result. |
| `killboss` | The boss in play dies, as if the player killed it (XP, boss gates). Fails if no boss is in play. |
| `killmonster [all]` | The living monster nearest the player dies, as if the player killed it: through the killing hit (XP, field note, drop, death clip and sound, every kill hook). On the boss it does what `killboss` does. `all`: every living monster on the level, nearest first. Fails if no monster lives. |
| `killdrops N` | A kill's weapon drop chance in percent from now on (`RollKillDrop`, default `KILL_DROP_CHANCE`), kept over level loads: 100 for a play-test of the kill drops ([kill-drop-bundle](plan/solved/kill-drop-bundle.feature.md)). Bosses always drop their amulet, minions and mimics never a weapon. The potion every kill may leave ([monster-health-drops](plan/solved/monster-health-drops.feature.md)) is its own roll, not set by this. |
| `hurtboss N` | The boss in play takes an N HP hit, as from the player. Fails if no boss is in play. |
| `monsterhp N` | The living monster nearest the player gets N HP (N >= 1; above its max HP the max grows with it, so the health bar stays right). No hit: no hit reaction, no XP, no journal note, no aggro. Fails if no monster lives. `expect nearest` reads it back. |
| `bosshp N` | The same for the boss in play (boss phases that hang on HP follow). Fails if no boss is in play. `expect boss` reads it back. |
| `heka N` | The player earns N heka, as if the bosses of levels 5, 10, ... were slain (only heka, no kill, no field note); a boss of those levels slain later gives none. For `learn` and the Heka screen. |
| `page N` | The earlier expedition's page N goes into the journal, as if picked up on this level (`Journal::FindPage`). Fails if there is no such page or it is in already. |
| `learn SKILL [2]` | Spend a heka on the skill, like the Heka screen's Learn button, also on a sealed one (its rules not in the game yet). SKILL: its name in lower case, `_` for spaces, no apostrophes (`stun`, `words_of_thoth`, `eye_of_horus`, `serkets_favour`). Fails when it is learnt already or no heka is free ([skills](plan/solved/skills.md)). `2`: also its rank II (one more heka; on a learnt skill only the rank II), fails on a skill without one ([skill-upgrades](plan/solved/skill-upgrades.feature.md)). |
| `curse CURSE [greater]` | Lay a curse on the player, as by a cursing hit (status line, field note): `weakness`, `clumsiness`, `vulnerability`, `fatigue`, `disease`, `slowness`, `palsy`, `insanity`; `greater` for the greater grade ([curses](plan/solved/curses.md)). It (re)starts its 2 minutes. |
| `campaign` | Mark the run as one begun with New Game on level 1 ([leaderboard](plan/solved/leaderboard.md)): its win offers the leaderboard entry. Scenarios and play runs write the leaderboard to their output directory (`tests/out/<name>/leaderboard.txt`), never to `saves/`. |
| `character ID` | The player becomes that character ([character-select](plan/solved/character-select.feature.md)): `archeologist`, `guard`, `hunter`, `guide` (`characters()`, `src/level/rules/characters.cpp`), with its start as on the select screen: fresh stats with its multipliers, its start skills (no heka spent), the bag with its items and the weapon in hand, the journal or none, its model. The run's statistics stay. Put it after `level` and before the commands that build on the player (`give`, `learn`, `wear`, `xp`, ...): it resets what they did. Without it the player is the archeologist as before (no start skill: Words of Thoth only by `learn`). An unknown id fails with the list of ids. A `--play` script with it starts as that character (no select screen; neither without it). |
| `difficulty ID` | The run's difficulty ([difficulty-multipliers](plan/solved/difficulty-multipliers.feature.md)): `easy`, `normal`, `hard` (`difficulties()`, `src/level/rules/difficulty.cpp`), as picked on the select screen: the player's max health, XP gain and kill drops follow it; the player is healed to the new max and the level's living monsters get its health share at full health (later spawns get it anyway). `character` after it keeps it. Without it: Normal. An unknown id fails with the list of ids. |
| `bleed weak\|medium\|strong` | The player bleeds with that tier as from a sure cut ([bleeding](plan/solved/bleeding.feature.md)): the cut rate (a Cut Guard) still scales the chance; the status line and the field note. `expect bleed` tells. |
| `bleedmonster weak\|medium\|strong` | The living monster nearest the player bleeds with that tier, as from a sure cut by the player (its bleed kill gives the XP); its cut rate scales the chance, a bloodless kind never bleeds. `expect nearest_bleed` tells. |
| `poisonboss weak\|medium\|strong` | The boss in play is poisoned with that tier, as by `poisonmonster`. Fails if no boss is in play. |
| `expect F OP V` | Assert. F: `x y hp stamina level alive won might armor equip_type equip_id keys poison resist water_blessing fire_ward fire_rate xp riddle bars cutscene boss minions attacking shots decor_tier nearest nearest_poison nearest_bleed nearest_burning burning bleed blind daze crouched held coffins chests journal journal_solved journal_notes journal_inscriptions journal_tried maxhp worn safe tab selected heka skills curses records deaths death_screen ending_screen ending quicksave latest_save skill_card_lines  hints map_screen answer zoom` `map_screen` = 1 while the draft map is open, `answer` = the characters in the riddle's answer box ([map-needs-seshat](plan/solved/map-needs-seshat.feature.md)); `zoom` = the camera's distance step in percent, `camera_distance` ([camera-zoom](plan/solved/camera-zoom.feature.md)); `skill_card_lines` = the most lines a skill's effect takes on its Heka card (at most 2 fit, [plan](plan/solved/heka-card-effect-two-lines.bug.md)); `hints` = bit mask of the first hints shown this run, in `FirstHint` order (jump 1, climb 2, attack 4, sprint 8, power hit 16, healing 32, stamina 64, antidote 128; [controls-help](plan/solved/controls-help.feature.md)); `latest_save` = the newest save Retry and Continue load: 0 none, -1 autosave, -2 quick save, N slot N, a `savegame save<N-1>.sav` makes slot N ([retry latest save](plan/solved/retry-latest-save.md)); (`tab` = the open inventory tab, 0 weapons, 1 potions, 2 amulets, 3 rings; `selected` = the selected item's place in its tab's grid, from 0, in the open sort order; `heka` = heka free to spend; `skills` = skills learnt; `records` = runs on the leaderboard; `deaths` = the run's deaths, `death_screen` = 1 while the death screen is open ([autosave](plan/solved/autosave.md)); `ending_screen` = 1 while the ankh's choice is open, `ending` = the newest record's ending, 0 Immortal, 1 Renounced, -1 no record ([ending choice](plan/solved/ending-choice.feature.md)); `quicksave` = 1 while the quick save file exists ([quick save](plan/solved/quick-save.md)); `curses` = bit mask of the curses running, in `Curse` order (weakness 1, clumsiness 2, vulnerability 4, fatigue 8, disease 16, slowness 32, palsy 64, insanity 128); `maxhp` = max HP with the worn amulet; `worn` = the worn amulet's id (as in `give amulet`), -1 if none; `safe` = 1 while no monster can chase or attack the player (no longer gates any regeneration, [regen-safe-rule](plan/solved/regen-safe-rule.feature.md)); `keys` = bit mask of the lock colours held, red 1, blue 2, green 4, gold 8; `poison` = bit mask of the poison tiers running, weak 1, medium 2, strong 4; `resist` = the chance in percent that a poisoned hit does not poison (the amulet's and a resistance potion's, at most 100); `water_blessing` = seconds left of the Blessing of Hapi potion ([plan](plan/solved/water-blessing-potion.md)); `fire_ward` = seconds left of the Dew of Tefnut, `fire_rate` = the player's fire rate in percent, 100 normal, the Sun Disc and the Dew in it ([plan](plan/solved/fire-ward-potion.feature.md)); `xp` = total XP; `riddle` = 1 while the riddle screen is open; `bars` = living monsters showing their health bar; `cutscene` = 1 while a cut-scene plays; `boss` = HP of the boss in play, 0 if none; `minions` = living minions; `attacking` = 1 while a swing or a bow draw is under way; `shots` = the shots left of the ranged weapon in hand, -1 for a melee one ([ranged weaker than melee](plan/solved/ranged-weaker-than-melee.md)); `decor_tier` = the highest decoration tier (`decor.h`: 0 cave .. 3 temple) among the level's props, decals and surfaces; `nearest` = HP of the living monster nearest the player, 0 if none; `nearest_poison` = its poison tiers running, as `poison`; `bleed` = bit mask of the player's bleed tiers running, as `poison`, `nearest_bleed` = the nearest monster's; `nearest_burning` = 1 while it is on fire, `burning` = 1 while the player is ([fire damage](plan/solved/fire-damage.md)); `blind` = ms left of the player's blind (`blind`); `daze` = ms left of their daze (`daze`); `crouched` = 1 while the player crouches (`crouch`); `held` = 1 while a monster holds the player (`grab`); `coffins` = coffins standing on the level; `chests` = treasure chests not opened yet; `journal` = riddles written down in the journal, `journal_solved` = those of them solved, `journal_notes` = field notes written, `journal_inscriptions` = inscriptions read, `journal_tried` = damage types whose effect on a creature is written down, its poison resistance counted as one more, summed over the creatures), or an item count written as type + id (`potion2`, `melee1`); add `.level` for the item level (`melee1.level`). OP: `== != < <= > >=`. |
| `quit` | End the script. The end of the file also ends it. |
| `recording BUILD CLOCK` | The first command of a [recording](#recordings) after `resolution`, instead of `level`: the replay starts where the played session did. Sets the clock to CLOCK ms, copies the files of the folder named as the script (without `.txt`) into the output directory (the saves, keeping their times, the leaderboard, `settings.ini`), takes those settings but the window's size and fullscreen, and lifts the time limit and the death failure. A BUILD other than this build's adds a line to the result: the rules may have changed, the replay may drift. |
| `start SEED` | Seeds the game's random streams now with SEED (64 bits), as the played session did at its start. |
| `input OP` | One input the played session took, run through the same calls (`applyInputOp`): `key C down\|up`, `special C down\|up`, `mouse B down\|up X Y`, `move X Y`, `drag X Y`, `look DX DY`, `pad B down CAPS`, `pad B up`, `stick left\|right X Y CAPS`, `padgone`, `entry`, `size W H` (codes and pixels, `src/level/input/input_op.h`). No result line each. |

A failed `walk` or `expect` is a soft failure: the script continues, but the exit code is 1.
Player death is a failure unless the script contains `expect alive == 0` or is a recording.
The run stops after 10 minutes of game time (a recording: never).

## Recordings

Each played session is recorded ([plan](plan/solved/input-journal.feature.md), Quake 3's journal): Options >
Display > Record sessions (on by default, from the next start), or `bin/game --record` whatever the option says. A
`--no-sound` run (an agent's or a tool's) records only with `--record`, so it never pushes out the player's ones.
`saves/recordings/<date>.txt` is a scenario script; the folder of the same name beside it holds what the session
started from (the save folder's files, the leaderboard, the settings). The newest 10 stay. A bug seen in play: give
the agent the recording's `.txt` and its folder.

```
make test SCENARIO=saves/recordings/2026-11-30_14-03-22.txt   # replays it, blind and fast
SCENARIO_DRAW_ALL=1 bin/game saves/recordings/2026-11-30_14-03-22.txt  # watch it at play speed
```

* It starts at the first update after the assets are loaded, on the menu (or after a `--play` / `--level` setup,
  whose lines it copies in), with a fresh seed (`start`). Every input the game took goes in as an `input` line
  after a `wait` of the ticks between: the replay makes the same calls on the same ticks.
* Every 10 s of play and at the end, `expect` lines of the player's level, position, HP, XP and life: a replay that
  drifts fails at the first check after the drift. The lines go out a tick late, so the last ones (a click on Quit)
  come after the final checks. A crash leaves the recording up to the tick before it.
* Watch one in the game: Extras > Recordings ([plan](plan/solved/recording-playback.feature.md)), 0.5x to 5x (`-` `+`,
  the pad's shoulders), Space pauses, the mouse, the look keys and the right stick look round (the view only), Esc
  stops. It plays in the real main loop with the recorded settings (the window and the sound stay the player's), the
  saves and the leaderboard in a scratch copy (`saves/recordings/.playing/`); its `expect` lines are checked as they
  come, the first that fails shows "The replay drifted at m:ss". A playback ends the session's own recording. In a
  scenario the list is `tests/recordings/` (a short hand-written one), an `input` line during a playback is the
  viewer's: `tests/scenarios/solved/recording-playback.txt`.
* For a regression test, cut the recording down: keep the head, the inputs up to the bug, and write the `expect`
  that fails.
* It replays exactly because the game's clock moves a tick per update in play too, as in a scenario (`GameClock`,
  `Window::run`; a drawn frame adds the real time since the last tick, so the figures still move smoothly). What
  can still make one drift: another build (the first line names it), or state that only the drawing changes and the
  rules read (a scenario draws once per tick, the game as its frame rate wants).

## Death log

Every death of the player appends a line to `saves/deaths.tsv` (plan death-log): date-time, version, character,
difficulty, level, zone, cell (col, row), cause, player level, max HP, play since the last load or save (ms), the
run's death count. It is not a save file. The game writes it in play, `--level` and `--play` runs; a scenario writes
it to its own `tests/out/<name>/deaths.tsv` (as the autosave), never to `saves/`. The cause is the last thing that
took HP (`Player::lastHarm`, `DeathCause`): a monster kind's name (a boss's own), `spikes`, `death trap`, `dart`,
`rock fall`, `rhythm trap`, `sand fall`, `fire jet`, `quicksand`, `poison drip`, `burning floor`, `poison`,
`bleeding`, `fire`, `head bump`. `Player::TakeHit` and `TakeMonsterHit` need a cause argument: a new damage path
names itself (a unit test in `tests/unit/death_log_test.cpp` covers the paths). `tools/deaths.py [FILE] [--since DATE]
[--top N]` prints deaths per level, zone, cause and difficulty, the top cells and the median and longest play since the
last save; its tests (`tools/deaths_test.py`) run in `make check`.

## Output

`tests/out/<script-name>/` (deleted at the start of each run):

- `result.txt`: one line per command with the tick, OK/FAIL and details, then `PASS n/m` or `FAIL n/m`.
- `NNN_<name>.png`: screenshots.

Stdout has the summary and one `FAIL line L: ...` line per failure.

| Exit code | Meaning |
|---|---|
| 0 | All commands passed. |
| 1 | An assert failed, a walk was blocked, the player died, or the time limit was reached. |
| 2 | Parse error, no `level` or `recording` command, or the level could not be loaded. |
| 3 | Crash (signal or exception). |

## Render snapshots

Reference screenshots of every draw path, and a pixel diff that says whether a change to the drawing changed the
picture, and where ([plan](plan/solved/render-snapshots.tooling.md); made for the GL port). Run them after any
change under `src/render/`, `src/graphics/` or `src/ui/`.

```
make snapshots                     # take them into tests/out/snapshots/, then the diff table; fails above the tolerance
make snapshots-ref                 # take them and write them as the references, tests/snapshots/ref/
tools/snapshots.sh tests/scenarios/snapshots/snap_ui.txt   # one scenario, its images only (--ref first: accept them)
SNAP_TOLERANCE=0 make snapshots    # snapdiff's --tolerance (and SNAP_THRESHOLD, --threshold)
bin/snapdiff [--threshold N] [--tolerance PCT] [--diff DIR] REF_DIR OUT_DIR
```

* The scenarios, `tests/scenarios/snapshots/snap_<topic>.txt` (`make test` skips them), each at 640x360: `zones` (a
  campaign level per zone, the zone and level banners, the level gem's three stones), `world` (water, sand and the sand
  fall, quicksand, a poison drip, the sun shaft and mirror beam, a gate and a lever, props and containers, their shadows at Realistic, an
  inscription with the interact prompt), `traps` (wall spikes, a fire vent's jet, ceiling spikes; first, as the rhythm
  traps run on the game clock), `monsters` (models mid-clip, hit blood, a stun's stars, a boss rising with its bar, its
  bolt, the Anubis guard out of the wall), `effects` (toon ink, sprint blur and its toon order, hurt, blind, daze,
  poison and burning, the death screen, the ankh's choice and the epilogue, brightness) and `ui` (the in-game and main
  menus, load, options' six tabs, how to play, credits, Hall of Records, inventory tabs and the amulet turntable, HUD
  states, draft map, journal and its page curl, riddle, Heka screen, the tooltip, status lines over the banner, the
  confirm box). Not covered: the Hall of Records with a run in it (a record's date is the real day).
* `tools/snapshots.sh` runs them through `tools/run_scenarios.sh` (Xvfb, llvmpipe, `--no-sound`) and copies each
  `tests/out/snap_<topic>/NNN_<shot>.png` to `tests/out/snapshots/<topic>-<shot>.png` (shot numbers dropped, so a new
  shot does not rename the others). `bin/snapdiff` then prints, per image, the share of pixels with a channel off by
  more than the threshold (default 8 of 255), the largest channel error, and the path of its diff PNG
  (`tests/out/snapshots/diff/`: the pixels off in red over a dimmed grey copy). An image fails above the tolerance
  (default 0.1 % of its pixels), and so does one missing, new or of another size.
* Two runs of one build give identical images (checked with one and with eight llvmpipe threads): the scenario clock,
  the seeded random streams and the draw of every frame of a screenshot script leave no noise. A diff is a real
  change; never widen the tolerance for noise, find its source (real time, an unseeded random, a frame-rate based
  value) instead.
* A wanted change: `make snapshots-ref` (its table first shows what changed against the old references), look at the
  diff PNGs and the new images, commit `tests/snapshots/ref/` with the change. It packs the PNGs with `optipng` when
  installed (the same pixels, about a third smaller). A change to a level, a test level or a model also moves them.
* A new draw path: a `screenshot` in the scenario of its topic (or a new `snap_<topic>.txt`; no `-` in the name),
  then `tools/snapshots.sh --ref` on that scenario. Keep the set small: one picture per path, not per case. A wait
  added mid-script shifts the game clock of every later shot (a trap's phase, the HUD's pulse, a hover left on): add
  at the end, or retake that scenario's references in the same commit.
