#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the color table handle fixture ctab24: usage check_result.py RESULT [STATUS] [24|32].
GetCTable(130) gives the application's 'clut' 130 (4 entries, entry 1 red) and GetCTable(8) the standard table of 256 entries (Inside Macintosh:
Imaging With QuickDraw, "GetCTable"), each a new handle of the Memory Manager: GetHandleSize gives the size of the table (8 bytes and 8 for each
entry) with noErr, HGetState says it is not locked before HLock and locked after (bit 7 of the flags), SetHandleSize grows it by 16 bytes, and
DisposeCTable leaves MemErr noErr. For a program of 24-bit addressing the handle and its block are in the first 16 MiB (Inside Macintosh:
Memory, "Addressing Modes"): the handle's high byte is 0, and so is the stripped master pointer's. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path = sys.argv[1]
status = int(sys.argv[2]) if len(sys.argv) > 2 else 0
mode = sys.argv[3] if len(sys.argv) > 3 else "24"
bad = []
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 68:
    bad.append("the result record is %d bytes, not 68 (the application did not reach its end; exit status %d)" % (len(data), status))
else:
    magic, stage = struct.unpack(">4sH", data[:6])
    if magic != b"CTB1":
        bad.append("bad magic %r" % magic)
    if stage != 3:
        bad.append("the application stopped at stage %d of 3" % stage)
    for name, at, entries, red1 in (("GetCTable(130)", 6, 4, 0xFFFF), ("GetCTable(8)", 36, 256, None)):
        h, master, size, size_err, state, locked, ctsize, r1, grow_err, grown, disp_err = struct.unpack(">IIIhhhHHhIh", data[at:at + 30])
        want = 8 + 8 * entries
        if h == 0:
            bad.append("%s gave NIL" % name)
            continue
        if mode == "24" and (h >> 24 != 0 or (master & 0xFFFFFF) == 0):
            bad.append("%s: the handle 0x%08x or its master pointer 0x%08x is not in the 16 MiB a 24-bit program reaches" % (name, h, master))
        if size != want or size_err != 0:
            bad.append("%s: GetHandleSize gave %d with MemErr %d (want %d, 0)" % (name, size, size_err, want))
        if state & 0x80 or not locked & 0x80:
            bad.append("%s: HGetState gave 0x%02x before HLock and 0x%02x after (want bit 7 clear, then set)" % (name, state & 0xFF, locked & 0xFF))
        if ctsize != entries - 1:
            bad.append("%s: ctSize %d through the stripped master pointer (want %d)" % (name, ctsize, entries - 1))
        if red1 is not None and r1 != red1:
            bad.append("%s: entry 1's red is 0x%04x (want 0x%04x)" % (name, r1, red1))
        if grow_err != 0 or grown != want + 16:
            bad.append("%s: SetHandleSize to %d gave MemErr %d and the size %d" % (name, want + 16, grow_err, grown))
        if disp_err != 0:
            bad.append("%s: DisposeCTable left MemErr %d" % (name, disp_err))
if bad:
    print("FAIL: ctab24 (%s-bit)" % mode)
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: ctab24 (%s-bit: GetCTable handles are Memory Manager handles the program reaches)" % mode)
