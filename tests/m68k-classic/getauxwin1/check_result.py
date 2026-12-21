#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the getauxwin1 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 84:
    bad.append("the result record is %d bytes, not 84 (the application did not reach its end)" % len(data))
else:
    magic, window, result, _, handle, nxt, owner, ctab = struct.unpack(">4sLHHLLLL", data[:28])
    table = data[28:76]
    handle2, result2 = struct.unpack(">LH", data[76:82])
    if magic != b"GAW1":
        bad.append("bad magic %r" % magic)
    if window == 0:
        bad.append("NewCWindow gave NIL")
    if result != 0 or result2 != 0:
        bad.append("GetAuxWin gave %d and %d for a window with no color table of its own, not FALSE (0)" % (result, result2))
    if handle == 0 or handle != handle2:
        bad.append("the handles of the two calls are 0x%08x and 0x%08x, not one non-NIL handle" % (handle, handle2))
    if nxt != 0 or owner != 0:
        bad.append("the default record has awNext 0x%08x and awOwner 0x%08x, not NIL" % (nxt, owner))
    if ctab == 0:
        bad.append("awCTable of the default record is NIL")
    else:
        seed, flags, size = struct.unpack(">LHH", table[:8])
        if size != 4:
            bad.append("the color table has ctSize %d, not 4 (five entries)" % size)
        for i in range(5):
            value, r, g, b = struct.unpack(">HHHH", table[8 + 8 * i:16 + 8 * i])
            if value != i or not (r == g == b):
                bad.append("color table entry %d is value %d rgb %04x %04x %04x" % (i, value, r, g, b))
if bad:
    print("FAIL: getauxwin1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: getauxwin1")
