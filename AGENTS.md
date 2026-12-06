## Process
After writing the code, run `make check`: it builds, fixes links to moved plans, lints the plans and tests plan.py, formats, checks the format, runs tidy on
the changed files and the unit tests. Never format by hand: `make format` does it. Every warning `make tidy` prints is
yours (the tree has none): fix it. Code style, false positives: [docs/development.md](docs/development.md#build-and-run).
Where is X: `tools/where.py <term>...` (rows of [docs/where-is-x.md](docs/where-is-x.md); never read it whole).
Waiting for a long command: `tools/job.sh start NAME -- CMD`, then `tools/job.sh wait NAME SECONDS`
([docs/stuck-processes.md](docs/stuck-processes.md), also for a shell that seems to hang); never write an
`until`/`while ... sleep` loop (a hook blocks it). Before you report "nothing running": `tools/job.sh reap`.
Before vs after (a number, a test, a scenario without your change): `tools/baseline.sh 'CMD'` runs CMD on HEAD (`-r REF`
for another commit) in `tmp/baseline`, with no `git stash` and no worktree (the permission check blocks those).

## Glossary
Unsure of a term, or naming a new thing: grep [docs/glossary.md](docs/glossary.md) (one row per term, no need to read it all). Add new terms there.

## Glyphs
Level glyphs (monsters, tiles) are only read by tools and agents. Pick a free one yourself; never ask the user.

## Scenario tests
To check game behaviour or visuals, write a script in `tests/scenarios/` and run `make test SCENARIO=...`. Screenshots and results go to `tests/out/<name>/`. Reference: [docs/testing.md](docs/testing.md).
`bin/game --level N` only for levels 1 to 5 (deeper, a fresh player rarely survives): beyond, write a play script
(`tests/play/`) that sets the stats and gear too.
Any other run of `bin/game` by an agent (smoke checks, `--level`, `--play`) must be silent and bounded, or the user hears
its music: `xvfb-run -a timeout -k 5 N bin/game --no-sound ...`. Put `timeout` inside `xvfb-run` (outside, it kills only
the wrapper and the game lives on), with `-k` (the game ends on SIGTERM only between frames, not while it loads).

## UI screens
Menu, options, credits, inventory, riddle, map, journal and Heka share one look. Canvas, parts, colours, fonts and how to add a menu sub-screen: [docs/ui.md](docs/ui.md).

## Modelling
Models are built procedurally in Blender Python scripts, with Blender 5 only (never the system `blender`). Making one
(Blender path and MCP, steps, tools, format conventions):
[docs/modeling.md](docs/modeling.md). The history of the finished remodel of the original models (read it for a model's notes only):
[docs/remodeling.md](docs/remodeling.md).

## Command whitelist
These commands do not need confirmation to run
* make check
* make tidy
* make tidy-all
* make tidy-push
* make complexity
* make tidy-fix
* make format-check
* make unit
* make unit-serial
* make format
* make clean
* make

## Campaign levels
Every campaign level must pass the level checker with no warnings (`bin/levelcheck content/levels/lvl*`).
When a checker change flags a level, fix the level. Manual placement is no reason to keep a warning.
The level files (`content/levels/`) are the source of truth. They were generated from the seed table
(`tools/level/rebuild.txt`) and then polished by hand: never generate a level again unless asked, that drops what was
added since.

## Boss abilities
When a base monster gets a new ability (jump, ranged attack, swimming, ...), its boss gets one too (the boss whose
`kin` is that monster, `src/level/rules/monster_kinds.cpp`). Make it stronger (farther, harder, faster) where that makes
sense. The same goes for draft plans: a plan that gives a base monster an ability covers its boss too.

## Plans
Writing, refining, reporting on, implementing or solving a plan: read [docs/plans.md](docs/plans.md) first
(lifecycle, model tags and who implements, draft format, plan names in code, play-test commands, moving to "solved/").
When the user leaves an idea for later, save it with `tools/plan.py new <idea-slug> --kind bug|feature|tooling --model
opus|sonet --size S|M|L Title` (`docs/plan/<idea-slug>.<kind>.draft.<model>.md`). Never rename or move a plan by hand:
`tools/plan.py move <slug> ...`. "Draft status": `tools/plan.py status`; "what next": `tools/plan.py next`; a plan by topic (also solved): `tools/plan.py find <term>...`; "what do I
play-test": `tools/plan.py playtest`; the user's play-test reply: `tools/plan.py verdict`. Then read only the drafts you
weigh.
New draft plans can arrive (and get committed) at any time, also in parallel with other work. They are not blocking:
ignore them, don't stop or change the current task because of them, and don't include them in your own commits.

## Git
In this project, commit your changes yourself when a task is done, without asking. Parallel tasks may run in a git
worktree on a short-lived task branch, without asking. Branches, finishing a worktree task (rebase, merge, cleanup):
read [docs/version-control.md](docs/version-control.md) first.
Opus and Fable models push `master` to `origin` without asking, from the main folder only: after a commit there, or after merging
a worktree task into it, after `make tidy-push` passes. Never push from inside a worktree, never push task branches, never force-push. Other models
still ask before pushing.
This overrides the global "no git actions" and "no worktrees" rules for these steps only.
Still ask before other git actions (rewriting `master` history, config, other branches).

## Version
`.version` is `PROUD.DEFAULT.SHAME` ([development.md](docs/development.md#build-and-run)), with a `-dev` suffix
while any plan is implemented and not yet solved (waiting for the user's play-test). The number goes up when a plan
is implemented (`move ... implemented`, which adds `-dev`), counted from the last version without `-dev`: a bug
SHAME +1, a feature DEFAULT +1 and SHAME 0, once per cycle (1.10.0 + bug: 1.10.1-dev; + feature: 1.11.0-dev; + more
features or bugs: still 1.11.0-dev); tooling: none. Solving (`solve` / `verdict`) changes no number; the solve of the
last waiting plan drops `-dev` (1.11.0). A rejected play-test keeps the version.
Never edit `.version` by hand; `plan.py lint` (make check) fails when `-dev` does not match the plans. PROUD is the
user's alone: never change it.
A version without `-dev` that changed gets a git tag named as it (`git tag -a 1.4.2 -m 1.4.2`, no `v`; `solve`
prints the command) on the `master` commit that carries it (for a worktree task: after the merge), pushed with
`master` (`git push origin master 1.4.2`). No tags for `-dev` versions.
Its section in [docs/release-notes.md](docs/release-notes.md) comes with it, written by `plan.py`: never edit that file by hand.

## Old save games
Players keep their saves: a save made by any release from 1.6.1 on must load in every later one
([old-saves-load](docs/plan/solved/old-saves-load.bug.md)). New saved data gets a new tag and a default for old saves;
a format change raises the save version and adds a fixture. How: [development.md](docs/development.md#save-games).
A draft or a change that touches the save format says how old saves load.
