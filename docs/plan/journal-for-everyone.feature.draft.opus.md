# Journal of found pages for every character

Status: draft 2026-12-02, size M, needs nothing first.

## Idea

Today only the archeologist and the lector priest have a journal
([character-select](solved/character-select.feature.md), [lector-priest](lector-priest.feature.md)). The guard, the
hunter and the guide get no journal at all: the journal key and tab are greyed out ("Archeologist and Lector priest
only"), torn expedition pages are picked up but go nowhere, and inscriptions are only looked at.
What a character finds or copies off a wall needs no scholar. Every character keeps the found parts:
the Expedition pages and the Inscriptions. The archeologist's own writing stays his: the diary, the creatures, the
riddles, the field notes and the log.

## Plan

* `CharacterDef::journal` (`src/level/rules/characters.cpp`): a `JOURNAL_FOUND` set (Expedition | Inscriptions) in
  every row. The lector already has Inscriptions; he gets Expedition too. The archeologist keeps `JOURNAL_ALL`.
  Nothing else in the rules asks which character it is; `Keeps(part)` already gates each section.
* With every row keeping a part, `HasJournal()` is always true:
  * Drop the greyed-out journal key, tab and menu entry (`input.cpp`, `screen_tabs.cpp`, `menu.cpp`).
  * Drop `journalOwners()` and its tooltip, and the tests for them.
  * Keep `HasJournal()` only if a test still needs it.
* Inscriptions for a character without Words of Thoth (guard, hunter, guide): `Interaction::Copy`
  (`dungeon_interact.cpp:200`, the `KeepsJournal` check now passes). The glyphs go in untranslated, with no boon,
  as for an archeologist who has not learnt the skill yet. Their Words of Thoth stays the archeologist's and the
  lector's, so the copies stay untranslated for that run. Worn inscriptions (no page) stay `Read`.
* Name cartouches: copied like any inscription. Name gates stay shut for everyone but the archeologist
  (`dungeon_interact.cpp:449` checks Riddles, which stays his).
* Expedition pages: the "(journal)" status line now shows for everyone (`dungeon_mechanisms.cpp:64`).
* The new marks and messages: `anyNewKept` already follows `Keeps`, so nothing changes there.
* The journal view (`journal_view.cpp`, `Kept()`): only the kept sections, as the lector's journal does today.
  It opens on the first kept section.
* No diary: the epilogue and the intro stay the archeologist's (`win_entry.cpp:65`, `game_state.cpp:203`).
* Character select (`content/texts/characters.txt`): the guard, hunter and guide lines say they keep the pages
  they find. The archeologist's line says the journal is his in full.
* Tests:
  * `character_select_test`, `lector_priest_test`: each character keeps exactly its set.
  * A guard copies an inscription (untranslated, no boon) and finds a page; both show in his journal.
* A scenario: a guard reads an inscription, picks up a page, then opens the journal (screenshot).
* Docs: the glossary rows "journal", "starting bonus" and "Archeologist"; the manual's characters section.

## Play-test

* New Game as the guard: the journal key opens a journal with Inscriptions and Expedition only.
* Read an inscription: it is copied, glyphs only, no gift. Pick up a torn page: it shows under Expedition.
* The archeologist's journal is unchanged; the lector's now has Expedition too.
