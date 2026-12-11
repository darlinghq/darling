#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the region-handle fixture (rgn1): usage check_result.py RESULT EXIT_STATUS.
Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 44:
    bad.append("the result record is %d bytes, not 44 (the application did not reach its end)" % len(data))
else:
    magic, flags, size, bbox, row4, row3, bbox2, row6a, row6b, state = struct.unpack(">4sHH8sII8sIIH", data[:42])
    if magic != b"RGN1":
        bad.append("bad magic %r" % magic)
    if flags != 0x07:
        bad.append("flags 0x%04x, want 0x0007 (a handle, the lock bit set by BSET survived PaintRgn, BCLR cleared it)" % flags)
    if size != 10:
        bad.append("rgnSize read through the handle is %d, not 10" % size)
    if struct.unpack(">4h", bbox) != (4, 8, 20, 40):
        bad.append("rgnBBox after RectRgn is %r, not (4, 8, 20, 40)" % (struct.unpack(">4h", bbox),))
    if row4 != 0x00FFFFFF:
        bad.append("row 4 of the image is 0x%08x after PaintRgn with the lock bit set, not 0x00FFFFFF" % row4)
    if row3 != 0:
        bad.append("row 3 of the image is 0x%08x, outside the region, not 0" % row3)
    if struct.unpack(">4h", bbox2) != (6, 24, 22, 56):
        bad.append("rgnBBox after OffsetRgn(16, 2) is %r, not (6, 24, 22, 56)" % (struct.unpack(">4h", bbox2),))
    if (row6a, row6b) != (0x00FFFFFF, 0xFFFFFF00):
        bad.append("row 6 of the image is 0x%08x%08x after the second PaintRgn, not 0x00FFFFFFFFFFFF00 (the first painting is still there)" % (row6a, row6b))
    if state & 0x80 == 0:
        bad.append("HGetState is 0x%02x for a handle locked with BSET: the lock bit is not in it" % (state & 0xFF))
if bad:
    print("FAIL: rgn1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: rgn1")
