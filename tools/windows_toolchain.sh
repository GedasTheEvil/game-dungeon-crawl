#!/bin/bash
# The Windows release's toolchain (plan windows-release), run by tools/release.sh --windows: fetches the pinned
# llvm-mingw (clang, libc++, UCRT; no root), SDL3's mingw development tree and the FreeType source into
# build/windows-deps/ (sha256 checked), unpacks them and builds FreeType as a static library with llvm-mingw into
# build/windows-deps/prefix. Development stays on Linux: nothing in the dev loop uses this.
# Prints nothing when the trees are up to date. Usage: tools/windows_toolchain.sh
set -eu
cd "$(dirname "$0")/.."

# Pinned: a new version needs its sha256. SDL3 and FreeType as the Linux release (tools/release_build.sh).
LLVM_MINGW_VERSION=20261202
LLVM_MINGW_SHA256=a6e2251b0e80035795726afe6b8f5be7c095826ff28434188ce18c4b82f0802b
LLVM_MINGW_NAME=llvm-mingw-$LLVM_MINGW_VERSION-ucrt-ubuntu-22.04-x86_64
LLVM_MINGW_URL=https://github.com/mstorsjo/llvm-mingw/releases/download/$LLVM_MINGW_VERSION/$LLVM_MINGW_NAME.tar.xz
SDL_VERSION=3.4.20
SDL_SHA256=d2d3bf3fb97a90b22e908a306d7362631ef1bab229d988fe6669595dc29cd9ed
SDL_URL=https://github.com/libsdl-org/SDL/releases/download/release-$SDL_VERSION/SDL3-devel-$SDL_VERSION-mingw.tar.gz
FT_VERSION=2.14.1
FT_SHA256=32427e8c471ac095853212a37aef816c60b42052d4d9e48230bab3bdf2936ccc
FT_URL=https://download.savannah.gnu.org/releases/freetype/freetype-$FT_VERSION.tar.xz

DEPS=build/windows-deps
# The makefile's WINDOWS=1 reads these paths.
TOOLCHAIN=$DEPS/llvm-mingw
SDL_DIR=$DEPS/sdl3
PREFIX=$DEPS/prefix
DEPS_STAMP="llvm-mingw $LLVM_MINGW_SHA256, sdl $SDL_SHA256, freetype $FT_SHA256"

fetch() { # url, sha256
	local file
	file=$DEPS/$(basename "$1")
	if [ ! -f "$file" ] || ! echo "$2  $file" | sha256sum -c --status; then
		echo "windows_toolchain: fetching $(basename "$1")" >&2
		curl -sSLf -o "$file.part" "$1"
		echo "$2  $file.part" | sha256sum -c --status || {
			echo "windows_toolchain: $file: sha256 mismatch" >&2
			rm -f "$file.part"
			exit 1
		}
		mv "$file.part" "$file"
	fi
}

[ "$(cat "$DEPS/.stamp" 2>/dev/null)" = "$DEPS_STAMP" ] && exit 0
command -v cmake >/dev/null || { echo "windows_toolchain: cmake missing (apt install cmake)" >&2; exit 1; }
mkdir -p "$DEPS"
fetch "$LLVM_MINGW_URL" "$LLVM_MINGW_SHA256"
fetch "$SDL_URL" "$SDL_SHA256"
fetch "$FT_URL" "$FT_SHA256"

rm -rf "$TOOLCHAIN" "$SDL_DIR" "$PREFIX" "$DEPS/src" "$DEPS/.stamp"
mkdir -p "$DEPS/src"
tar -C "$DEPS/src" -xJf "$DEPS/$LLVM_MINGW_NAME.tar.xz"
mv "$DEPS/src/$LLVM_MINGW_NAME" "$TOOLCHAIN"
tar -C "$DEPS/src" -xzf "$DEPS/SDL3-devel-$SDL_VERSION-mingw.tar.gz"
# x86_64-w64-mingw32/: include/, lib/ (libSDL3.dll.a), bin/SDL3.dll.
mv "$DEPS/src/SDL3-$SDL_VERSION/x86_64-w64-mingw32" "$SDL_DIR"
tar -C "$DEPS/src" -xJf "$DEPS/freetype-$FT_VERSION.tar.xz"
cmake -S "$DEPS/src/freetype-$FT_VERSION" -B "$DEPS/src/ft-build" -DCMAKE_SYSTEM_NAME=Windows \
	-DCMAKE_C_COMPILER="$PWD/$TOOLCHAIN/bin/x86_64-w64-mingw32-clang" \
	-DCMAKE_RC_COMPILER="$PWD/$TOOLCHAIN/bin/x86_64-w64-mingw32-windres" \
	-DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PWD/$PREFIX" -DCMAKE_INSTALL_LIBDIR=lib \
	-DBUILD_SHARED_LIBS=OFF -DFT_DISABLE_ZLIB=ON -DFT_DISABLE_BZIP2=ON -DFT_DISABLE_PNG=ON \
	-DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_BROTLI=ON >"$DEPS/ft-configure.log"
cmake --build "$DEPS/src/ft-build" -j "$(nproc)" >"$DEPS/ft-build.log"
cmake --install "$DEPS/src/ft-build" >/dev/null
rm -rf "$DEPS/src"
echo "$DEPS_STAMP" >"$DEPS/.stamp"
