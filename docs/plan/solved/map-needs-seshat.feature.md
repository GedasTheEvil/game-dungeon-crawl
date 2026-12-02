# Draft map only with Wisdom of Seshat, the archeologist starts with it

Status: solved 2026-12-02 (play-tested by the user). Was: implemented 2026-12-02, waiting for the user's play-test. Was: draft 2026-12-02, size M, needs nothing first.

## Idea

The user (2026-12-02): the draft map is no longer automatic. It works only after learning Wisdom of Seshat (the
"secrets skill", underwhelming today: a riddle hint, the royal name, sealed rooms within 3 cells). Seshat becomes the
archeologist's starting skill instead of Words of Thoth. The archeologist can still learn Words of Thoth, but pays
heka for it like any skill.

The user (2026-12-02, refine): Seshat is no longer the archeologist's own: every character can learn it. New part of
it: a sphinx riddle that repeats one met before (as in the journal) comes with its answer pre-filled.
The user (2026-12-02): pre-fill only a riddle answered before (not one met and walked away from). Words of Thoth costs
the usual one heka.

## Plan

* Archeologist's starting skills (`ARCHEOLOGIST_SKILLS`, `src/level/rules/characters.cpp`): `WisdomOfSeshat` instead
  of `Hieroglyphs`. Thoth stays in `ARCHEOLOGIST_UNIQUE` (learnable for one heka, like any skill);
  `WisdomOfSeshat` leaves it: every character can learn Seshat. The lector priest keeps Thoth at start (unchanged).
* Seshat for the others: the map, the sealed rooms, the hint at once and the pre-filled answer work for every
  character. The royal name at a name gate's scroll: check that it works without the journal (only the archeologist
  keeps the riddle and name pages, `CharacterDef::Keeps`); the scroll can tell the name aloud (a toast / the margin
  note in `Riddle::AskName`) when the journal page is not kept. Fix `unique_skills_test` and the glossary rows
  (unique skill, Archeologist, Wisdom of Seshat).
* Pre-filled answer (`Riddle::Ask`, `ui/riddle.cpp`): with Seshat, a riddle answered before and dealt again (the fallback deck reshuffles
  every riddle once the zone deck is spent; same question as one in `world.journal.Riddles()`, or any record of riddles
  met) opens with its answer already typed in the answer box (`answer`, the first of `answers`); the player only
  confirms. The repeat must be found for every character, also one whose journal doesn't show the riddles: if
  `Journal::MeetRiddle` stores only for a keeper, keep the met questions where every character has them. Without
  Seshat, nothing changes. Only a riddle solved before counts: one met and left unsolved opens empty (the hint
  still shows at once). A unit test: a solved repeat with Seshat is pre-filled, without Seshat empty, an unsolved
  repeat empty, a first meeting empty.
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

## Play-test

* `bin/game --level 1`, new archeologist: the Heka screen shows Wisdom of Seshat learnt, Words of Thoth learnable.
  [M] opens the map; inscriptions are not translated until Thoth is learnt (spend heka, read one).
* A guard (no Seshat): [M] and the map tab do nothing, the tab greyed with its hint. Learn Wisdom of Seshat on the
  Heka screen: the map opens with the cells walked so far.
* `bin/game --play tests/play/map-needs-seshat.txt` (the guard, 5 heka): [M] does nothing, the tab greyed; learn
  Seshat on [K], [M] opens. Gate 1: Esc. Gate 2: the box is empty, answer "man". Gate 3: "man" is already typed in.

## Done

* Archeologist starts with Wisdom of Seshat (granted); Words of Thoth unique to her and the lector priest, one heka.
  Seshat learnable by every character.
* Royal name: name gates stay shut for every character without the riddles page (`characterGateLine`, plan
  character-select), so Seshat's name in the margin only matters for the archeologist; the margin note itself does not
  read the journal. Nothing changed there.
* Pre-fill: `seshatAnswer` (journal.h); every character's journal records the riddles met (`Keeps` only hides pages),
  so no new save data. Unit test `tests/unit/map_needs_seshat_test.cpp`, scenario `tests/scenarios/solved/map_needs_seshat.txt`
  (new expect fields `map_screen`, `answer`).
* Map gate: [M] and the pad's map button say "No map: learn Wisdom of Seshat" in the status line; the tab is a
  `Disabled` tile with that tooltip, a click does nothing. There is no tab cycling to skip.
* Campaign: the level checker does not model Thoth; nothing on an exit path needs reading.
