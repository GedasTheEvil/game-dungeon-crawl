# Release notes

One section per tagged version, oldest first: the feature and bug plans solved since the tag before. Written by
`tools/plan.py` (solve, verdict) when the version drops its `-dev`, never by hand.

## 1.0.0 (2026-11-19)

Features:

* [GL core foundation: loader, math, matrix stack, vertex batcher, GLSL 330](plan/solved/gl-core-foundation.feature.md)
* [Switch to a GL 3.3 core profile context and ban legacy GL](plan/solved/gl-core-profile.feature.md)
* [Port the UI screens and fonts to the GL core path](plan/solved/gl-core-ui.feature.md)
* [Port the 3D world drawing to the GL core path](plan/solved/gl-core-world.feature.md)
* [Audio on SDL3: drop SDL 1.2 and SDL_mixer](plan/solved/sdl3-audio.feature.md)
* [Window, input and main loop on SDL3: drop GLUT](plan/solved/sdl3-window-input.feature.md)

## 1.1.0 (2026-11-20)

Features:

* [Credits: second section with music, font and agent credits, game version](plan/solved/credits-second-section.feature.md)

## 1.2.0 (2026-11-21)

Features:

* [Installation helper script in the release (checks libs, suggests apt install)](plan/solved/install-helper-script.feature.md)

## 1.2.1 (2026-11-23)

Bugs:

* [Scrollbars drag with the mouse](plan/solved/scrollbar-mouse-drag.bug.md)

## 1.3.0 (2026-11-23)

Features:

* [Endgame stats: skills learned with icons, favorite weapon, scrollable](plan/solved/endgame-stats-skills-weapon.feature.md)

## 1.4.0 (2026-11-23)

Features:

* [UI font setting: parchment or DejaVu condensed bold](plan/solved/ui-font-setting.feature.md)

## 1.5.0 (2026-11-23)

Features:

* [Ending choice: immortality or renounce the gods and destroy the ankh](plan/solved/ending-choice.feature.md)
* [Sharp text: glyphs rasterised from the TrueType font at the screen pixel size](plan/solved/sharp-text-ttf.feature.md)

## 1.5.1 (2026-11-23)

No new plan (fixes to the ones listed before).

## 1.6.0 (2026-11-24)

Features:

* [Regeneration: one safe rule for all, no damage in the last 5 s](plan/solved/regen-safe-rule.feature.md)

## 1.6.1 (2026-11-24)

Features:

* [Skill: regeneration (rank I 1 HP / 5 s, rank II 0.25% max HP / s)](plan/solved/skill-regeneration.feature.md)

## 1.7.0 (2026-11-27)

Features:

* [Gamepad controls on SDL3](plan/solved/sdl3-gamepad.feature.md)

## 1.8.0 (2026-11-27)

No new plan (fixes to the ones listed before).

## 1.9.0 (2026-11-30)

Features:

* [Gamepad tab in Options: a drawing of the pad with its bindings](plan/solved/gamepad-options-tab.feature.md)
* [Record a play session as tick-stamped input and replay it headless](plan/solved/input-journal.feature.md)
* [Play the recordings in the game: Extras > Recordings, a playback speed, the camera free](plan/solved/recording-playback.feature.md)
