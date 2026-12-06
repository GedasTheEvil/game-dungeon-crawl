#!/bin/bash
# The release zip (plan release-zip): the portable game build, media, content, Play, the player manual (manual/)
# and an empty saves/ in dungeon-crawl-<version>.zip in the repo root (version: .version, pride versioning PROUD.DEFAULT.SHAME, see
# docs/development.md); Install-check (plan install-helper-script) checks the target PC,
# Install-desktop (plan desktop-link) adds the game to the app menu.
# Portable (plan portable-linux-release): bin/game is built in the Steam Runtime sniper container
# (tools/release_build.sh), lib/ holds the SDL3 it was built with; both need only glibc >= GLIBC_FLOOR, checked here.
# --host builds on this PC instead (build/release-host, no lib/: the target needs this PC's glibc and libsdl3-0).
# --smoke runs the zip on other distros afterwards (tools/release_smoke.sh, pulls their images).
# --windows (plan windows-release): dungeon-crawl-<version>-windows.zip instead, game.exe cross-built with llvm-mingw
# (tools/windows_toolchain.sh, makefile WINDOWS=1), SDL3.dll next to it, Play.bat; started once in Wine as a check.
# Usage: tools/release.sh [--allow-dirty] [--host] [--smoke] [--windows]
set -eu
cd "$(dirname "$0")/.."

GLIBC_FLOOR=2.31
# What bin/game and lib/ may link: glibc, and the bundled SDL3.
NEEDED_ALLOWED='^(libc|libm|libmvec|libdl|libpthread|librt|ld-linux-x86-64)\.so\.[0-9]+$|^libSDL3\.so\.0$'

allow_dirty=0
host=0
smoke=0
windows=0
for arg in "$@"; do
	case "$arg" in
		--allow-dirty) allow_dirty=1 ;;
		--host) host=1 ;;
		--smoke) smoke=1 ;;
		--windows) windows=1 ;;
		*) echo "usage: tools/release.sh [--allow-dirty] [--host] [--smoke] [--windows]" >&2; exit 2 ;;
	esac
done

version=$(cat .version)
if ! [[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+(-dev)?$ ]]; then
	echo "release: .version holds '$version', not PROUD.DEFAULT.SHAME[-dev]" >&2
	exit 1
fi
if [ -n "$(git status --porcelain)" ]; then
	if [ "$allow_dirty" = 0 ]; then
		echo "release: dirty tree; commit first or use --allow-dirty" >&2
		exit 1
	fi
	version="$version-dirty"
fi
[ "$host" = 1 ] && version="$version-host"
if [ "$windows" = 1 ] && { [ "$host" = 1 ] || [ "$smoke" = 1 ]; }; then
	echo "release: --windows goes alone (no --host, no --smoke)" >&2
	exit 2
fi

if [ -e release ]; then
	echo "release: release/ exists (left over from a failed run?); remove it by hand" >&2
	exit 1
fi

# What game.exe may link: Windows' own DLLs (UCRT, KERNEL32, ...) and the bundled SDL3; no OPENGL32, SDL opens it.
WIN_DLLS_ALLOWED='^(KERNEL32|USER32|GDI32|ADVAPI32|SHELL32|OLE32|api-ms-win-crt-[a-z]+-l1-1-0|SDL3)\.dll$'
WIN_DEPS=build/windows-deps

# Starts the unpacked zip's game.exe in Wine for 30 seconds, from a folder with a non-ASCII name: fails when it exits
# early or game.log has an error. Its own Wine prefix in build/windows-deps; a release-time sanity check, not tests.
windows_smoke() { # zip
	local dir=$WIN_DEPS/smoke/Žaidimas code=0
	command -v wine >/dev/null || { echo "release: wine missing (apt install wine64)" >&2; exit 1; }
	rm -rf "$WIN_DEPS/smoke"
	mkdir -p "$dir"
	unzip -q "$1" -d "$dir"
	export WINEPREFIX=$PWD/$WIN_DEPS/wine-prefix WINEDEBUG=-all
	(cd "$dir" && xvfb-run -a -s "-screen 0 1280x800x24" timeout -k 5 30 wine bin/game.exe --no-sound --level 1 \
		>/dev/null 2>&1) || code=$?
	wineserver -k 2>/dev/null || true
	if [ "$code" != 124 ]; then
		echo "release: game.exe exited early in Wine (code $code); see $dir/game.log" >&2
		exit 1
	fi
	if [ ! -s "$dir/game.log" ] || grep -q '] ERROR \[' "$dir/game.log"; then
		echo "release: game.exe in Wine: no game.log or an error in it ($dir/game.log)" >&2
		exit 1
	fi
	echo "release: game.exe ran 30 s in Wine, no error in game.log"
}

windows_release() {
	tools/windows_toolchain.sh
	make RELEASE=1 WINDOWS=1 build/release-win/bin/game.exe
	local zip_path=$PWD/dungeon-crawl-$version-windows.zip
	rm -f "$zip_path"
	mkdir release
	trap 'rm -rf release' EXIT
	mkdir release/bin
	cp build/release-win/bin/game.exe release/bin/
	# Windows looks for a DLL next to the exe first.
	cp "$WIN_DEPS/sdl3/bin/SDL3.dll" release/bin/
	local bad
	bad=$("$WIN_DEPS/llvm-mingw/bin/llvm-objdump" -p release/bin/game.exe | awk '/DLL Name:/ {print $3}' |
		grep -viE "$WIN_DLLS_ALLOWED" || true)
	if [ -n "$bad" ]; then
		echo "release: game.exe needs DLLs outside Windows and the zip:" $bad >&2
		exit 1
	fi
	# Play.bat in CRLF: from the game folder, so saves/, game.log and the settings land there.
	printf '@echo off\r\ncd /d "%%~dp0"\r\ntype nul > game.log\r\nstart "" bin\\game.exe %%*\r\n' >release/Play.bat
	cp .version release/.version
	cp docs/release-notes.md release/release-notes.md
	for dir in media content; do
		cp -r "$dir" release/
	done
	cp -r docs/manual release/manual
	find release -name .directory -delete
	mkdir release/saves
	(cd release && zip -qr "$zip_path" .)
	unzip -l "$zip_path" | grep -q ' saves/$' || (cd release && zip -q "$zip_path" saves/)
	for file in bin/game.exe bin/SDL3.dll Play.bat release-notes.md manual/index.html; do
		unzip -l "$zip_path" | grep -q " $file\$" || { echo "release: $file missing in zip" >&2; exit 1; }
	done
	windows_smoke "$zip_path"
	echo "$zip_path ($(du -h "$zip_path" | cut -f1))"
}

if [ "$windows" = 1 ]; then
	windows_release
	exit 0
fi

# -march=x86-64-v2 either way: the dev build stays untouched.
if [ "$host" = 1 ]; then
	make RELEASE=1 RELEASE_HOST=1 build/release-host/bin/game
	game=build/release-host/bin/game
else
	tools/release_build.sh
	game=build/release/bin/game
fi

zip_path="$PWD/dungeon-crawl-$version.zip"
rm -f "$zip_path"
mkdir release
trap 'rm -rf release' EXIT

mkdir release/bin
cp "$game" release/bin/game
if [ "$host" = 0 ]; then
	mkdir release/lib
	cp -L build/release-deps/prefix/lib/libSDL3.so.0 release/lib/
fi

# The newest glibc symbol version and the libraries each file needs: the floor holds, nothing outside the allow list.
glibc_needed=$GLIBC_FLOOR
for file in release/bin/game release/lib/*; do
	[ -e "$file" ] || continue
	newest=$(objdump -T "$file" | grep -oE 'GLIBC_[0-9]+\.[0-9]+(\.[0-9]+)?' | sed 's/GLIBC_//' | sort -uV | tail -1)
	[ -n "$newest" ] && glibc_needed=$(printf '%s\n%s\n' "$glibc_needed" "$newest" | sort -V | tail -1)
	[ "$host" = 1 ] && continue
	if [ "$glibc_needed" != "$GLIBC_FLOOR" ]; then
		echo "release: $file needs GLIBC_$newest, above the floor $GLIBC_FLOOR" >&2
		exit 1
	fi
	if objdump -T "$file" | grep -qE 'GLIBCXX_|CXXABI_'; then
		echo "release: $file needs the system libstdc++ (it should be linked in)" >&2
		exit 1
	fi
	bad=$(objdump -p "$file" | awk '$1 == "NEEDED" {print $2}' | grep -vE "$NEEDED_ALLOWED" || true)
	if [ -n "$bad" ]; then
		echo "release: $file needs libraries outside the zip and glibc:" $bad >&2
		exit 1
	fi
done

cp Play release/Play
# Install-check compares the target's glibc with this release's floor.
sed "s/^glibc_floor=.*/glibc_floor=$glibc_needed/" Install-check >release/Install-check
chmod +x release/Install-check
cp Install-desktop release/Install-desktop
chmod +x release/Install-desktop
cp .version release/.version
# The release notes name plans without linking them (plan.py lint): the plans are not in the zip.
cp docs/release-notes.md release/release-notes.md
for dir in media content; do
	cp -r "$dir" release/
done
cp -r docs/manual release/manual
find release -name .directory -delete
mkdir release/saves

(cd release && zip -qr "$zip_path" .)
unzip -l "$zip_path" | grep -q ' saves/$' || (cd release && zip -q "$zip_path" saves/)
unzip -l "$zip_path" | grep -q ' Play$' || { echo "release: Play missing in zip" >&2; exit 1; }
unzip -l "$zip_path" | grep -q ' Install-desktop$' || { echo "release: Install-desktop missing in zip" >&2; exit 1; }
unzip -l "$zip_path" | grep -q ' release-notes.md$' || { echo "release: release-notes.md missing in zip" >&2; exit 1; }
unzip -l "$zip_path" | grep -q ' manual/index.html$' || { echo "release: manual missing in zip" >&2; exit 1; }
if [ "$host" = 0 ]; then
	unzip -l "$zip_path" | grep -q ' lib/libSDL3.so.0$' || { echo "release: lib/libSDL3.so.0 missing in zip" >&2; exit 1; }
fi

echo "$zip_path ($(du -h "$zip_path" | cut -f1), glibc $glibc_needed+)"
if [ "$smoke" = 1 ]; then
	tools/release_smoke.sh "$zip_path"
fi
