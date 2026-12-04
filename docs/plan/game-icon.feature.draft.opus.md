# Game icon: window, desktop and release icon

Status: draft 2026-12-04, size M, needs nothing first.

## Idea

The user (2026-12-04): the game has no icon. The window shows the desktop's generic one in the task bar and the
Alt+Tab list; the release zip has no icon either. Facts: no `SDL_SetWindowIcon` in `src/`, no `.desktop` file, no
`.ico`.

## Plan

* **The art:** one square icon that reads at 16 to 256 px, in the game's look (Egyptian, the UI colours of
  [ui.md](../ui.md)). Ideas, the implementer's choice: an eye of Horus, an ankh or a scarab in gold on a dark tomb
  stone, maybe a torch glow. Made by a script like the other flat icons (`tools/textures/hud_icons.py`), or a render
  of a model (`docs/modeling.md`); sizes 16, 32, 48, 64, 128, 256 written to `media/textures/icon/`.
* **The window:** `SDL_SetWindowIcon` with the 64 or 128 px PNG (stb loads it) right after the window is made. On
  Wayland SDL3 may ignore it: the `.desktop` file below covers that (the app id must match it,
  `SDL_HINT_APP_ID`).
* **Linux release:** a `.desktop` file and the icon in the release zip (`tools/release.sh`,
  `tools/release_build.sh`), with a note in the release readme on how to install them
  (`~/.local/share/applications`, `~/.local/share/icons/hicolor/<size>/apps/`). Optional: an install script.
* **Windows** (only once [windows-release](windows-release.feature.draft.opus.md) is in): an `.ico` with all sizes,
  linked into the exe through a `.rc` file. Leave a line for it there, or do it here if that plan is done first.
* Manual: the icon in the manual page header (`docs/manual/`), the implementer's choice.
* No save format change.

## Play-test

* Start the game (`bin/game`): the window's task bar entry and Alt+Tab show the new icon.
* Unpack the release zip, install the `.desktop` file as the readme says: the app menu shows the game with its icon.
