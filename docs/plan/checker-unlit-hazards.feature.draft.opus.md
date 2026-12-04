# Level checker: a lethal hazard must be readable (lit or glinting)

Status: draft 2026-12-03, size L, needs nothing first. On hold: no evidence of unseen-trap deaths (player light ~2.4 tiles, death traps sit in pits); revisit from 2026-12-11 with a week of tools/deaths.py data: trap deaths by cause and top cells.

## Idea

From the [side-scroller research](../research/side-scroller-comparison.md#8-readable-dangers-in-a-dark-25d-view):
Mark of the Ninja had to move its lights after playtests because players could not read the dark; Tezuka warns that
level makers know every trap and underestimate a death the player could not see coming. Our tombs are lit only by
fire, and the player sits at the screen centre. A spike pit or dart slab in an unlit stretch can be invisible until it
hurts. One checker rule covers all 54 levels at once, and AGENTS.md says every campaign level must pass the checker.

## Plan

* **The rule (a warning in `bin/levelcheck`, `level/check/level_check_dressing.cpp` or a new file):** every lethal or
  heavy hazard cell on a reachable path — a death trap, a spike pit, a rock fall, a dart slab's line, a rhythm trap, a
  quicksand cell — must be readable: within LIGHT_READ_CELLS of a light (a wall torch, brazier, lamp; the same light
  model as `Dungeon::Lit`, `sim/dungeon/dungeon_decor.cpp`, shared rather than copied: the checker cannot reach `sim/`,
  so move the pure part to `level/`), or of a kind that shows itself (a glint, grit, a sound: list them).
* **First run:** count the warnings on the campaign before fixing anything. If there are many, decide (implementer's
  choice, write it down here):
  * fix the levels (place torches or braziers; AGENTS.md: manual placement is no reason to keep a warning), or
  * make the hazards self-lit instead: a faint glint on spike tips and a dart slab's mouth near the player (render
    only, `graphics/trap.*`), and then the rule only checks the kinds that have no glint.
* `docs/levels.md`: the rule in the checker's list. Glossary: "readable hazard" if a new term is needed.
* Unit test for the rule on a small level (lit and unlit spike pit).

## Play-test

* `bin/game --level 3` and another dark level the warnings pointed to: every spike pit and dart slab is visible from a
  few steps away, without changing the brightness.
