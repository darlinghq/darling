#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the control record fixture (fixture_ctlrecord.h) through the installed LaunchCFMApp on both ppc cores: an application of InterfaceLib that
# reads and writes the records of its controls, and reads those of its text, its list and its dialog items. Needs a Darling with DARLING_PPC, the
# `darling` command on PATH (DPREFIX set), and a window system: pass its environment, for example DISPLAY=:93, or DARLING_APPKIT_BACKEND=wayland
# WAYLAND_DISPLAY=... XDG_RUNTIME_DIR=... for Wayland.
#
#   check_ctlrecord_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
if [[ -z ${DISPLAY:-}${WAYLAND_DISPLAY:-} ]]; then
	echo "SKIP: no window system"; exit 77
fi
mkdir -p "$OUT/app"
"$MAKE" ctlrecord "$OUT/app/ctlrecord.pef"
# DLOG 128: bounds 60, 400, 200, 600, dBoxProc, visible, refCon 0x78, DITL 128: an OK button (100, 20, 120, 90) and an edit text (10, 10, 26, 150)
python3 -B -I "$(dirname "$(realpath "$0")")/../m68k-classic/common/mkrsrc.py" "$OUT/app/ctlrecord.pef.rsrc" \
	"DLOG:128=hex:003c019000c80258000101000000000000780080045465737400" \
	"DITL:128=hex:000100000000006400140078005a04024f4b00000000000a000a001a0096100454657874" > /dev/null
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/app/ctlrecord.pef" </dev/null > "$OUT/ctlrecord_$core.bin" 2> "$OUT/ctlrecord_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -5 "$OUT/ctlrecord_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/ctlrecord_$core.bin" <<'PY'
import struct, sys
CALLS, USER = 81, 1792
d = open(sys.argv[1], "rb").read()
if len(d) != USER + 4 * CALLS:
    print("expected %d bytes, got %d" % (USER + 4 * CALLS, len(d))); sys.exit(1)
def u32(at): return struct.unpack(">I", d[at:at + 4])[0]
def u16(at): return struct.unpack(">H", d[at:at + 2])[0]
def res(n): return u32(USER + 4 * n)
def rgb(at): return struct.unpack(">3H", d[at:at + 6])
def rect(at): return struct.unpack(">4h", d[at:at + 8])
# nextControl, contrlOwner, contrlRect, contrlVis, contrlHilite, contrlValue, contrlMin, contrlMax, contrlDefProc, contrlData, contrlAction, contrlRfCon
class Control:
    def __init__(self, at):
        self.next, self.owner = u32(at), u32(at + 4)
        self.rect, self.vis, self.hilite = rect(at + 8), d[at + 16], d[at + 17]
        self.value, self.min, self.max = struct.unpack(">3h", d[at + 18:at + 24])
        self.ref = u32(at + 36)
base = u32(860)
A, D = base + 248, base + 408
c1, c2 = res(5), res(6)
first, first2, first3, second, second2, button = (Control(at) for at in (580, 620, 660, 700, 740, 1372))
updates = [u32(880 + 4 * i) for i in range(min(u32(872), 8))]
MEM_WZ = 0xFF91  # memWZErr, -111
checks = [
    ("NewControl gives a handle of a record", 0 not in (c1, c2, u32(820), u32(824))),
    ("contrlRect, contrlVis and contrlHilite", first.rect == (10, 12, 30, 90) and first.vis == 255 and first.hilite == 0),
    ("contrlValue, contrlMin, contrlMax and contrlRfCon", (first.value, first.min, first.max, first.ref) == (0, 0, 1, 0x12345678)),
    ("the same of the second control", second.rect == (40, 12, 56, 200) and (second.value, second.min, second.max, second.ref) == (5, 0, 10, 7)),
    ("contrlOwner is the window's storage", first.owner == A and second.owner == A),
    ("controlList is the newest control", u32(832) == c2),
    ("nextControl is the control made before, NIL at the end", second.next == c1 and first.next == 0),
    ("contrlValue and contrlRfCon that the program wrote", res(18) & 0xFFFF == 1 and res(19) == 0x0BADCAFE),
    ("a control whose contrlVis the program cleared is not found", res(20) & 0xFFFF == 0),
    ("ShowControl of it, at the contrlRect that the program wrote", first2.vis == 255 and first2.rect == (65, 15, 85, 95)),
    ("FindControl there", res(23) & 0xFFFF == 11 and u32(844) == c1),
    ("MoveControl, SetControlValue, HiliteControl and HideControl in the record",
        first3.rect == (80, 30, 100, 110) and (first3.value, first3.hilite, first3.vis) == (0, 255, 0)),
    ("SetControlMaximum in the record", (second2.value, second2.max) == (3, 3)),
    ("controlList after DisposeControl", u32(836) == c1 and u32(840) == 0),
    ("inPort of an edit record is the window's storage", u32(912 + 82) == A),
    ("TEUpdate draws in the window", rgb(1104) == (0, 0, 0) and rgb(1112) == (0xFFFF,) * 3),
    ("port of a list record is the window's storage", u32(1088 + 8) == A),
    ("GetNewDialog gives the storage", res(48) == D),
    ("inPort of the dialog's edit record is its storage", u32(1000 + 82) == D),
    ("the item list of the dialog", u32(1120 + 156) != 0 and u16(1292) == 1),
    ("the control and the text in the item list", (u32(1294), u32(1294 + 16)) == (u32(1356), u32(1368)) and 0 not in (u32(1356), u32(1368))),
    ("rectangles and types in the item list", rect(1298) == (100, 20, 120, 90) and d[1306] == 4 and rect(1314) == (10, 10, 26, 150) and d[1322] == 16),
    ("the button is the only control of the dialog", u32(1120 + 140) == u32(1356) and button.next == 0),
    ("contrlOwner of the button is the dialog's storage", button.owner == D),
    ("the event filter gets the update events of the dialog and of the window behind it", A in updates and D in updates),
    ("ModalDialog gives the item of the filter", u16(1444) == 9 and u32(876) < 200),
    ("a window that nobody updated gets its update event after the dialog", res(61) & 0xFF == 1 and u16(1412) == 6 and u32(1414) == A),
    ("and none once it is updated", res(64) & 0xFF == 0),
    ("CloseWindow leaves the program's block", res(67) == res(66) and res(69) == 156),
    ("DisposeWindow releases it", res(70) == res(66) and res(72) & 0xFFFF == 0 and res(73) == 0 and res(74) & 0xFFFF == MEM_WZ),
    ("and so does DisposeDialog", res(76) == res(75) and res(78) == 0),
    ("no window is left", res(80) == 0),
]
bad = 0
for what, ok in checks:
    if not ok:
        print("FAIL: " + what); bad += 1
sys.exit(1 if bad else 0)
PY
	then echo "PASS: $core: the records of controls, texts, lists and dialog items"
	else echo "FAIL: $core: unexpected output"; fail=1; fi
done
exit $fail
