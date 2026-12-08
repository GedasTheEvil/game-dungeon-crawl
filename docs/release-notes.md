# Release notes

One section per tagged version, oldest first: the feature and bug plans solved since the tag before. Written by
`tools/plan.py` (solve, verdict) when the version drops its `-dev`, never by hand.

## 1.0.0 (2026-11-19)

Features:

* `gl-core-foundation`: GL core foundation: loader, math, matrix stack, vertex batcher, GLSL 330
* `gl-core-profile`: Switch to a GL 3.3 core profile context and ban legacy GL
* `gl-core-ui`: Port the UI screens and fonts to the GL core path
* `gl-core-world`: Port the 3D world drawing to the GL core path
* `sdl3-audio`: Audio on SDL3: drop SDL 1.2 and SDL_mixer
* `sdl3-window-input`: Window, input and main loop on SDL3: drop GLUT

## 1.1.0 (2026-11-20)

Features:

* `credits-second-section`: Credits: second section with music, font and agent credits, game version

## 1.2.0 (2026-11-21)

Features:

* `install-helper-script`: Installation helper script in the release (checks libs, suggests apt install)

## 1.2.1 (2026-11-23)

Bugs:

* `scrollbar-mouse-drag`: Scrollbars drag with the mouse

## 1.3.0 (2026-11-23)

Features:

* `endgame-stats-skills-weapon`: Endgame stats: skills learned with icons, favorite weapon, scrollable

## 1.4.0 (2026-11-23)

Features:

* `ui-font-setting`: UI font setting: parchment or DejaVu condensed bold

## 1.5.0 (2026-11-23)

Features:

* `ending-choice`: Ending choice: immortality or renounce the gods and destroy the ankh
* `sharp-text-ttf`: Sharp text: glyphs rasterised from the TrueType font at the screen pixel size

## 1.5.1 (2026-11-23)

No new plan (fixes to the ones listed before).

## 1.6.0 (2026-11-24)

Features:

* `regen-safe-rule`: Regeneration: one safe rule for all, no damage in the last 5 s

## 1.6.1 (2026-11-24)

Features:

* `skill-regeneration`: Skill: regeneration (rank I 1 HP / 5 s, rank II 0.25% max HP / s)

## 1.7.0 (2026-11-27)

Features:

* `sdl3-gamepad`: Gamepad controls on SDL3

## 1.8.0 (2026-11-27)

No new plan (fixes to the ones listed before).

## 1.9.0 (2026-11-30)

Features:

* `gamepad-options-tab`: Gamepad tab in Options: a drawing of the pad with its bindings
* `input-journal`: Record a play session as tick-stamped input and replay it headless
* `recording-playback`: Play the recordings in the game: Extras > Recordings, a playback speed, the camera free

## 1.10.0 (2026-12-01)

Features:

* `character-select`: Character select: the archeologist is one of four, each with a starting bonus
* `fire-burn-tiers`: Burning in three tiers like poison: a weak coal and a fire trap look different
* `fire-ward-potion`: Fire ward potions: Dew of Tefnut, lesser and greater, in a new vessel
* `kill-drop-bundle`: Kill drops lie on a bundle, not in a treasure chest

## 1.12.0 (2026-12-01)

Features:

* `monster-health-drops`: Every monster may drop a potion: health by size, antidote from the venomous, Might or Armor from bosses
* `unique-skills`: Unique skills: one Heka skill per character only they can learn

## 1.13.0 (2026-12-01)

Features:

* `hunter-onuris`: Hunt of Onuris: the hunter's skill, meat from kills, eaten raw or cooked at a flame
* `hunter-stingers`: Hunt of Onuris: scorpion stingers coat the weapon with poison for a few hits

## 1.14.0 (2026-12-01)

Features:

* `large-number-display`: Large numbers shortened with k, m, b

## 1.15.0 (2026-12-02)

Features:

* `lector-priest`: Lector priest: an unlockable character with a staff that grows at shrines

## 1.16.0 (2026-12-02)

Features:

* `model-shadows`: Shadows for models: monsters, player, decor

## 1.17.2 (2026-12-03)

Features:

* `difficulty-multipliers`: Difficulty setting: multipliers for player health, monster health, XP and drops
* `journal-for-everyone`: Journal of found pages for every character
* `map-needs-seshat`: Draft map only with Wisdom of Seshat, the archeologist starts with it

Bugs:

* `old-saves-load`: Old saves fail to load
* `priest-name-gate`: Lector priest cannot speak the name at a name gate
* `weapon-type-mixed`: Inventory weapon damage type overflows the detail panel

## 1.18.0 (2026-12-03)

Features:

* `weapon-key-last-held`: Weapon keys 1 and 2 return to the last weapon of that class

## 1.19.0 (2026-12-03)

Features:

* `select-hold-weapons`: Character select: the characters hold their starting weapon

## 1.20.0 (2026-12-03)

Features:

* `autosave-boss-and-gates`: Autosave before a boss fight and at mid-level milestones
* `easy-start-heka`: Easy start: one free heka at the start of a run
* `jump-forgiveness`: Jump forgiveness: coyote time and a jump buffer
* `monster-knockback`: Heavy monsters knock the player back (never into a pit)
* `skill-knockback`: Horns of Khnum: a skill to knock monsters back, full XP for a push into a trap
* `spike-pit-rescue`: Spike pit rescue: heavy damage and back to safe ground instead of a sure death
* `stun-and-hit-grace`: Grace after a daze and after a hit: no stun-lock, no damage chains

## 1.21.0 (2026-12-04)

Features:

* `boss-fairness-audit`: Boss fairness audit: safe spots, off-screen hits, run-up length
* `desktop-link`: Desktop link: an Install script adds the game to the Linux app menu with its icon
* `game-icon`: Game icon: window, desktop and release icon
* `ranged-skills-all-weapons`: Arrow skills work with every ranged weapon, flaming bolts for the sceptre

## 1.23.0 (2026-12-06)

Features:

* `camera-zoom`: Camera zoom in and out with the + and - keys
* `water-zone-pacing`: Zone 7 water pacing: slow wading, Hapi potions before deep water
* `windows-release`: Windows release zip: cross-built with llvm-mingw, smoke-tested in Wine

## 1.24.0 (2026-12-07)

Features:

* `boss-offscreen-tells`: Off-screen tells: boss attacks that start outside the view

## 1.24.1 (2026-12-07)

Bugs:

* `bow-draw-point-blank`: Bow: a draw already started fires even if a monster comes too close

## 1.25.0 (2026-12-07)

Features:

* `wall-normal-maps`: Wall normal maps proof of concept: stone and sandstone walls

## 1.26.0 (2026-12-07)

Features:

* `surface-normal-maps`: Normal maps for every dungeon wall, floor and ceiling

## 1.27.0 (2026-12-08)

Features:

* `decal-normal-maps`: Decal normal maps: decals take the wall relief, cracks and carvings get their own

## 1.28.0 (2026-12-08)

Features:

* `floor-ceiling-decals`: Floor and ceiling decals: cracks, plants, mold and sand dust on the floor and ceiling strips

## 1.29.0 (2026-12-08)

Features:

* `blessed-tier`: Blessed tier, a fifth ring and amulet step only Crafting makes
* `default-options-tweak`: Default options: realistic shadows, toon off, hotkeys 1-5
* `shrine-upgrade-pairs`: Amulets upgrade like rings, two of a tier into one of the next, one Upgrade button
* `skill-crafting`: Crafting skill, weapons past level 4, rings and amulets past tier 3 and away from a shrine
* `weapon-copies-spent`: Weapon upgrades spend their copies, spares offered at any level

Bugs:

* `raised-prop-flame`: Brazier on a raised sub-cell step: its fire and light stay at the cell floor, under the bowl
