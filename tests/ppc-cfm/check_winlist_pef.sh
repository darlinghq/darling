#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the window list fixture (fixture_winlist.h) through the installed LaunchCFMApp on both ppc cores: an application of InterfaceLib that follows
# nextWindow from the window that LMGetWindowList gives. Needs a Darling with DARLING_PPC, the `darling` command on PATH (DPREFIX set), and a
# window system: pass its environment, for example DISPLAY=:93, or DARLING_APPKIT_BACKEND=wayland WAYLAND_DISPLAY=... XDG_RUNTIME_DIR=... for
# Wayland.
#
#   check_winlist_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
if [[ -z ${DISPLAY:-}${WAYLAND_DISPLAY:-} ]]; then
	echo "SKIP: no window system"; exit 77
fi
mkdir -p "$OUT/app"
"$MAKE" winlist "$OUT/app/winlist.pef"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/app/winlist.pef" </dev/null > "$OUT/winlist_$core.bin" 2> "$OUT/winlist_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -5 "$OUT/winlist_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/winlist_$core.bin" <<'PY'
import struct, sys
CALLS, USER = 55, 1792
d = open(sys.argv[1], "rb").read()
if len(d) != USER + 4 * CALLS:
    print("expected %d bytes, got %d" % (USER + 4 * CALLS, len(d))); sys.exit(1)
def u32(at): return struct.unpack(">I", d[at:at + 4])[0]
def res(n): return u32(USER + 4 * n)
A, S, H, D, F = res(2), res(3), res(4), res(5), u32(220)  # own storage, the Window Manager's; the same hidden (D: a desk accessory's); floating
NAMES = {A: "A", S: "S", H: "H", D: "D", F: "F", 0: "end"}
def walk(i, head): return [res(head)] + [u32(576 + 172 * i + 16 - 4 * k + 144) for k in range(5)]
bad = 0
for what, got, wanted in (
        ("five different windows", len({A, S, H, D, F} - {0}), 5),
        ("the windows as they were made", walk(0, 9), [F, D, H, S, A, 0]),
        ("after BringToFront of a hidden window", walk(1, 19), [F, H, D, S, A, 0]),
        ("FrontWindow is the first visible one", res(25), S),
        ("after SendBehind", walk(2, 27), [F, D, S, A, H, 0]),
        ("after ShowWindow and SelectWindow", walk(3, 35), [F, H, D, S, A, 0]),
        ("FrontWindow is the selected one", res(41), H),
        ("after HideWindow all are in the list", (sorted(walk(4, 43)[:5]), walk(4, 43)[5]), (sorted([A, S, H, D, F]), 0)),
        ("the empty list", res(54), 0)):
    if got != wanted:
        show = lambda v: " ".join(NAMES.get(w, hex(w)) for w in v) if isinstance(v, list) else str(v)
        print("FAIL: %s: %s, not %s" % (what, show(got), show(wanted))); bad += 1
sys.exit(1 if bad else 0)
PY
	then echo "PASS: $core: the window list"
	else echo "FAIL: $core: unexpected output"; fail=1; fi
done
exit $fail
