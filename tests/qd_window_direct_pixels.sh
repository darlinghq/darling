#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Runs the guest test qd_window_direct_pixels and photographs the display in each of its phases, then looks for the four bars
# of 200 x 100 pixels of the phase (see the test's header for the colors; the window may be anywhere):
#   qd_window_direct_pixels.sh <host path of the test program> x11 <display, for example :93>
#   qd_window_direct_pixels.sh <host path of the test program> wayland <WAYLAND_DISPLAY socket path> <XDG_RUNTIME_DIR>
# The display is Xvfb (with a window manager) or headless sway, as the skill scripts xvfb.sh and wayland.sh start them; the
# container must have been started for it (darling shutdown first). Needs import (ImageMagick) or grim, and python3 with PIL.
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

for n in 1 2 3 4 5 6 7; do
	if wait_for "^PHASE$n"; then
		sleep 1.5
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
R, G, B, Y = (255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 0)
expect = {1: [R, G, B, Y], 2: [Y, B, G, R], 3: [G, Y, R, B], 4: [B, R, Y, G], 5: [Y, R, B, G], 6: [R, G, B, Y], 7: [Y, B, G, R]}
bad = 0
for n, colors in expect.items():
    try:
        im = Image.open("%s/phase%d.png" % (shots, n)).convert("RGB")
    except Exception as e:
        print("FAIL: no screenshot of phase %d (%s)" % (n, e)); bad += 1; continue
    px = im.load()
    w, h = im.size
    # the bars are four blocks of one pure color side by side: the bounding box of each color
    boxes = {}
    for y in range(h):
        for x in range(w):
            c = px[x, y]
            if c in colors:
                b = boxes.setdefault(c, [x, y, x, y, 0])
                b[0] = min(b[0], x); b[1] = min(b[1], y); b[2] = max(b[2], x); b[3] = max(b[3], y); b[4] += 1
    last_right = -1
    for i, color in enumerate(colors):
        b = boxes.get(color)
        ok = b is not None and b[4] >= 200 * 100 * 0.9 and b[2] - b[0] + 1 <= 200 + 4 and b[3] - b[1] + 1 <= 100 + 4 and b[0] > last_right
        print("phase %d bar %d color %s: %s %s" % (n, i, color, "none" if b is None else "%d pixels in %dx%d at %d,%d" % (b[4], b[2] - b[0] + 1, b[3] - b[1] + 1, b[0], b[1]), "ok" if ok else "FAIL"))
        if not ok: bad += 1
        if b is not None: last_right = b[0]
print("PASS qd_window_direct_pixels shots" if bad == 0 else "FAIL qd_window_direct_pixels shots")
PY
grep -q '^PASS' "$out" || echo "FAIL qd_window_direct_pixels guest"
