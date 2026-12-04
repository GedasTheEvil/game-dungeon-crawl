# Game icon: window, desktop and release icon

Status: solved 2026-12-04 (play-tested by the user). Was: implemented 2026-12-04, waiting for the user's play-test. Was: draft 2026-12-04, size S, needs nothing first.

## Idea

The user (2026-12-04): the game has no icon. The window shows the desktop's generic one in the task bar and the
Alt+Tab list; the release zip has no icon either. Facts: no `SDL_SetWindowIcon` in `src/`, no `.desktop` file, no
`.ico`.

## Plan

The user (2026-12-04): one 128x128 PNG is fine for now. No other sizes, no `.ico`.

* **The art:** one square 128x128 PNG that still reads small (the task bar scales it down), in the game's look
  (Egyptian, the UI colours of [ui.md](../../ui.md)). Ideas, the implementer's choice: an eye of Horus, an ankh or a
  scarab in gold on a dark tomb stone, maybe a torch glow. Made by a script like the other flat icons
  (`tools/textures/hud_icons.py`), or a render of a model (`docs/modeling.md`); written to
  `media/textures/icon.png` (the implementer may pick the folder).
* **The window:** `SDL_SetWindowIcon` with that PNG (stb loads it) right after the window is made.
* **Release:** the PNG ships with `media/` in the release zip (`tools/release.sh`); check it is there. A `.desktop`
  file (Wayland may ignore `SDL_SetWindowIcon` and take the icon from it, `SDL_HINT_APP_ID`) ([desktop-link](desktop-link.feature.md)) and the Windows `.ico`
  ([windows-release](../windows-release.feature.draft.opus.md)) are for later, not this plan.
* No save format change.

## Play-test

* `bin/game --level 1`: the window's task bar entry and Alt+Tab show the new icon.
* On X11 the icon shows; on Wayland it may stay the generic one (`SDL_VIDEO_DRIVER=x11 bin/game` to check), the `.desktop` file comes with [desktop-link](desktop-link.feature.md).
