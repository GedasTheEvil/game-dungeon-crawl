# Release notes: docs/release-notes.md, one section per tagged version, written by plan.py

Status: solved 2026-11-30. Was: draft 2026-11-30, size M, needs nothing first.

## Problem

Versions get git tags (`1.0.0` ... `1.8.0`), but nothing readable says what a version brought. The solved plans hold
that knowledge; `tools/plan.py solve` / `verdict` already do every version bump and print the tag command, so they
know when a release happens.

## Plan

* `docs/release-notes.md`: append only, one section per non-dev version, oldest first, new sections at the end.
  Never edited by hand once written (agents and the user alike): `plan.py` writes it.
* When to write: in `sync_version` (`tools/plan.py`, used by `solve` and `verdict`), at the step that yields a version
  without `-dev` that differs from the old one, i.e. exactly where `solve` prints the `git tag` command today. The
  section then lands in the same commit the tag goes on. Not at push time (pushing is no tool step).
* What a section lists: every plan moved into `docs/plan/solved/` since the last tag, not just the plans of this
  solve. A `-dev` stretch can bump the number several times without a tag; the tagged version collects all of them.
  Stateless: `git diff --name-status --diff-filter=AR <last-tag> -- docs/plan/solved` plus the plans this very
  `solve` moves (not committed yet). No "Unreleased" bookkeeping in the file.
* Section format:

  ```
  ## 1.9.0 (2026-11-30)

  Features:
  * Title of the plan, linked to plan/solved/slug.feature.md

  Bugs:
  * Title, linked to plan/solved/slug.bug.md
  ```

  Title: the plan's `# ` heading. Old plans without a kind count as features. Tooling plans are left out (no
  player-visible change); a version that only has tooling cannot happen (tooling does not bump). An empty group is
  left out.
* Links: `plan.py links` should check links in `release-notes.md` like other docs (a solved plan does not move again,
  but a `move ... wont-do` out of solved/ would break one).
* Lint (`plan.py lint`, so `make check`): every git tag of the `X.Y.Z` form from `1.0.0` on has a section, in tag
  order, and when `.version` has no `-dev` its version has the last section (the tag may not exist yet: solve writes
  the notes before the commit). A section for a version with no tag and not equal to `.version` is an error too.
* Tests in `tools/plan_test.py`: section written on the `-dev` drop, collected across several bumps, nothing written
  while `-dev` stays, tooling left out, lint cases above.
* Release zip: `tools/release.sh` copies it into the zip root as `release-notes.md` (next to `.version`, line ~95).
  The links to plans then point nowhere inside the zip: either strip them in the copy (title text only, e.g. a `sed`
  turning `[Title](../...)` into `Title`) or have `plan.py` print a link-free copy; the implementer picks. Check it with
  the release test, if one covers the zip content.
* Docs: a line in docs/plans.md (Solved / version part) and in AGENTS.md "Version" (the release notes come with the
  tag, written by `plan.py`, never by hand); a glossary row for "release notes".

## This plan's own version

Tooling: it carries no version change of its own (`move release-notes implemented` sends it straight to solved/
without a bump). Do not tag anything for it.

## Backfill (last step)

After the tool works, generate the whole file from git history once (a one-off command, e.g.
`tools/plan.py release-notes --rebuild`, or a throwaway script; the implementer picks):

* Start at the tag `1.0.0` (commit 79f21580, 2026-11-19): the version reset. The earlier `1.0.0` .. `1.10.0` numbers
  in `.version` (from 6ddcd5e1, 2026-11-16, until the reset) are ignored, they never got tags.
* The `1.0.0` section lists the plans moved to solved/ in the tagged commit itself (gl-core-*, sdl3-*); nothing from
  before it.
* Every later tag: the plans moved into solved/ between the previous tag and it (same rule as above), dated with the
  tag's commit date.
* The result must pass the new lint. Commit it with the implementation.
