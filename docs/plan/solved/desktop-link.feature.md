# Desktop link: an Install script adds the game to the Linux app menu with its icon

Status: solved 2026-12-04 (play-tested by the user). Was: implemented 2026-12-04, waiting for the user's play-test. Was: draft 2026-12-04, size S, needs [game-icon](../game-icon.feature.md) first.

## Idea

The user (2026-12-04): a desktop link at install, with the game icon ([game-icon](../game-icon.feature.md)),
Linux only for now. Today the release zip (`tools/release.sh`) holds `Play`, `Install-check`, `bin/`, `lib/`, `media/`,
`content/`, `manual/`, `saves/`; the player unzips and runs `Play`. Nothing puts the game in the app menu. On Wayland
the window icon (`SDL_SetWindowIcon`) is often ignored: the compositor takes it from the `.desktop` file whose name
matches the app id, so this plan also makes the icon show there.

## Plan

* **`Install-desktop`** (a POSIX `sh` script next to `Play` and `Install-check` in the repo root, copied into the zip
  by `tools/release.sh`, checked there as `Play` is): run from the unzipped release, it writes
  `~/.local/share/applications/dungeon-crawl.desktop` (`$XDG_DATA_HOME` if set) with absolute paths to this folder:
  * `Name=Dungeon Crawl` (the window title, `src/game/window.cpp`), `Comment=`, `Categories=Game;`,
    `Exec="<dir>/Play"`, `Path=<dir>`, `Icon=` the icon, `Terminal=false`, `StartupWMClass=dungeon-crawl`.
  * The icon: copied to `~/.local/share/icons/hicolor/128x128/apps/dungeon-crawl.png` and named `Icon=dungeon-crawl`
    (survives a moved release folder better than a path); then `update-desktop-database` and `gtk-update-icon-cache`
    if present, silent if not.
  * An optional desktop shortcut: `--desktop` also copies the file to `$(xdg-user-dir DESKTOP)` (fallback
    `~/Desktop`) and marks it trusted (`chmod +x`; `gio set ... metadata::trusted true` if `gio` is there).
  * `--remove` deletes what it wrote. Running it again overwrites (moved release folder: run it again).
  * No sudo, never writes outside the user's home. Prints what it wrote.
* **The app id:** set `SDL_HINT_APP_ID` (or `SDL_SetAppMetadata`) to `dungeon-crawl` before the window is made, so
  Wayland and X11 (`WM_CLASS`) match the `.desktop` file and the task bar shows its icon.
* **Readme / manual:** one line in the manual's install part (`docs/manual/`): "Run `./Install-desktop` to add the
  game to the app menu".
* **Tests:** a shell test like `tools/install_check_test.sh` (run by `make check`): with `HOME` and `XDG_DATA_HOME`
  in a temp dir, the script writes the two files with the right paths; `--remove` removes them;
  `desktop-file-validate` on the result if installed (else skipped).
* No save format change.

## Play-test

* `tools/release.sh --allow-dirty`, unzip the zip to a temp folder, run `./Install-desktop`.
* The app menu shows "Dungeon Crawl" with the icon; it starts the game (`bin/game --level 1` is what it runs); the task bar shows the same icon (Wayland too).
* `./Install-desktop --remove`: the entry is gone.
