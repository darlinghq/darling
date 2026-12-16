#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the screen mode fixture (fixture_screenmode.h) through the installed LaunchCFMApp three times: with no resource file (no SIZE
# resource), with a SIZE resource whose flags lack acceptSuspendResumeEvents (bit 14), and with one that has it. The first two get the
# classic screen, 640 by 480 for a PowerPC application, as qd.screenBits.bounds; the third the screen of an application with windows of the
# window system (Inside Macintosh: Processes, the SIZE resource: an application that sets the flag shares the screen with the others), which
# has the same default size: that the mode differs is checked by test_classic_screen, this checks the size every case sees. The user's defaults must not set ClassicScreen in the domain
# org.darlinghq.classic. Needs a Darling with DARLING_PPC, the `darling` command on PATH (DPREFIX set), and a window system: pass its
# environment, for example DISPLAY=:93, or DARLING_APPKIT_BACKEND=wayland WAYLAND_DISPLAY=... XDG_RUNTIME_DIR=... for Wayland.
#
#   check_screen_mode_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
HERE=$(dirname "$(realpath "$0")")
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
fail=0
for case in nosize clear set; do
	mkdir -p "$OUT/$case"
	"$MAKE" screenmode "$OUT/$case/screenmode.pef"
	rm -f "$OUT/$case/screenmode.pef.rsrc"
	# SIZE -1: the flags, a 512 KB preferred and a 384 KB minimum partition (is32BitCompatible, bit 7, set in both)
	case $case in
		clear) python3 -B -I "$HERE/../m68k-classic/common/mkrsrc.py" "$OUT/$case/screenmode.pef.rsrc" "SIZE:-1=hex:00800008000000060000" ;;
		set) python3 -B -I "$HERE/../m68k-classic/common/mkrsrc.py" "$OUT/$case/screenmode.pef.rsrc" "SIZE:-1=hex:40800008000000060000" ;;
	esac
	if ! timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/$case/screenmode.pef" </dev/null > "$OUT/$case/bounds.bin" 2> "$OUT/$case/err.txt"; then
		echo "FAIL: $case: LaunchCFMApp exited with an error"; head -3 "$OUT/$case/err.txt"; fail=1; continue
	fi
	if python3 -I - "$OUT/$case/bounds.bin" "$case" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 8:
    print("FAIL: %s: expected 8 bytes, got %d" % (sys.argv[2], len(d))); sys.exit(1)
top, left, bottom, right = struct.unpack(">4h", d)
if (top, left, bottom, right) != (0, 0, 480, 640):
    print("FAIL: %s: qd.screenBits.bounds is (%d, %d, %d, %d), not (0, 0, 480, 640)" % (sys.argv[2], top, left, bottom, right))
    sys.exit(1)
print("PASS: %s: qd.screenBits.bounds is (%d, %d, %d, %d)" % (sys.argv[2], top, left, bottom, right))
PY
	then :; else fail=1; fi
done
exit $fail
