#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the menu definition fixture (mdef1): usage check_result.py WORK [input].
WORK has MDEF1.m1 and MDEF1.m2 (see code1.s); with "input" the mouse pressed on the menu's title and let go on its second item.
Prints PASS or FAIL lines and exits 0 or 1."""
import os
import struct
import sys

work = sys.argv[1]
with_input = "input" in sys.argv[2:]
disabled = "disabled" in sys.argv[2:]
RECORD = 46
bad = []
try:
    data = open(os.path.join(work, "MDEF1.m2"), "rb").read()
except OSError:
    data = b""
if len(data) < RECORD:
    print("FAIL: mdef1\n  MDEF1.m2 is %d bytes (the application did not get that far)" % len(data))
    sys.exit(1)
(magic, stage, new_w, new_h, new_sizes, get_proc, get_w, get_h, sizes, draws, chooses) = struct.unpack(">4s10H", data[:24])
rect = struct.unpack(">4h", data[24:32])
port_ok, pix1, pix2, choose_max = struct.unpack(">4H", data[32:40])
select, downs = struct.unpack(">IH", data[40:46])
if magic != b"MDF1" or stage != 5:
    bad.append("bad magic %r or stage %d, not 5 (1: NewMenu and CalcMenuSize, 2: GetMenu, 3: the menu bar, 4: MenuSelect)"
               % (magic, stage))
if (new_w, new_h, new_sizes) != (64, 48, 1):
    bad.append("menuProc := the 'MDEF' 128 handle, CalcMenuSize: size %dx%d after %d size messages, not 64x48 after 1"
               % (new_w, new_h, new_sizes))
if get_proc != 1 or (get_w, get_h) != (64, 48):
    bad.append("GetMenu(129) whose 'MENU' names 'MDEF' 128: menuProc is its handle: %s; size %dx%d, not 64x48"
               % ("yes" if get_proc else "no", get_w, get_h))
if with_input:
    want = 0 if disabled else (128 << 16 | 2)
    if downs != 1 or select != want:
        bad.append("MenuSelect gave 0x%08X after %d mouse-downs in the menu bar, not 0x%08X" % (select, downs, want))
    if draws < 1:
        bad.append("the definition got no draw message")
    else:
        if rect[2] - rect[0] != 48 or rect[3] - rect[1] != 64:
            bad.append("the draw message's menuRect (%d, %d, %d, %d) is not 64x48" % rect)
        if port_ok != 1:
            bad.append("at the draw message thePort's portRect does not hold menuRect (the port's coordinates are not global ones)")
        if (pix1, pix2) != (1, 0) and not disabled:
            bad.append("GetPixel in the definition's port: the painted first item is %s, the erased second item %s (not black, white)"
                       % ("black" if pix1 else "white", "black" if pix2 else "white"))
    if choose_max != 2 and not disabled:
        bad.append("the choose messages (%d) found item %d at most, not 2" % (chooses, choose_max))
if bad:
    print("FAIL: mdef1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: mdef1 (%d size, %d draw, %d choose messages)" % (sizes, draws, chooses))
