#!/bin/sh
# Tests Install-desktop (plan desktop-link) with HOME and XDG_DATA_HOME in a temp dir: it writes the .desktop file and
# the icon with the right paths, --desktop adds the shortcut, --remove deletes all, a folder with a space works,
# a special character or no release is refused.
cd "$(dirname "$0")/.." || exit 1
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
rel=$tmp/rel
mkdir -p "$rel/media/textures/ui" "$tmp/home"
cp Install-desktop "$rel/"
printf '#!/bin/sh\n' > "$rel/Play"
chmod +x "$rel/Play"
cp media/textures/ui/icon.png "$rel/media/textures/ui/"
export HOME=$tmp/home XDG_DATA_HOME=$tmp/data XDG_CONFIG_HOME=$tmp/cfg
fails=0
fail() { echo "install_desktop_test: FAIL $1"; fails=$((fails + 1)); }
df=$XDG_DATA_HOME/applications/dungeon-crawl.desktop
ic=$XDG_DATA_HOME/icons/hicolor/128x128/apps/dungeon-crawl.png

(cd "$rel" && ./Install-desktop >/dev/null) || fail "install exit"
[ -f "$df" ] || fail "desktop file missing"
cmp -s "$ic" media/textures/ui/icon.png || fail "icon missing or different"
grep -qxF "Exec=\"$rel/Play\"" "$df" || fail "Exec path"
grep -qxF "Path=$rel" "$df" || fail "Path"
grep -qxF "Icon=dungeon-crawl" "$df" || fail "Icon"
grep -qxF "StartupWMClass=dungeon-crawl" "$df" || fail "StartupWMClass"
grep -qxF "Name=Dungeon Crawl" "$df" || fail "Name"
if command -v desktop-file-validate >/dev/null 2>&1; then
	desktop-file-validate "$df" || fail "desktop-file-validate"
fi
[ -e "$tmp/home/Desktop/dungeon-crawl.desktop" ] && fail "shortcut without --desktop"

(cd "$rel" && ./Install-desktop --desktop >/dev/null) || fail "--desktop exit"
[ -x "$tmp/home/Desktop/dungeon-crawl.desktop" ] || fail "desktop shortcut missing or not executable"

(cd "$rel" && ./Install-desktop --remove >/dev/null) || fail "--remove exit"
for f in "$df" "$ic" "$tmp/home/Desktop/dungeon-crawl.desktop"; do
	[ -e "$f" ] && fail "not removed: $f"
done

mkdir "$tmp/with space"
cp -r "$rel/." "$tmp/with space/"
(cd "$tmp/with space" && ./Install-desktop >/dev/null) || fail "space in path refused"
grep -qxF "Exec=\"$tmp/with space/Play\"" "$df" || fail "Exec path with a space"
if command -v desktop-file-validate >/dev/null 2>&1; then
	desktop-file-validate "$df" || fail "desktop-file-validate with a space"
fi
(cd "$tmp/with space" && ./Install-desktop --remove >/dev/null) || fail "--remove with a space"
mkdir "$tmp/dollar\$x"
cp -r "$rel/." "$tmp/dollar\$x/"
(cd "$tmp/dollar\$x" && ./Install-desktop >/dev/null 2>&1) && fail "dollar in path accepted"
mkdir "$tmp/empty"
cp Install-desktop "$tmp/empty/"
(cd "$tmp/empty" && ./Install-desktop >/dev/null 2>&1) && fail "run outside a release accepted"
if [ "$fails" != 0 ]; then
	exit 1
fi
echo "install_desktop_test: ok"
