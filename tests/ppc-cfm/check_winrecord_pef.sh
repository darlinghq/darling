#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the window record fixture (fixture_winrecord.h) through the installed LaunchCFMApp on both ppc cores: an application of InterfaceLib whose
# windows and dialogs are in storage of its own. Needs a Darling with DARLING_PPC, the `darling` command on PATH (DPREFIX set), and a window
# system: pass its environment, for example DISPLAY=:93, or DARLING_APPKIT_BACKEND=wayland WAYLAND_DISPLAY=... XDG_RUNTIME_DIR=... for Wayland.
#
#   check_winrecord_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
if [[ -z ${DISPLAY:-}${WAYLAND_DISPLAY:-} ]]; then
	echo "SKIP: no window system"; exit 77
fi
mkdir -p "$OUT/app"
"$MAKE" winrecord "$OUT/app/winrecord.pef"
# WIND 128: bounds 200, 60, 300, 260, documentProc, visible, a close box, refCon 0x77. DLOG 128: bounds 60, 300, 200, 500, dBoxProc, visible, refCon
# 0x78, DITL 128: an OK button
python3 -B -I "$(dirname "$(realpath "$0")")/../m68k-classic/common/mkrsrc.py" "$OUT/app/winrecord.pef.rsrc" \
	"WIND:128=hex:00c8003c012c01040000010001000000007704546573740000" \
	"DLOG:128=hex:003c012c00c801f4000101000000000000780080045465737400" \
	"DITL:128=hex:000000000000006400140078005a04024f4b" > /dev/null
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/app/winrecord.pef" </dev/null > "$OUT/winrecord_$core.bin" 2> "$OUT/winrecord_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -5 "$OUT/winrecord_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/winrecord_$core.bin" <<'PY'
import struct, sys
CALLS, USER = 69, 1792
d = open(sys.argv[1], "rb").read()
if len(d) != USER + 4 * CALLS:
    print("expected %d bytes, got %d" % (USER + 4 * CALLS, len(d))); sys.exit(1)
def u32(at): return struct.unpack(">I", d[at:at + 4])[0]
def u16(at): return struct.unpack(">H", d[at:at + 2])[0]
def res(n): return u32(USER + 4 * n)
def rgb(at): return struct.unpack(">3H", d[at:at + 6])
def rect(at): return struct.unpack(">4h", d[at:at + 8])
base = u32(1224)
A, B, D = base + 248, base + 408, base + 568
N = res(14)
SA, SB, SD, N1, N2 = 740, 896, 1052, 1472, 1628
BLACK, WHITE = (0, 0, 0), (0xFFFF,) * 3
checks = [
    ("NewCWindow gives the storage", res(3) == A),
    ("FrontWindow is the storage", res(4) == A),
    ("LMGetWindowList is the storage", res(5) == A),
    ("WindowList in low memory is the storage", u32(1252) == D),
    ("GetPort gives the storage", u32(1244) == A),
    ("GetGWorld gives the storage", u32(1452) == A),
    ("portRect in the storage", rect(SA + 16) == (0, 0, 100, 200)),
    ("visRgn and clipRgn in the storage", u32(SA + 24) != 0 and u32(SA + 28) != 0),
    ("windowKind is userKind", u16(SA + 108) == 8),
    ("visible and hilited", d[SA + 110] == 1 and d[SA + 111] == 1),
    ("goAwayFlag", d[SA + 112] == 1),
    ("strucRgn, contRgn, updateRgn", 0 not in (u32(SA + 114), u32(SA + 118), u32(SA + 122))),
    ("titleHandle", u32(SA + 134) != 0),
    ("refCon", u32(SA + 152) == 0x1234),
    ("NewWindow gives the storage", res(11) == B),
    ("a refCon that is the storage stays it", res(12) == B and u32(SB + 152) == B),
    ("nextWindow in the storage is the storage behind", u32(SB + 144) == A),
    ("a window without storage is not in the program's data", N != 0 and not base <= N < base + USER),
    ("FrontWindow is the window without storage", res(15) == N),
    ("nextWindow of the window without storage is a storage", u32(N1 + 144) == B),
    ("FindWindow finds the storage", res(18) & 0xFFFF == 3 and u32(1248) == B),
    ("a refCon written into the storage is GetWRefCon's", res(21) == 0x0BADCAFE),
    ("a pen location written into the storage is GetPen's", u32(1256) == (10 << 16 | 20)),
    ("MoveTo changes the pen location in the storage", u32(1432) == (40 << 16 | 30)),
    ("the clipping region of the record holds", rgb(1260) == BLACK and rgb(1266) == WHITE),
    ("CopyBits to the portBits of the storage draws in the window", rgb(1272) == BLACK),
    ("the message of an update event is the storage", res(34) & 0xFF == 1 and u16(1296) == 6 and u32(1298) == A),
    ("CloseWindow leaves the storage to the program", u32(1444) == B),
    ("nextWindow follows a closed window", u32(N2 + 144) == A),
    ("FrontWindow after the others are gone", res(41) == A and res(45) == A),
    ("GetNewWindow gives the storage, used again", res(42) == B and res(43) == 0x77),
    ("NewDialog gives the storage", res(47) == D),
    ("FrontWindow is the dialog's storage", res(50) == D),
    ("windowKind is dialogKind", u16(SD + 108) == 2),
    ("items in the storage", u32(SD + 156) != 0),
    ("editField is -1 and aDefItem 1", u16(SD + 164) == 0xFFFF and u16(SD + 168) == 1),
    ("GetDialogItem of the storage", u16(1370) == 4 and u32(1372) != 0 and rect(1376) == (100, 20, 120, 90)),
    ("IsDialogEvent of an event that names the storage", res(54) & 0xFF == 1),
    ("the user item procedure gets the storage", u32(1388) == D),
    ("the event filter gets the storage", u32(1392) == D),
    ("the activate event of the filter names a storage", u32(1396) in (A, D)),
    ("ModalDialog gives the item of the filter", u16(1368) == 1),
    ("a refCon that the filter wrote is GetWRefCon's", res(59) == 0x55AA),
    ("FrontWindow after CloseDialog", res(61) == A),
    ("GetNewDialog gives the storage, used again", res(62) == D and res(63) == 0x78),
    ("windowKind written into the storage stays", u16(1440) == 20),
    ("no window is left", res(67) == 0 and res(68) == 0),
]
bad = 0
for what, ok in checks:
    if not ok:
        print("FAIL: " + what); bad += 1
sys.exit(1 if bad else 0)
PY
	then echo "PASS: $core: windows and dialogs in storage of the program"
	else echo "FAIL: $core: unexpected output"; fail=1; fi
done
exit $fail
