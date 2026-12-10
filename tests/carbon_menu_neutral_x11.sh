#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Runs carbon_menus_gui in its "external" form on X11, presses the title File of the menu bar and checks the pixels of
# the pull-down menu under it: the menu is drawn in neutral greys (a light background and dark text), so every pixel of
# the opened menu must have equal red, green and blue (within a small tolerance). A wrong byte order in the upload of the
# menu bitmap tints the menu (blue in a big-endian program).
#
#   carbon_menu_neutral_x11.sh <host path of the carbon_menus_gui program, any slice> <display, for example :93>
#
# The display must have a window manager (xfwm4); xdotool, ImageMagick (import) and python3 with PIL must be installed.
set -u
test=$1
display=${2:-:93}
work=$(mktemp -d)
out=$work/out
cleanup() { rm -f "$out" "$work/menu.png"; rmdir "$work"; }
trap cleanup EXIT

timeout -s KILL 90 darling shell env DISPLAY=$display "/Volumes/SystemRoot$test" external </dev/null > "$out" 2>&1 &
guest=$!
for i in $(seq 300); do grep -q '^READY' "$out" && break; sleep 0.2; done
grep -q '^READY' "$out" || { echo "FAIL: the test never became ready"; cat "$out"; kill -9 $guest 2>/dev/null; exit 1; }
read -r x y < <(sed -n "s/.*title File at \([0-9]*\),\([0-9]*\);.*/\1 \2/p" "$out" | head -1)
DISPLAY=$display xdotool mousemove "$x" "$y"
sleep 0.3
DISPLAY=$display xdotool mousedown 1
sleep 1.5
DISPLAY=$display import -window root "$work/menu.png"
DISPLAY=$display xdotool mouseup 1
sleep 0.5
python3 -I - "$work/menu.png" <<"PY"
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert("RGB")
# the pull-down menu, under the menu bar (22 points high), within the least width of a menu (80 points)
region = im.crop((6, 30, 70, 60))
pixels = list(region.getdata())
bad = sum(1 for r, g, b in pixels if max(r, g, b) - min(r, g, b) > 6)
print("non-neutral pixels in the menu: %d of %d" % (bad, len(pixels)))
sys.exit(0 if bad == 0 else 1)
PY
rc=$?
kill -9 $guest 2>/dev/null
[ $rc = 0 ] && echo "PASS carbon_menu_neutral_x11" || echo "FAIL carbon_menu_neutral_x11"
exit $rc
