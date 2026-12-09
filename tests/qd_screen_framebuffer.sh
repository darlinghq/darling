#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Runs the guest test qd_screen_framebuffer and photographs the display in each of its phases, then looks for the four
# bars of 200 x 100 pixels (in the middle of the screen) of the phase (see the test's header for the colors):
#   qd_screen_framebuffer.sh <host path of the test program> x11 <display, for example :93>
#   qd_screen_framebuffer.sh <host path of the test program> wayland <WAYLAND_DISPLAY socket path> <XDG_RUNTIME_DIR>
# The display is Xvfb (with a window manager) or headless sway, as the skill scripts xvfb.sh and wayland.sh start them; the
# container must have been started for it (darling shutdown first). Needs import (ImageMagick) or grim, and python3 with
# PIL. A test program built for a later SDK (it prints NEWSDK) must leave the display without any of the bars.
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

wait_for "^\(OLDSDK\|NEWSDK\)"
if grep -q '^NEWSDK' "$out"; then
	sleep 1
	shoot "$shots/new.png"
else
	for n in 1 2 3 4 5 6 7; do
		if wait_for "^PHASE$n"; then
			sleep 1.2
			shoot "$shots/phase$n.png"
		fi
	done
fi
wait "$guest"
echo "guest rc=$?"
cat "$out"

python3 -I - "$shots" <<'PY'
import os, sys
from PIL import Image
shots = sys.argv[1]
R, G, B, Y = (255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 0)
expect = {1: [R, G, B, Y], 2: [R, G, B, Y], 3: [Y, B, G, R], 4: [R, G, B, Y], 5: [Y, R, G, B], 6: None, 7: [R, G, B, Y]}
bad = 0
if os.path.exists(shots + "/new.png"):
    im = Image.open(shots + "/new.png").convert("RGB")
    px = im.load()
    w, h = im.size
    left, top = (w - 800) // 2, (h - 100) // 2
    # a desktop may have its own colors: only a bar-sized block of one pure color is a failure
    block = sum(1 for y in range(top, top + 100) for x in range(left, left + 200) if px[x, y] == R)
    print("new SDK: %d red pixels where the first bar would be" % block)
    if block >= 200 * 100 * 0.9:
        print("FAIL: the program of a later SDK drew on the display"); bad += 1
    print("PASS qd_screen_framebuffer shots" if bad == 0 else "FAIL qd_screen_framebuffer shots")
    sys.exit(0)
for n, colors in expect.items():
    try:
        im = Image.open("%s/phase%d.png" % (shots, n)).convert("RGB")
    except Exception as e:
        print("FAIL: no screenshot of phase %d (%s)" % (n, e)); bad += 1; continue
    px = im.load()
    w, h = im.size
    left, top = (w - 800) // 2, (h - 100) // 2
    if colors is None:
        # the program's window covers the bars: none of the four colors is left in the bar area
        count = sum(1 for y in range(top, top + 100) for x in range(left, left + 800) if px[x, y] in (R, G, B, Y))
        ok = count < 800 * 100 * 0.1
        print("phase %d: %d bar-colored pixels under the window %s" % (n, count, "ok" if ok else "FAIL"))
        if not ok: bad += 1
        continue
    for i, color in enumerate(colors):
        count = sum(1 for y in range(top, top + 100) for x in range(left + i * 200, left + i * 200 + 200) if px[x, y] == color)
        ok = count >= 200 * 100 * 0.9
        print("phase %d bar %d color %s: %d pixels %s" % (n, i, color, count, "ok" if ok else "FAIL"))
        if not ok: bad += 1
print("PASS qd_screen_framebuffer shots" if bad == 0 else "FAIL qd_screen_framebuffer shots")
PY
grep -q '^PASS' "$out" || echo "FAIL qd_screen_framebuffer guest"
