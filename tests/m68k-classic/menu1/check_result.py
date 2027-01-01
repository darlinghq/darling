#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the MenuInfo fixture (menu1): usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines
and exits 0 or 1. enableFlags: bit 0 the menu, bit n item n (Inside Macintosh: Macintosh Toolbox Essentials, Menu Records)."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 48:
    bad.append("the result record is %d bytes, not 48 (the application did not reach its end)" % len(data))
else:
    magic, mid, count, f0, f_dis2, f_clr3, f_en2, mark, text_ok, icon, handle_eq, id2_eq, title_ok, flash, hstate, items_ok = struct.unpack(
        ">4sHHIIIIHHHHHHHHH", data[:42])
    (style, cmd) = struct.unpack(">HH", data[42:46])
    if magic != b"MEN1":
        bad.append("bad magic %r" % magic)
    if mid != 128:
        bad.append("menuID read through the handle is %d, not 128" % mid)
    if count != 3:
        bad.append("CountMItems is %d, not 3" % count)
    if f0 != 0xFFFFFFFF:
        bad.append("enableFlags of a new menu with three enabled items is 0x%08x, not 0xFFFFFFFF" % f0)
    if f_dis2 != 0xFFFFFFFB:
        bad.append("after DisableItem(menu, 2) enableFlags is 0x%08x, not 0xFFFFFFFB (bit 2 clear)" % f_dis2)
    if f_clr3 != 0xFFFFFFF3:
        bad.append("after the program cleared bit 3 itself, enableFlags is 0x%08x, not 0xFFFFFFF3 (the record is pushed to the menu)" % f_clr3)
    if f_en2 != 0xFFFFFFF7:
        bad.append("after EnableItem(menu, 2) enableFlags is 0x%08x, not 0xFFFFFFF7 (bit 2 set, bit 3 still clear)" % f_en2)
    # the VAR results are words with the value in the low byte; each variable held 0x5555 before the call
    for trap, got, want in (("GetItemMark after CheckItem", mark, 0x12), ("GetItemStyle of a plain item", style, 0),
                            ("GetItemCmd of an item with the key K", cmd, ord("K"))):
        if got != want:
            bad.append("%s is 0x%04x, not 0x%04x" % (trap, got, want))
    if text_ok != 1:
        bad.append("GetItem after SetItem did not give the new text")
    if icon != 5:
        bad.append("GetItemIcon after SetItemIcon(menu, 1, 5) is %d" % icon)
    if handle_eq != 1:
        bad.append("GetMHandle(128) is not the handle NewMenu returned")
    if id2_eq != 1:
        bad.append("after the program set menuID in the record, GetMHandle(129) does not find the menu")
    if title_ok != 1:
        bad.append("menuData of the record is not the title")
    if hstate != 0xC0:
        bad.append("HGetState of a handle after HPurge and HLock is 0x%02x, not 0xC0 (the purgeable and the lock bit)" % hstate)
    if items_ok != 1:
        bad.append("menuData does not list the items (text, icon, keyboard equivalent, mark, style) and the closing zero")
    if flash != 3:
        bad.append("MenuFlash after SetMenuFlash(3) is %d" % flash)
if bad:
    print("FAIL: menu1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: menu1")
