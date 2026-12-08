# Default options: realistic shadows, toon off, hotkeys 1-5

Status: solved 2026-12-08 (play-tested by the user). Was: implemented 2026-12-08, waiting for the user's play-test. Was: draft 2026-12-08, size S, needs nothing first.

## Idea

The user, 2026-12-08: new defaults for a fresh install:

* Shadows: realistic
* Toon: off
* Hotkeys: melee weapon toggle `1`, ranged weapon toggle `2`, heal potion `3`, stamina potion `4`, cure potion
  (antidote) `5`

Checked at drafting: toon is already off (`Settings::toon = false`, `level/files/settings_ini.h`) and `1`-`5` are
already the first keys of `equip_melee`, `equip_ranged`, `quick_heal`, `quick_stamina`, `quick_antidote`
(`Bindings` defaults, `level/input/bindings.cpp`, plan controls-smoothing). So the real change is the shadows:
`ShadowQuality::Basic` to `ShadowQuality::Realistic`.

## Plan

* `Settings::shadows` default `ShadowQuality::Realistic` (`level/files/settings_ini.h`); the `shadows = ...` line and
  its comment in [settings.md](../../settings.md) follow.
* Toon and hotkeys: no change; a unit test pins them with the shadows default (fresh `Settings`: `toon` false,
  `shadows` Realistic; fresh bindings: `1`..`5` first keys of the five actions), so a later edit can't drift them.
* Second keys (`h` for heal, `0` for stamina) stay: the user listed only the first keys. Implementer drops them only
  if the user says so.
* Existing players: `saves/settings.ini` holds every key, so their choice stays; only a fresh install (no file) gets
  realistic shadows. No migration.
* Scenario tests run with the defaults: the scenarios whose screenshots or `SCENARIO_TIMES` assume basic shadows may
  change. Run `make test`; a scenario that needs basic shadows sets it explicitly (check for a scenario command for
  shadows, [testing.md](../../testing.md)). Watch scenario run time (realistic shadow maps cost more,
  [performance-testing.md](../../performance-testing.md)).
* Reference snapshots (render snapshots) taken with basic shadows: refresh the ones that change.

## Play-test

* Move `saves/settings.ini` away, `bin/game --level 1`.
* Esc > Options > Graphics: Shadows "Realistic", toon off; models cast shadows from the nearest lights.
* Controls tab: `1`-`5` on melee, ranged, healing potion, stamina potion, antidote.
* Put `saves/settings.ini` back.
