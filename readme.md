# Dungeon Crawl

A 2.5D side-scroller set in the tombs of ancient Egypt. You climb, jump, swim and fight down through the twelve
hours of the Duat, the underworld of Ra's night journey: 54 levels in twelve zones, from the tomb entrance to the Hall
of Judgment, almost every zone ending with a boss of its own.

Started as my bachelor's degree work in 2011.

## What makes it different

* **Pick who goes down.** An archeologist, a guard, a hunter or a local guide, each with their own start and a Heka
  skill no one else can learn. A lector priest opens once the campaign is won. Easy, Normal or Hard.
* **A tomb lit by fire.** Torches, braziers and lamps are the only light, and models can cast shadows from the nearest ones.
  Each zone has its own stone, haze and sound. `F1` switches to a comic look with ink outlines.
* **The right weapon for the beast.** Blunt, slash and pierce; every monster shrugs off some and fears others.
* **Not everything is what it seems.** Mimic chests, sleeping bats, crocodiles under the water, mummies that climb
  out of their coffins as you pass.
* **Sphinx riddles, hieroglyphs and a field journal** that fills in only with what you have seen and learnt.
* **Traps, levers, mirrors and sand.** Coloured keys and levers, sunlight beams to aim, quicksand, flooded halls.
* **An ending to choose** behind the last boss, and a Hall of Records for those who get there.

## Play

Build it on Linux ([development.md](docs/development.md)), then run `./Play`. The release zip (`make release`) runs
on any x86-64 Linux with glibc 2.31+ and OpenGL 3.3: unzip, `./Install-check`, `./Play`; `./Install-desktop` adds it
to the app menu. The Windows zip (`make release ARGS=--windows`, cross-built on Linux): unzip, `Play.bat`. Keyboard,
mouse or gamepad.

* The player's manual (characters, controls, monsters, items, skills): [docs/manual/index.html](docs/manual/index.html),
  also in the game under Extras > How to Play for the keys.
* Options and `saves/settings.ini`: [docs/settings.md](docs/settings.md).
* What changed in each version: [docs/release-notes.md](docs/release-notes.md).

## Levels

The campaign, zone by zone: [docs/levels.md](docs/levels.md#campaign-order). Make your own with the level editor:
[tools/editor/readme.md](tools/editor/readme.md); the file format: [docs/level-format.md](docs/level-format.md).
Add your own sphinx riddles: [docs/riddles.md](docs/riddles.md).

## Development

Build, tools, asset formats, save games: [docs/development.md](docs/development.md). Tests: [docs/testing.md](docs/testing.md).
Models: [docs/modeling.md](docs/modeling.md). Terms: [docs/glossary.md](docs/glossary.md). Planned and done work:
[docs/plans.md](docs/plans.md).
