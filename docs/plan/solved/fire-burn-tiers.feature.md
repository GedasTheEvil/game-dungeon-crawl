# Burning in three tiers like poison: a weak coal and a fire trap look different

Status: solved 2026-12-01 (play-tested by the user). Was: implemented 2026-12-01, waiting for the user's play-test. Was: draft 2026-11-30, size M, needs nothing first.

## Idea

Burning (plan fire-damage) has one look whatever its strength. A fire vent's jet and a baboon's coal both show the
same white burning icon (`src/level/ui/status_list.cpp`, tier 0, only the time left), the same flames on the body
(`Fire::body` in `src/game/draw.cpp`, `DungeonView::drawBurning`) and the same light. Both burn for `BURN_MS` (3 s),
so not even the timer tells them apart. `Burning` (`src/level/rules/damage.h`) does keep the strength
(`hundredthsPerSecond`, 20 % of the hit's fire share a second; a stronger fire takes over), but nothing shows it.

Poison is the model (`src/level/rules/poison.h`, `POISON_TIERS`, `POISON_DROPS` in `status_list.cpp`): three
tiers (weak, medium, strong), each with its own drop colour and the tier number on the icon, so the player reads at a
glance how bad it is. Burning gets the same: three fire tiers, each with its own colour, number and flame size.

## Plan

* `enum class BurnTier : std::uint8_t { Weak, Medium, Strong }` and `BURN_TIER_COUNT` next to `Burning` in
  `damage.h`, named like `PoisonTier`. Glossary rows for the tier names (`docs/glossary.md`).
* The tier comes from the burn rate, not from the source: `Burning::Tier()` maps `hundredthsPerSecond` through two
  thresholds (`BURN_TIER_MIN_RATE`, constexpr, one comment that names the sources in each tier). So resistances, water
  (`Vitals::Taken`) and the fire ward lower the tier the way they lower the damage. The rule "a stronger fire takes
  over, a weaker one only restarts the time" stays: one fire at a time, not a timer per tier like poison (on fire is on
  fire, and the strongest flame wins).
* Thresholds: first list every fire source's rate on the player with no resistances (a unit test, below). Then pick
  the thresholds so that:
  * Weak: a baboon's coal, Babi's small volley coals, a fire arrow's burn.
  * Medium: Babi's big coal and the burning floor it leaves (`BLAZE_MIX`), the Anubis fire bolt, Khepri's burning sun.
  * Strong: a fire vent's jet (`FIRE_JET_MIX`, plan fire-jet-trap).
  If the measured rates don't fit this split, keep the order (coal < blaze < jet) and note the actual split in this
  plan.
* Duration by tier: Weak `BURN_MS` (3 s, as now), Medium 4 s, Strong 5 s, unless a source sets its own `burnMs`
  (then it keeps that). `Ignite` picks the longer one, as it does now. This is the only balance change; skip it if it
  makes the fire jet deadly in the level checker or a unit test, and say so.
* Status icon (`status_list.cpp`): `Icon::Burning` gets the tier colour and number, like poison's drops:
  `BURN_FLAMES[BURN_TIER_COUNT]`, pale yellow (weak) → orange → deep red-white (strong), and `tier + 1` as the number
  where poison shows its tier. Same for the monster status icons (plan monster-status-icons): they share the list.
* Flames and light by tier: the player's (`Fire::body` and `PLAYER_BURNING_LIGHT` in `draw.cpp`) and the monsters'
  (`drawBurning`, `BURNING_LIGHT` in `dungeon_render_effects.cpp`). Weak: low, sparse tongues and a dim light; Strong:
  tall, dense flames and a brighter, wider light. Pass the tier (or a 0..1 strength) to `Fire::body` and scale the
  light per tier. No new texture or model.
* Save and load: if `Burning` is saved, the rate is enough (the tier is derived). Old saves: no fire, as now.
* Unit tests (`tests/unit/`, naming the plan): the tier of each source above on the player with no resistances; a fire
  ward or a resistant monster drops the tier; a stronger fire raises the tier and a weaker one keeps it; the duration
  per tier.
* Boss abilities: this changes no monster's ability, so no boss changes.
* `tools/where.py`: add the tiers to the "Damage types ... fire, burning" row in `docs/where-is-x.md`.

## Implemented

* Measured rates on the player, no resistances (hundredths of a HP a second): Khepri's sun 96, baboon coal 336, Babi's
  small coal 420, a 40-damage fire arrow 480, blaze floor 600, Babi's big coal 1260, Anubis bolt 1736, its boss's 3100,
  fire vent jet 9000 and more (unit test `fire_burn_tiers_test.cpp`).
* Split: Weak under 500 (coals, Khepri's sun, a fire arrow up to about 40 damage), Medium 500 to 3999 (blaze, big coal,
  both Anubis bolts; a stronger fire arrow), Strong from 4000 (the jet). The order coal < blaze < jet holds.
* Duration by tier skipped: a Strong jet burning 5 s killed the 2000 HP player of `fire_vent_test.cpp` (the jet is
  already lethal); every tier keeps `BURN_MS`, a source's own `burnMs` as before.

## Play-test

* `bin/game --play tests/play/fire-burn-tiers.txt`: a level with a baboon, a fire vent and a mummy (god mode, so the
  player lives).
* Get hit by a baboon's coal: the burning icon is yellow-orange, shows one pip, small flames on the player, dim light.
* Step into the fire vent's jet: the icon turns deep red with three pips, tall dense flames, a brighter, wider light.
* Hit a monster with a fire arrow, then lure the mummy into the jet: its flames differ in the same way.
