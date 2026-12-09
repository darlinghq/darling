#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Runs the guest test qd_screen_8bit and photographs the display in each of its phases, then checks the colors of the
# four bars of the test's window:
#   phase 1: red, green, blue, orange      (8-bit screen, CopyBits from 8-bit and 32-bit worlds)
#   phase 2: yellow, cyan, blue, orange    (palette changed by SetEntries and by the Palette Manager)
#   phase 3: yellow, cyan, blue, orange    (the screen back at 32 bits, the window's pixels converted)
#
#   qd_screen_8bit.sh <host path of the test program> x11 <display, for example :93>
#   qd_screen_8bit.sh <host path of the test program> wayland <WAYLAND_DISPLAY socket path> <XDG_RUNTIME_DIR>
#
# The display is Xvfb (with a window manager) or headless sway, as the skill scripts xvfb.sh and wayland.sh start them;
# the container must have been started for it (darling shutdown first). Needs import (ImageMagick) or grim, and python3
# with PIL.
set -u
test=$1
mode=$2
out=$(mktemp)
shots=$(mktemp -d)
trap 'rm -rf "$out" "$shots"' EXIT

if [ "$mode" = x11 ]; then
	display=${3:-:93}
	env=(DISPLAY=$display)
	shoot() { DISPLAY=$display import -window root "$1"; }
else
	socket=$3
	runtime=${4:-/tmp}
	env=(DARLING_APPKIT_BACKEND=wayland WAYLAND_DISPLAY=$socket XDG_RUNTIME_DIR=$runtime)
	shoot() { WAYLAND_DISPLAY=$socket XDG_RUNTIME_DIR=$runtime grim "$1"; }
fi

timeout -s KILL 120 darling shell env "${env[@]}" "/Volumes/SystemRoot$test" </dev/null > "$out" 2>&1 &
guest=$!

wait_for() {
	for i in $(seq 300); do
		grep -q "$1" "$out" && return 0
		kill -0 "$guest" 2>/dev/null || return 1
		sleep 0.2
	done
	return 1
}

for n in 1 2 3; do
	if wait_for "^PHASE$n"; then
		sleep 0.6
		shoot "$shots/phase$n.png"
	fi
done
wait "$guest"
echo "guest rc=$?"
cat "$out"

python3 -I - "$shots" <<'PY'
import sys
from PIL import Image
shots = sys.argv[1]
expect = {
    1: [(255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 153, 0)],
    2: [(255, 255, 0), (0, 255, 255), (0, 0, 255), (255, 153, 0)],
    3: [(255, 255, 0), (0, 255, 255), (0, 0, 255), (255, 153, 0)],
}
bad = 0
for n, colors in expect.items():
    try:
        im = Image.open("%s/phase%d.png" % (shots, n)).convert("RGB")
    except Exception as e:
        print("FAIL: no screenshot of phase %d (%s)" % (n, e)); bad += 1; continue
    px = im.load()
    w, h = im.size
    boxes = []
    for color in colors:
        xs = []; ys = []; count = 0
        for y in range(0, h):
            for x in range(0, w):
                if px[x, y] == color:
                    count += 1; xs.append(x); ys.append(y)
        # a bar is 80 x 160 pixels (more on a scaled output)
        ok = count >= 80 * 160 * 0.9
        boxes.append((min(xs) if xs else -1, max(xs) if xs else -1))
        print("phase %d color %s: %d pixels %s" % (n, color, count, "ok" if ok else "FAIL"))
        if not ok: bad += 1
    if all(b[0] >= 0 for b in boxes) and not all(boxes[i][1] <= boxes[i + 1][0] + 2 for i in range(3)):
        print("FAIL: phase %d bars are not in order" % n); bad += 1
print("PASS qd_screen_8bit shots" if bad == 0 else "FAIL qd_screen_8bit shots")
PY
grep -q '^PASS' "$out" || echo "FAIL qd_screen_8bit guest"
