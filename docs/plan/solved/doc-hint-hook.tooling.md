# Doc hints before the first edit of a file kind; done-check runs the play scripts

Status: solved 2026-12-07. Was: draft 2026-12-07, size M, needs nothing first.

## Problem

A transcript review (2026-11-07 to 2026-12-07, 272 threads) found the agents read the routed docs for plan work
(plans.md: 120 of 134 implementing threads), but not the docs for specific file kinds: play scripts 9 of 25 threads
(testing.md), UI 7 of 20 (ui.md), save code 15 of 39 (development.md, Save games), levels 4 of 9 (level-format.md),
models 18 of 27 (modeling.md). Play-tests went wrong for it: skill-knockback's script had `learn` with no `heka` and
`equip mace` with no `give` (both do nothing in `--play`, silently); lesser-anubis-guard first sent a level 1 player
to level 14. Skills were weighed and left out: they load on a description match, the same guess as the pointer in
AGENTS.md.

## Plan

* `tools/hooks/doc_hints.py`, a PreToolUse hook on Edit, Write, MultiEdit, NotebookEdit and Blender code: the first
  change of a play script, scenario, UI file, save code, level or model in a thread is blocked once with the doc to
  read, unless the thread read it already (a tool call naming it). Once per doc and thread (state in
  `tmp/doc-hints/`); subagents count as their own thread. Tests: `tools/hooks/doc_hints_test.py` (make check).
* `plan.py done-check` runs the plan's play scripts as silent scenarios (`tools/run_scenarios.sh`, copies in
  `tmp/playcheck/` with `wait 5s` and `expect alive == 1` added): a failed setup command or an early death fails the
  check. A play script on a level deeper than 5 with no `god`, `xp` or `gear` warns.
