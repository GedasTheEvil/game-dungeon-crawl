# Boss fairness audit: safe spots, off-screen hits, run-up length

Status: draft 2026-12-03, size M, needs nothing first.

## Idea

From the [side-scroller research](../research/side-scroller-comparison.md#6-difficulty-spikes-especially-bosses):
boss spikes were the top complaint in Lost Crown, Salt and Sanctuary, Spelunky 2 and Silksong (patched within weeks).
Salt and Sanctuary's arenas held the player in but let the boss fly off-screen and hit from there; Spelunky 2's Olmec
had a safe spot on a ladder that made the fight dull. With two players we cannot see a spike in the numbers, so audit
each boss by hand.

## Plan

For each zone boss (Khepri, Bat of Shezmu, Mother of Webs, High Priest, scorpion queen, Apep, Sobek, Seth, Rerek, and
the act IV bosses up to Anubis; `src/level/rules/monster_kinds.cpp`, the boss rooms in `content/levels/`):

* **Off-screen hits:** can the boss or its minions hit the player from outside the view (a ranged shot, a summon from
  a wall, a flyer above the top of the screen)? A scenario with screenshots at the moments the player takes damage.
* **Safe spots:** a ladder, a ledge, a crawl space or a cell where the player can hit (a bow, a sling) and the boss
  cannot reach. Each one found: fix (the boss gets a way to reach it, or the room changes) or keep on purpose and say so.
* **Run-up:** cells and seconds from the autosave before the fight to the boss (ties in with
  [autosave-boss-and-gates](autosave-boss-and-gates.feature.draft.opus.md); without it, from the level start).
* **Spike vs. neighbours:** with `bin/balance` (or `tools/balance/`), the fight's expected damage taken against the
  player's expected level and gear at that zone, next to the bosses before and after. A boss far above its neighbours
  gets tuned.
* **Death log:** if [death-log](death-log.tooling.draft.sonet.md) exists, use its per-boss deaths.
* Output: a table per boss in this plan (findings, fix or keep), then fix the small things here; a big fix gets its own
  draft. Boss abilities stay paired with their kin (AGENTS.md).

## Play-test

* For each boss changed: the `--play` script that starts in front of its room (`tests/play/boss-fairness-audit-<boss>.txt`)
  and what changed in it.
