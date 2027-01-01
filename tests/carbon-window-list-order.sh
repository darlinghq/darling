#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Looks at the screen while tests/src/carbon_window_list_order.c goes through its stages: at a point where the windows
# overlap the screen has to show the color of the window that is in front in the window list.
# Usage: carbon-window-list-order.sh <command that runs carbon_window_list_order_i386>
# With WAYLAND_DISPLAY set (and DARLING_APPKIT_BACKEND=wayland in the command's environment) the screen is read with grim,
# else with ImageMagick's import from the X display. Needs python3, and nothing else that is pure red on the screen.
set -u
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
status=0 stages=0 done=0

sample() {
	if [ -n "${WAYLAND_DISPLAY:-}" ]; then grim -t ppm "$work/screen.ppm"; else import -window root -depth 8 "$work/screen.ppm"; fi
	python3 -I - "$work/screen.ppm" <<'PY'
import sys
data = open(sys.argv[1], 'rb').read()
header = data.split(None, 4)
width, height = int(header[1]), int(header[2])
pixels = data[len(data) - width * height * 3:]
first = pixels.find(b'\xff\x00\x00' * 40)
if first < 0 or first % 3:
    sys.exit('nothing')
x, y = first // 3 % width, first // 3 // width
# the windows overlap 100 points right of and 80 below the first window's content corner
r, g, b = pixels[3 * ((y + 80) * width + x + 100):][:3]
print({(255, 0, 0): 'red', (0, 255, 0): 'green', (0, 0, 255): 'blue'}.get((r, g, b), '%d,%d,%d' % (r, g, b)))
PY
}

exec 3< <("$@" 2>&1 < /dev/null)
while read -r -t 120 word stage color <&3; do
	[ "$word" = DONE ] && { done=1; break; }
	[ "$word" = STAGE ] || continue
	sleep 2
	seen=$(sample 2>/dev/null)
	stages=$((stages + 1))
	if [ "$seen" = "$color" ]; then echo "PASS: $stage: $seen"
	else echo "FAIL: $stage: ${seen:-no window found}, not $color"; status=1; fi
done
[ $done = 1 ] && [ $stages = 9 ] || { echo "FAIL: the program did not go through its stages"; status=1; }
exit $status
