#!/bin/bash
# Records a session of the real game under Xvfb, played by xdotool, and replays it (plan input-journal): the replay
# must pass every `expect` the recording wrote, or the game does not replay exactly any more. Needs xvfb-run and
# xdotool; not in `make test` (a real window, about a minute). saves/ is put back as it was afterwards (a --level run
# writes the autosave there), and the recording is removed.
#   tools/recording_check.sh [LEVEL]     default: level 9 (monsters, a trap, a death and a Retry)
set -u
cd "$(dirname "$0")/.." || exit 2
SCREEN="-screen 0 2000x1200x24"

# Under Xvfb (the script runs itself there): the session, played.
play() {
	local level=$1 out=$2
	timeout -k 5 150 bin/game --no-sound --record --level "$level" > "$out" 2>&1 &
	local pid=$!
	sleep 25 # the assets load
	xdotool windowfocus "$(xdotool search --name "Dungeon Crawl" | head -1)"
	sleep 0.5
	for _ in 1 2 3; do
		xdotool keydown d; sleep 3; xdotool keyup d
		xdotool click 1; sleep 0.3; xdotool click 1; xdotool key space; sleep 0.5
		xdotool mousemove_relative -- 30 -4; sleep 0.1; xdotool mousemove_relative -- -30 4
		xdotool keydown a; sleep 1.5; xdotool keyup a
		xdotool click 1; sleep 0.5
	done
	xdotool key i; sleep 0.8; xdotool key Escape; sleep 0.5
	xdotool keydown d; xdotool key space; sleep 1; xdotool keyup d
	sleep 1
	kill -TERM "$pid" # SDL turns it into a quit: the recording ends as on Quit
	wait "$pid"
}
if [ "${1:-}" = --play ]; then
	play "$2" "$3"
	exit
fi

level=${1:-9}
for tool in xvfb-run xdotool; do
	command -v "$tool" > /dev/null || { echo "recording_check: needs $tool"; exit 2; }
done
mkdir -p tmp
work=$(mktemp -d tmp/recording_check.XXXXXX)
cp -a saves "$work/saves"
restore() {
	rm -rf saves
	cp -a "$work/saves" saves
	rm -rf "$work"
}
trap restore EXIT
before=$(ls saves/recordings/*.txt 2> /dev/null)

xvfb-run -a -s "$SCREEN" "$0" --play "$level" "$work/game.out"
recording=$(comm -13 <(echo "$before") <(ls saves/recordings/*.txt 2> /dev/null) | head -1)
[ -n "$recording" ] || { echo "recording_check: no recording written"; cat "$work/game.out"; exit 1; }
cp -r "$recording" "${recording%.txt}" "$work/"
copy="$work/$(basename "$recording")"
xvfb-run -a -s "$SCREEN" timeout -k 5 150 bin/game "$copy" > "$work/replay.out" 2>&1
code=$?
rm -rf "tests/out/$(basename "${recording%.txt}")"
echo "recording_check: $(grep -c '^input' "$copy") inputs recorded; replay: $(grep -E '^(PASS|FAIL)' "$work/replay.out" | head -1)"
grep '^FAIL line' "$work/replay.out"
exit $code
