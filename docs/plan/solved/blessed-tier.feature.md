# Blessed tier, a fifth ring and amulet step only Crafting makes

Status: solved 2026-12-08 (play-tested by the user). Was: implemented 2026-12-08, waiting for the user's play-test. Was: draft 2026-12-08, size M, needs [skill-crafting](../skill-crafting.feature.md) first.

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

## Implementation notes

* Kinds (`items.h`): an `XxxBlessed` after every `XxxGrand` and `XxxSkyIron`; `AmuletTier::Blessed` and
  `RingMetal::Blessed` (the ring's band is the Sky-Iron texture), so `nextTier` / `nextMetal` / `upgradeStep` need no
  special case. `isBlessed`, `isLevelItem`. File ids appended (`BLESSED_AMULET_FILE_ID` 62..77,
  `BLESSED_RING_FILE_ID` 24..29): old saves and levels read the same items; no save format change.
* Made: the skill-crafting rules as they are (`needsCrafting` past the third step): 2 at a shrine, 3 away, the
  shrine's jump from tier 3. Never found: loot only rolls up to Grand / Gold (unchanged), the checker errors "a
  Blessed item, only Crafting makes it (...)", the editor's palette and readme skip it (`isLevelItem`).
* Bonuses: amulets about Grand x 1.5 (Strength 9, ...); the trap ward is already 100% immune, its blessed adds a 30%
  fire guard (`BLESSED_TRAP_FIRE_GUARD`). Rings: Lapis 90, Feldspar 100, Jasper 25, Crystal 50, Amethyst 150; the
  garnet heals 1% every 1.5 s. Caps: a worn blessed ring of the gem raises them (Jasper 25 -> 35, Crystal 50 -> 75,
  Amethyst 200 -> 250); without one they stay as before, so two Sky-Iron rings did not change.
* Offer XP: amulet worth 16 points (1600 XP), ring 2400.
* Look: a gold shimmer on the inventory slot, a gold glow under the detail model, the HUD mark "V" with a pulsing
  gold ring / diamond (`blessedShimmer`). Name "Blessed " + the amulet's noun (the tier word replaced): "Blessed Jackal
  Tooth"; "Blessed Sky-Iron Garnet Ring"; shared lore `item.blessed`.
* Tests: `tests/unit/blessed_tier_test.cpp`, `tests/scenarios/solved/blessed_tier.txt`; play `tests/play/blessed-tier.txt`.
