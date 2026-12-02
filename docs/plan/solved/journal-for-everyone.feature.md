# Journal of found pages for every character

Status: solved 2026-12-02 (play-tested by the user). Was: implemented 2026-12-02, waiting for the user's play-test. Was: draft 2026-12-02, size M, needs nothing first.

## Idea

Today only the archeologist and the lector priest have a journal
([character-select](character-select.feature.md), [lector-priest](lector-priest.feature.md)). The guard, the
hunter and the guide get no journal at all: the journal key and tab are greyed out ("Archeologist and Lector priest
only"), torn expedition pages are picked up but go nowhere, and inscriptions are only looked at.
A torn page picked up off the floor needs no scholar: every character keeps the Expedition pages. Inscriptions
stay with the archeologist and the lector priest; the others still only look at them. The archeologist's own
writing stays his: the diary, the creatures, the riddles, the field notes and the log.

## Plan

* `CharacterDef::journal` (`src/level/rules/characters.cpp`): the guard, hunter and guide get
  `journalBit(JournalPart::Expedition)` only. The lector gets Expedition | Inscriptions. The archeologist keeps
  `JOURNAL_ALL`.
  Nothing else in the rules asks which character it is; `Keeps(part)` already gates each section.
* With every row keeping a part, `HasJournal()` is always true:
  * Drop the greyed-out journal key, tab and menu entry (`input.cpp`, `screen_tabs.cpp`, `menu.cpp`).
  * Drop `journalOwners()` and its tooltip, and the tests for them.
  * Keep `HasJournal()` only if a test still needs it.
* Inscriptions: unchanged. The guard, hunter and guide still get `Interaction::Look` (`dungeon_interact.cpp:200`,
  Inscriptions is not in their set). Nothing goes into their journal, so they get no copies and no boons. Name gates
  stay shut for everyone but the archeologist.
* Expedition pages: the "(journal)" status line now shows for everyone (`dungeon_mechanisms.cpp:64`).
* The new marks and messages: `anyNewKept` already follows `Keeps`, so nothing changes there.
* The journal view (`journal_view.cpp`, `Kept()`): only the kept sections, as the lector's journal does today.
  It opens on the first kept section.
* No diary: the epilogue and the intro stay the archeologist's (`win_entry.cpp:65`, `game_state.cpp:203`).
* Character select (`content/texts/characters.txt`): the guard, hunter and guide lines say they keep the torn
  pages they find. The archeologist's line says the journal is his in full.
* Tests:
  * `character_select_test`, `lector_priest_test`: each character keeps exactly its set.
  * A guard finds a page: it shows in his journal. He only looks at an inscription: nothing goes into the journal.
* A scenario: a guard looks at an inscription, picks up a page, then opens the journal (screenshot: Expedition only).
* Docs: the glossary rows "journal", "starting bonus" and "Archeologist"; the manual's characters section.

## Play-test

* `bin/game --play tests/play/journal-for-everyone.txt` (the guard), or New Game as the guard: the journal key, tab and
  menu entry open a journal with the Expedition section only.
* An inscription is only looked at, as before. Pick up a torn page: it shows under Expedition.
* The archeologist's journal is unchanged; the lector's now has Expedition too.
