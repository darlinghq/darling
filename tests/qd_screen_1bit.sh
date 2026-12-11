#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Runs the guest test qd_screen_1bit and photographs the display in each of its phases (see the test's header):
#   qd_screen_1bit.sh <host path of the test program> x11 <display, for example :93>
#   qd_screen_1bit.sh <host path of the test program> wayland <WAYLAND_DISPLAY socket path> <XDG_RUNTIME_DIR>
# The display is Xvfb (with a window manager) or headless sway, as the skill scripts xvfb.sh and wayland.sh start them; the
# container must have been started for it (darling shutdown first). Needs import (ImageMagick) or grim, and python3 with
# PIL. A test program built for a later SDK (it prints NEWSDK) is only run.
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
if ! grep -q '^NEWSDK' "$out"; then
	for n in 1 2; do
		if wait_for "^PHASE$n"; then
			sleep 1.2
			shoot "$shots/phase$n.png"
		fi
	done
fi
wait "$guest"
echo "guest rc=$?"
cat "$out"

python3 -I - "$shots" "$out" <<'PY'
import os, re, sys
from PIL import Image
shots, out = sys.argv[1], sys.argv[2]
if not os.path.exists(shots + "/phase1.png"):
    print("no screenshots (later SDK)" if "NEWSDK" in open(out).read() else "FAIL: no screenshots")
    sys.exit(0 if "NEWSDK" in open(out).read() else 1)
m = re.search(r"block (\d+) (\d+)", open(out).read())
if not m:
    print("FAIL: the program did not report the block"); sys.exit(1)
left, top = int(m.group(1)), int(m.group(2))
bad = 0
BLACK, WHITE = (0, 0, 0), (255, 255, 255)
for n in (1, 2):
    im = Image.open("%s/phase%d.png" % (shots, n)).convert("RGB")
    px = im.load()
    w, h = im.size
    # the display here may be larger or smaller than the one the program saw: the screenshot is of the display
    if n == 1:
        black = sum(1 for y in range(top, top + 100) for x in range(left, left + 200) if px[x, y] == BLACK)
        white = sum(1 for y in range(top - 50, top - 5) for x in range(left, left + 200) if px[x, y] == WHITE)
        ok = black >= 200 * 100 * 0.98 and white >= 200 * 45 * 0.98
        print("phase 1: %d black pixels in the block, %d white above it %s" % (black, white, "ok" if ok else "FAIL"))
        if not ok: bad += 1
    else:
        # 0x55 is white, black, white, black ... from the left: bit 7 is the leftmost pixel and 0 is white
        good = 0
        for y in range(top + 5, top + 95):
            for x in range(left, left + 200):
                want = WHITE if x % 2 == left % 2 else BLACK
                good += px[x, y] == want
        ok = good >= 200 * 90 * 0.98
        print("phase 2: %d of %d pixels as the 0x55 pattern says %s" % (good, 200 * 90, "ok" if ok else "FAIL"))
        if not ok: bad += 1
print("PASS qd_screen_1bit shots" if bad == 0 else "FAIL qd_screen_1bit shots")
sys.exit(bad != 0)
PY
rc=$?
grep -q '^PASS' "$out" || { echo "FAIL qd_screen_1bit guest"; exit 1; }
exit $rc
