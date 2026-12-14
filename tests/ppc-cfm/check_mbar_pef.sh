#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the menu bar height fixture (fixture_mbar.h) through the installed LaunchCFMApp: a PEF application hides the menu bar with
# LMSetMBarHeight(0) and GetMBarHeight must then answer 0, and after LMSetMBarHeight(20) the height of a shown bar. Needs a Darling with
# DARLING_PPC, the `darling` command on PATH (DPREFIX set), and a window system: pass its environment, for example DISPLAY=:93, or
# DARLING_APPKIT_BACKEND=wayland WAYLAND_DISPLAY=... XDG_RUNTIME_DIR=... for Wayland.
#
#   check_mbar_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
mkdir -p "$OUT/app"
"$MAKE" mbar "$OUT/app/mbar.pef"
if ! timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
	"/Volumes/SystemRoot$OUT/app/mbar.pef" </dev/null > "$OUT/app/heights.bin" 2> "$OUT/app/err.txt"; then
	echo "FAIL: LaunchCFMApp exited with an error"; head -3 "$OUT/app/err.txt"; exit 1
fi
exec python3 -I - "$OUT/app/heights.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 8:
    print("FAIL: expected 8 bytes, got %d" % len(d)); sys.exit(1)
hidden, shown = (v & 0xFFFF for v in struct.unpack(">2I", d))
bad = []
if hidden != 0:
    bad.append("GetMBarHeight is %d after LMSetMBarHeight(0), not 0 (the menu bar is hidden)" % hidden)
if shown == 0 or shown > 64:
    bad.append("GetMBarHeight is %d after LMSetMBarHeight(20), not the height of a shown menu bar" % shown)
if bad:
    print("FAIL: mbar"); [print("  " + l) for l in bad]; sys.exit(1)
print("PASS: mbar (hidden %d, shown %d)" % (hidden, shown))
PY
