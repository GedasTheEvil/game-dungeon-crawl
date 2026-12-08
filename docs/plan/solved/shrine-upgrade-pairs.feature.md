# Amulets upgrade like rings, two of a tier into one of the next, one Upgrade button

Status: solved 2026-12-08 (play-tested by the user). Was: implemented 2026-12-08, waiting for the user's play-test. Was: draft 2026-12-08, size M, needs nothing first.

## Idea

From the user: amulets upgrade the same way as rings. At a shrine, two amulets of a type and tier become one of the
next tier (2 lesser armor: 1 minor armor; 2 normal: 1 grand). The ring's "Merge" button is renamed "Upgrade", the
word the other inventory screens use, and upgrading at a shrine asks no confirmation.

Today an amulet upgrade spends spare points (`ItemBag::UpgradePoints`, `amuletWorth` 1/2/4/8: lower tiers pay too,
largest first; plan amulet-upgrades) and a ring merge asks "Merge two ... into a ...?" (`Inventory::AskMerge`).

## Plan

* Amulet upgrade (`ItemBag::CanUpgrade` / `Upgrade`, `src/level/rules/item_bag.cpp`): needs 2 of the same amulet
  kind (type and tier) and a next tier; takes 2, adds 1 of the next tier. If the worn one is among them, the new one is
  worn (as `Upgrade` keeps `worn` today). Lower tiers no longer pay. Still only at a shrine.
* Drop `UpgradePoints` and `amuletWorth` if nothing else needs them (offerXP may use the worth: keep it there if so).
  The amulet details row "Upgrade: n / m points" becomes the ring's look: how many of this kind are held, "n / 2"
  (green at 2), "Top tier" at grand.
* Ring: the shrine button "Merge" reads "Upgrade". Keep the code names (`Merge`, `MergeButton`) or rename them, the
  implementer's choice; the text the player sees says Upgrade everywhere (buttons, tooltips, hints, texts files,
  journal or help pages that mention merging).
* No confirmation box at a shrine for a ring upgrade (drop the `confirm.Ask` in `AskMerge`; the amulet upgrade has
  none today). Offer keeps its confirmation ("It is gone for good").
* No save format change (counts and kinds only). Nothing loses value: the worths are powers of two, so whatever the
  points paid before, pairs pay too, in more steps (1 minor + 2 lesser: the lessers make a minor, the two minors a
  normal). Offering is unchanged.
* The old points rule has tests and a parked scenario (`tests/scenarios/solved/amulet_upgrade.txt`, the
  amulet-upgrades unit tests, `grep -rn UpgradePoints tests src`): rewrite them for pairs, don't delete the cases
  (a worn one, a grand one). Texts that explain points (journal, tooltips, `content/texts/`): pairs now.
* Unit tests: 2 lesser amulets upgrade, 1 lesser + 1 minor does not; the worn one carries over; a grand one does
  not upgrade.

## Play-test

* `bin/game --play tests/play/shrine-upgrade-pairs.txt`: at a shrine with 2 lesser armor amulets (one worn), 1 minor
  might amulet, 2 copper garnet rings.
* I, the armor amulet: "2 / 2", Upgrade: one minor armor amulet, worn, no box.
* The might amulet: "1 / 2", Upgrade disabled.
* The ring: the button reads Upgrade; press it: a silver garnet ring at once, no box.
