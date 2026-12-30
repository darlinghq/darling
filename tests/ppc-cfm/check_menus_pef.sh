#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the MenuInfo record fixture (fixture_menus.h) through the installed LaunchCFMApp. Needs a Darling with DARLING_PPC, the `darling`
# command on PATH (DPREFIX set), and a window system, as check_mbar_pef.sh does.
#
#   check_menus_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
mkdir -p "$OUT/app"
"$MAKE" menus "$OUT/app/menus.pef"
# MENU 129 "Fruit" (Apples, Bananas) and MBAR 128, which lists it
python3 -B -I "$(dirname "$(realpath "$0")")/../m68k-classic/common/mkrsrc.py" "$OUT/app/menus.pef.rsrc" \
	"MENU:129=hex:00810000000000000000ffffffff054672756974064170706c6573000000000742616e616e61730000000000" "MBAR:128=hex:00010081" > /dev/null
if ! timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
	"/Volumes/SystemRoot$OUT/app/menus.pef" </dev/null > "$OUT/app/menus.bin" 2> "$OUT/app/err.txt"; then
	echo "FAIL: LaunchCFMApp exited with an error"; head -5 "$OUT/app/err.txt"; exit 1
fi
exec python3 -I - "$OUT/app/menus.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 96:
    print("FAIL: expected 96 bytes, got %d" % len(d)); sys.exit(1)
w = struct.unpack(">24I", d)
bad = []
def check(what, ok, got):
    if not ok:
        bad.append("%s (0x%08x)" % (what, got))
menu = w[0]
check("NewMenu gives a handle", menu != 0, menu)
check("the record has the menu's ID", w[1] >> 16 == 128, w[1])
check("enableFlags are all set", w[2] == 0xFFFFFFFF, w[2])
check("menuData starts with the title", w[3] == 0x04456469, w[3])
check("CalcMenuSize sets menuWidth and menuHeight", w[4] >> 16 > 0 and w[4] & 0xFFFF > 0, w[4])
check("CountMItems of 68K code takes the MenuHandle", w[20] == 2, w[20])
check("menuProc is a handle", w[5] != 0, w[5])
check("HGetState of menuProc succeeds", w[6] & 0xFFFF == 0, w[6])
check("an item disabled in the record is disabled", w[7] & 0xFF == 1 and w[8] & 0xFF == 0, (w[7] & 0xFF) << 8 | (w[8] & 0xFF))
check("a title written into the record is the menu's", w[9] == ord("n"), w[9])
check("GetMenuHandle gives the same handle", w[10] == menu, w[10])
check("the list of GetMenuBar has the handle", w[11] == menu, w[11])
check("SetMenuBar keeps the menu's items", w[12] & 0xFFFF == 2, w[12])
check("the list of GetNewMBar has a handle of its own", w[13] not in (0, menu), w[13])
check("its menu has two items", w[14] & 0xFFFF == 2, w[14])
check("GetControlPopupMenuHandle gives the MenuHandle set back", w[17] == menu, w[17])
check("the other menu works after DisposeMenu", w[18] & 0xFFFF == 2, w[18])
check("DisposeHandle of a MenuHandle disposes of the menu", w[19] & 0xFFFF == 0, w[19])
if bad:
    print("FAIL: menus"); [print("  " + l) for l in bad]; sys.exit(1)
print("PASS: menus")
PY
