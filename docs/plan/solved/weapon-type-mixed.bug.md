# Inventory weapon damage type overflows the detail panel

Status: solved 2026-12-02 (play-tested by the user). Was: implemented 2026-12-02, waiting for the user's play-test. Was: draft 2026-12-02, size S, needs nothing first.

Screenshot: [sceptre-overflow.png](../screenshots/sceptre-overflow.png).

## Repro

1. Play the Lector-priest (starts with the Was-Sceptre: smash 40%, stab 20%, fire 40%).
2. Open the inventory, select the Was-Sceptre.

## Expected

The Type row fits inside the detail panel (`DETAIL_PANEL`, `src/level/ui/inventory_layout.h`). A weapon whose mix
does not fit shows `Type  mixed`; hovering the row shows a tooltip with the percentages, main type first
(`smash 40%, fire 40%, stab 20%` or one type per line).

## Actual

`Inventory::DrawWeaponDetails` (`src/ui/inventory.cpp`, the `typeY` block) writes the main type, then every minor type
in small text one after another: `smash 40%  stab 20%  fire 4…` runs past the panel's right edge and the page.

## Fix

* Measure the full line (main in `body`, minors in `small`, the 1.5 gaps). If it ends past the panel's inner right
  edge, draw `mixed` (INK) instead. A one- or two-type mix that fits keeps today's line.
* Add a `Target` for the Type row (like `Target::Guard`, `src/ui/inventory.h`) with its rect, hit-tested where the
  other targets are; when hovered and the mix has more than one type, `tooltip(rect, text)` lists every type with its
  percentage (also for a mix that fits: same rule, fewer surprises).
* Keep the width test a pure function (e.g. `typeRowFits(mix, widths...)` or a helper returning the label) so a unit
  test can cover it without a renderer.
* Side note from the same screenshot: the Shrines row's `next 10 dmg` also touches the right edge. Check it with the
  same measure; shorten or move it if it overflows.

## Fixed when

* A test that names the plan fails before the fix and passes after it: the Was-Sceptre mix gives `mixed`, a
  single-type weapon (and a two-type one that fits) gives the old text.
* Scenario screenshot (`tests/scenarios/`) of the Was-Sceptre details: nothing past the panel; the hover tooltip shows
  the three percentages.

## Play-test

* `bin/game --play tests/play/weapon-type-mixed.txt` (Lector-priest, Was-Sceptre in the bag), open the inventory.
* Select the Was-Sceptre: Type says `mixed`, inside the page.
* Hover Type: tooltip lists smash 40%, fire 40%, stab 20%.
* Select a plain weapon (e.g. a khopesh): Type row unchanged.
* Select a Shrines-row weapon (the Was-Sceptre): `next 10` stays inside the page.
