# Blessed tier, a fifth ring and amulet step only Crafting makes

Status: draft 2026-12-08, size M, needs [skill-crafting](skill-crafting.feature.draft.opus.md) first.

## Idea

From the user: Grand amulets and Sky-Iron rings can be found in the levels, so Crafting's unlock of tier 4 is
weak. Add a fifth step above them that is never found anywhere: only a Crafting upgrade makes it. The ring keeps its
Sky-Iron metal and the step is a word in front: "Blessed Sky-Iron Garnet Ring", "Blessed Jackal Tooth" (amulet of
Strength).

## Plan

* Item kinds: a Blessed amulet of every type (`AmuletTier::Blessed` after Grand, `AMULET_TIER_COUNT` 5) and a
  Blessed ring of every gem (after Sky-Iron: a `RingMetal::Blessed` step whose band is the Sky-Iron one, or a flag on
  the Sky-Iron ring; the implementer's choice, the one that keeps `nextTier` / `nextMetal` and the tables simple). New
  stable item file ids (plan save-items-by-file-id), appended: old saves load unchanged.
* How it is made: 2 of tier 4 at a shrine, or 3 away from one (the skill-crafting rules), only with Crafting. The
  Crafting 10% two-step jump at a shrine can reach it from tier 3. Decided with the user: no shrine-only rule, the
  same 2 / 3 as every other ring and amulet step (skill-crafting: the third copy pays for the blessing from afar).
* Never found: the level checker rejects a Blessed item in a level (as it rejects the test weapons, plan
  test-weapons); loot and drop tables never roll it; the editor does not offer it. Scenarios and play scripts may
  `give` it.
* Bonuses: one step above tier 4, in the tuning tables (`AMULETS` bonus rows, `RingEffect` arrays and the Sky-Iron
  specials). Amulets: about +50% of Grand's (Strength 6 to 9, Health 30% to 45%; the implementer tunes per type).
  Rings: the Sky-Iron effect stronger by a similar step; check every cap (`JASPER_CAP`, `CRYSTAL_CAP`,
  `AMETHYST_CAP`): a Blessed ring that only hits the cap adds nothing, raise the cap for it or give it another edge.
* Names and texts: "Blessed " before the tier-4 name (amulet tier words: lesser, minor, "", grand, blessed); lore:
  one shared line for the blessed step (like the Sky-Iron rings share `ring_sky_iron`). Glossary row for "Blessed
  tier".
* Look: the tier-4 model and texture with a soft gold glow or shimmer, in the inventory and when worn on the HUD; no
  new Blender model.
* Offer XP: a step above tier 4 in `offerXP`.
* Save: new item ids only, no format change. Old saves have no Blessed items.
* Unit tests: Blessed made only with Crafting (2 at a shrine, 3 away), the checker rejecting one in a level,
  the bonus above Grand / Sky-Iron, the names.

## Play-test

* `bin/game --play tests/play/blessed-tier.txt`: Crafting learnt, at a shrine, 2 grand Strength amulets, 2 Sky-Iron
  garnet rings.
* I, the amulet: Upgrade: "Blessed Jackal Tooth", Might higher than Grand's, the gold shimmer on the icon.
* The ring: Upgrade: "Blessed Sky-Iron Garnet Ring", its effect text stronger.
* Away from the shrine with 3 grand amulets: Upgrade asks about the third one; yes: a Blessed amulet, 0 grand left.
