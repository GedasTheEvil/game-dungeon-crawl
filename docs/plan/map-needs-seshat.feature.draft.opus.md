# Draft map only with Wisdom of Seshat, the archeologist starts with it

Status: draft 2026-12-02, size M, needs nothing first.

## Idea

The user (2026-12-02): the draft map is no longer automatic. It works only after learning Wisdom of Seshat (the
"secrets skill", underwhelming today: a riddle hint, the royal name, sealed rooms within 3 cells). Seshat becomes the
archeologist's starting skill instead of Words of Thoth. The archeologist can still learn Words of Thoth, but pays
heka for it like any skill.

## Plan

* Archeologist's starting skills (`ARCHEOLOGIST_SKILLS`, `src/level/rules/characters.cpp`): `WisdomOfSeshat` instead
  of `Hieroglyphs`. Both stay in `ARCHEOLOGIST_UNIQUE` (Thoth learnable for heka, its usual cost on the Heka screen).
  The lector priest keeps Thoth at start (unchanged).
* Map gate: without Seshat, [M], the map tab (`ui/screen_tabs.cpp`) and the pad button do not open the draft map.
  The tab shows greyed out (as a barred Heka card does), a short line on it or a toast "No map: learn Wisdom of
  Seshat" (implementer's choice, one look with the other screens, docs/ui.md). The tab cycling skips it.
* Exploration is still recorded without the skill (the seen cells, `ui/map/map_view.cpp` data): learning Seshat
  mid-level shows what was walked so far. Simplest and feels like a reward; no extra save data.
* Seshat's card text (`SKILLS`, `src/level/rules/skills.cpp`, "Hints, names, sealed rooms"): name the map first,
  e.g. "The draft map, hints, names, sealed rooms". Glossary rows (Wisdom of Seshat, Archeologist, unique skill,
  draft map) and the map's header comment (`map_view.h` "The archaeologist's draft map") follow.
* Everything that assumed the archeologist reads from the start: grep `Hieroglyphs` / `Reads` in characters,
  journal (inscriptions copied), the new game's prologue (`GameState::NewGame`), field notes, the tutorial texts in
  `content/texts/`, unit tests (`character_select`, `unique_skills`, `lector_priest`), scenarios and play scripts that
  start as the archeologist and read an inscription (give them `learn hieroglyphs` or fix the expectation).
* Level checker / campaign: confirm nothing on the exit path needs reading (Thoth). If something does (a riddle that
  needs the translated text, a name gate), report it; don't change levels without asking.
* Old saves: no migration (AGENTS.md: no real players). A save with Thoth learnt keeps it.

Open points (implementer's choice unless the user says otherwise):

* Seshat is the archeologist's unique skill: the guard, hunter, guide and lector priest then never get a map.
  Intended? Alternative: drop Seshat from `ARCHEOLOGIST_UNIQUE` so anyone can buy it (the hint and royal-name parts
  then need the journal, which only the archeologist keeps: the others get the map and sealed rooms only).
* Thoth's heka cost: the current cost, or cheaper since it was a free start before.

## Play-test

* `bin/game --level 1`, new archeologist: the Heka screen shows Wisdom of Seshat learnt, Words of Thoth learnable.
  [M] opens the map; inscriptions are not translated until Thoth is learnt (spend heka, read one).
* A guard (no Seshat): [M] and the map tab do nothing, the tab greyed with its hint.
