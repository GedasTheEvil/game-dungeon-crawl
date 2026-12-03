# Lector priest cannot speak the name at a name gate

Status: solved 2026-12-03 (play-tested by the user). Was: implemented 2026-12-02, waiting for the user's play-test. Was: draft 2026-12-02, size S, needs nothing first.

From the user's play-test: the lector priest has Words of Thoth and the royal name in his journal (the name
cartouche's inscription page), yet the name gate does not let him enter the name. Session recording: likely
`saves/recordings/2026-12-02_20-32-35.txt` or `2026-12-02_20-26-50.txt` (version 1.16.0-13); replay it first and cut
it down for the regression test ([plans.md](../../plans.md#play-test)).

## Repro

1. Start as the lector priest ([lector-priest](lector-priest.feature.md)).
2. Read a name cartouche (the page lands in the journal's Inscriptions).
3. Use its name gate.

## Expected

The name scroll (`Riddle::AskName`) opens; the right name opens the way, as for the archeologist.

## Actual

The gate stays shut with the character's gate line (`characterGateLine`), no scroll.

Cause: `Dungeon::useGate` (`src/sim/dungeon/dungeon_interact.cpp`, `GateTeleport` case) lets a character speak a name
only when it keeps `JournalPart::Riddles` (`isNameGate(here) && !KeepsJournal(JournalPart::Riddles)`). The priest's
row (`src/level/rules/characters.cpp`) keeps Inscriptions and Expedition, not Riddles. The comment in
`characters.h` ("Riddles: the royal names, so the name gates") ties the name gates to the Riddles section, but the
names come from read inscriptions, which the priest keeps.

## Fix

* Gate the name gates on what the name needs: reading the cartouche, i.e. `KeepsJournal(JournalPart::Inscriptions)`
  (or Riddles, to keep the archeologist unchanged if any character keeps one without the other). Check every row in
  `characters.cpp` so no character loses the gate it has today; implementer's choice if a skill (Words of Thoth) is
  the better test.
* Update the `characters.h` comment (Inscriptions / Riddles lines) and the gate line text in
  `content/texts/characters.txt` if it now says the wrong thing for anyone.
* `Riddle::AskName` itself does not need the Riddles section; check the scroll draws for the priest (no Riddles
  journal screen) and the Seshat page path in `useGate` still works.

## Fixed when

* A test that names the plan fails before the fix and passes after it: a lector priest at a name gate gets
  `AskName` (unit test on `useGate`, or a scenario from the cut recording).
* Characters without the inscriptions still get their gate line.

## Play-test

Run `bin/game --play tests/play/priest-name-gate.txt` (the lector priest on the name gate test level).
* Walk to the cartouche and read it (interact): the page lands in the journal's Inscriptions.
* Walk to the name gate and interact: the name scroll opens (not a gate line); the right name opens the way.
* Start as the guard, hunter or guide: the gate still says their own line, no scroll.
