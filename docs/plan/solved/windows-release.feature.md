# Windows release zip: cross-built with llvm-mingw, smoke-tested in Wine

Status: solved 2026-12-06 (play-tested by the user). Was: implemented 2026-12-05, waiting for the user's play-test. Was: draft 2026-12-03, size L, needs nothing first.

## Idea

The 2011 release had a Windows port: Dev-C++ under Wine, one `#ifdef` in the code. The code is still almost portable,
so a Windows zip next to the Linux one (`make release`) is cheap now: cross-compile on this PC, test in Wine, no
Windows machine needed to build. Follows [portable-linux-release](portable-linux-release.tooling.md) (it left
Windows out of scope).

Facts (2026-12-03, 1.18.0):

* Libraries: SDL3 3.4 (window, input, audio, GL context), FreeType, glad (GL 3.3 core through
  `SDL_GL_GetProcAddress`), stb. All build on Windows. No GLUT, no SDL_mixer, no OpenAL.
* POSIX spots in `src/` (`grep -rnE "unistd|sys/|fork\(|setenv|/proc/" src`), all small:
  * `src/core/paths.cpp`: `read_symlink("/proc/self/exe")`. Windows: `GetModuleFileNameW`. The base library has no
    SDL (`tools/check_layers.sh`), so not `SDL_GetBasePath` there.
  * `src/game/game.cpp` `runInBackground()`: `setenv`. Windows: `_putenv_s` or `SDL_setenv_unsafe` (game code, SDL
    allowed). `SDL_VIDEO_DRIVER=x11` only on Linux.
  * `src/level/files/save_slots.cpp` `fileTime()`: `<sys/stat.h>` `stat`. Builds on mingw as is; or move it to
    `std::filesystem::last_write_time` + `clock_cast`.
  * `src/test/scenario.cpp`: `fork`/`waitpid` batch runner, `<unistd.h>`, `<sys/wait.h>`. Tests and scenarios stay
    on Linux (the user's rule): keep `src/test/` out of the Windows link if separable, else `#ifndef _WIN32` around
    the batch. `signal(SIGSEGV...)` is in mingw's CRT, fine.

Scope (the user's word): Windows is only an extra binary in the release. Development, `make check`, unit tests,
scenarios, play scripts and the tools stay on Linux; nothing in the dev loop builds or runs the Windows exe.
* Toolchain: Ubuntu 26.04's `g++-mingw-w64` is GCC 13.2: no `std::println` (used 7 times; GCC 14+), so not that one.

## Toolchains looked at

| Option | Verdict |
|---|---|
| **llvm-mingw** (mstorsjo, prebuilt Linux tarball, clang + libc++ + UCRT; 20261202 = LLVM 23.1.7) | **Chosen.** One pinned download, no root, full C++23 (`std::print` in libc++). An SDL3 game ([LBA2 community port](https://github.com/LBALab/lba2-classic-community/issues/862)) moved to it: same test results as MSYS2 GCC 15, half the build time. |
| Ubuntu `g++-mingw-w64-x86-64-posix` (apt) | No: GCC 13.2 (no `<print>`). Needs root too. |
| MSYS2 UCRT64 GCC 15 (in Wine, or on a real Windows / GitHub Actions `windows-latest`) | Fallback. Under Wine: pacman is fragile. On Actions: builds off this PC. |
| clang-cl + MSVC headers/libs (`xwin` / `msvc-wine`) | No: MS licence download, a second ABI and flag set to keep. |
| Dev-C++ under Wine (2011 way) | No: old GCC, no C++23, manual. |
| WSL / "Linux build on Windows" | No: players won't install WSL. |

## Plan

* `tools/windows_toolchain.sh`: download and unpack into `external/` (git-ignored, like the sniper image is cached):
  * llvm-mingw `llvm-mingw-<ver>-ucrt-ubuntu-<x>-x86_64.tar.xz` (pin the version and a sha256);
  * SDL3 `SDL3-devel-<ver>-mingw.zip` from libsdl-org/SDL releases (`x86_64-w64-mingw32/`: headers, import lib,
    `SDL3.dll`), the same SDL3 version as the Linux release; pinned + sha256;
  * FreeType source tarball, built with CMake + llvm-mingw as a static lib, optional deps off
    (`FT_DISABLE_ZLIB/BZIP2/PNG/HARFBUZZ/BROTLI=TRUE`).
* makefile: `WINDOWS=1` (with `RELEASE=1`): `CXX=x86_64-w64-mingw32-clang++`, `BUILD=build/release-win`, flags and
  libs from the downloaded trees instead of `pkg-config`, no `-D_GNU_SOURCE`, `-static` (libc++, winpthread inside the
  exe; only `SDL3.dll` next to it), `-mwindows` (no console window; `game.log` stays the log), `EXECUTABLE=.exe`.
  Game only: no editor, no model viewer, no tests.
* The 4 code spots above, each with `#ifdef _WIN32` kept to one function (the 2011 "one if" spirit).
* Check the paths: saves, settings ini, leaderboard and recordings stay relative to the game folder (portable zip,
  the user unpacks it anywhere writable, not `Program Files`). Non-ASCII user folders: `fs::path::string()` throws on
  Windows for chars outside the code page; use `u8string()` or keep paths relative. Test with an unpacked folder named
  with a non-ASCII char (`Žaidimas`).
* `tools/release.sh --windows` (or `make release-windows`): `release-<version>-windows.zip` with `bin/game.exe`,
  `bin/SDL3.dll` (Windows looks next to the exe first), media, content, manual, empty `saves/`, and a `Play.bat`
  (`cd /d "%~dp0" & start bin\game.exe %*`) instead of `Play`; no `Install-check`. A check like the Linux
  `NEEDED_ALLOWED`: `x86_64-w64-mingw32-objdump -p bin/game.exe | grep "DLL Name"` lists only system DLLs (KERNEL32,
  USER32, GDI32, `api-ms-win-crt-*`; no OPENGL32: SDL loads it at run time) and `SDL3.dll`.
* Release-time sanity only (not a test suite): `release.sh --windows` starts the exe once in Wine (installed here),
  `xvfb-run -a timeout -k 5 30 wine bin/game.exe --no-sound --level 1`, and fails if it exits early or `game.log`
  has an error (Wine's GL goes to the host Mesa). No scenarios, no unit tests on Windows.
* Docs: [development.md](../../development.md) (the Windows build, its downloads), release notes come via `plan.py`.

Open points (the implementer's choice):

* SmartScreen: an unsigned exe from a zip shows "Windows protected your PC" (More info → Run anyway). Code signing
  costs money; say it in the manual for now.
* 32-bit or ARM64 Windows: not needed (llvm-mingw could do both later).
* Saves: same format and folder; a Linux save copied to Windows must load (line endings: files are written in text
  mode on Windows → `\r\n`; open save/settings files in binary mode, or check the reader takes `\r`).

## Play-test

* `make release ARGS="--windows"`: `release-<version>-windows.zip`; unpack it on a Windows PC, double-click `Play.bat`
  (or here: `cd` into the unpacked folder, `wine cmd /c Play.bat`).
* Menu, options, play level 1 a few minutes: music, sound, mouse, keys 1/2, save and load a slot.
* Quit, start again: the save and the settings are still there. No console window opened.
* Linux unchanged (saves and settings now written in binary mode): `bin/game --level 1`, change a setting, save, quit,
  start again: both still there.
