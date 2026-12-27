#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# The remembered screen depth of a PowerPC application (classic_screen.h, GUESS S1): runs the fixture of fixture_depthkeep.h, which switches
# the screen to 8 bits and puts the depth back, through the installed LaunchCFMApp repeatedly. The first launch finds the display's 32
# bits, the next one 8, a setting of the user wins, and a program whose creator is '????' is not remembered. The settings are written into the
# domain org.darlinghq.classic of the guest's user for the run and removed afterwards; ClassicScreenDepth must not be set there. Needs a
# Darling with DARLING_PPC, the `darling` command on PATH (DPREFIX set), and a window system: pass its environment, for example
# DISPLAY=:93, or DARLING_APPKIT_BACKEND=wayland WAYLAND_DISPLAY=... XDG_RUNTIME_DIR=... for Wayland.
#
#   check_depthkeep_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
HERE=$(dirname "$(realpath "$0")")
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
DOMAIN=org.darlinghq.classic
fail=0
forget() {
	for key in ClassicRememberedDepth.DKPP ClassicScreenDepth.DKPP; do
		darling shell defaults delete $DOMAIN $key > /dev/null 2>&1 || true
	done
}
# launch DIR LABEL FOUND NOTE [NAME=value ...]
launch() {
	local dir=$1 label=$2 found=$3 note=$4
	shift 4
	if ! timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$dir/depthkeep.pef" </dev/null > "$dir/record.bin" 2> "$dir/err.txt"; then
		echo "FAIL: $label: LaunchCFMApp exited with an error"; head -3 "$dir/err.txt"; fail=1; return
	fi
	python3 -I - "$dir/record.bin" "$dir/err.txt" "$label" "$found" "$note" <<'PY' || fail=1
import struct, sys
d = open(sys.argv[1], "rb").read()
noted = "it switched to that depth when it ran before" in open(sys.argv[2], errors="replace").read()
label, found, note = sys.argv[3], int(sys.argv[4]), sys.argv[5] == "yes"
if len(d) != 10:
    print("FAIL: %s: expected 10 bytes, got %d" % (label, len(d))); sys.exit(1)
got, want = struct.unpack(">HHHhh", d), (found, 8, found, 0, 0)
if got != want or noted != note:
    print("FAIL: %s: depths found, switched, restored and SetDepth's results %r, not %r; remembered in the launcher's line: %r" % (label, got, want, noted))
    sys.exit(1)
print("PASS: %s" % label)
PY
}
# the bundle's owner is the creator code: 'DKPP', and '????'
for app in own query; do
	mkdir -p "$OUT/$app"
	"$MAKE" depthkeep "$OUT/$app/depthkeep.pef"
done
python3 -B -I "$HERE/../m68k-classic/common/mkrsrc.py" "$OUT/own/depthkeep.pef.rsrc" "BNDL:128=hex:444B50500000FFFF"
python3 -B -I "$HERE/../m68k-classic/common/mkrsrc.py" "$OUT/query/depthkeep.pef.rsrc" "BNDL:128=hex:3F3F3F3F0000FFFF"
darling shell true > /dev/null 2>&1 || sleep 3
forget
launch "$OUT/own" "first launch: the display's depth" 32 no "$@"
launch "$OUT/own" "second launch: the depth that it switched to" 8 yes "$@"
launch "$OUT/own" "third launch: still that depth" 8 yes "$@"
darling shell defaults write $DOMAIN ClassicScreenDepth.DKPP -string 16 > /dev/null 2>&1
launch "$OUT/own" "a setting wins over the remembered depth" 16 no "$@"
forget
launch "$OUT/own" "forgotten: the display's depth again" 32 no "$@"
forget
launch "$OUT/query" "creator ????, first launch" 32 no "$@"
launch "$OUT/query" "creator ????, second launch: nothing is remembered" 32 no "$@"
exit $fail
