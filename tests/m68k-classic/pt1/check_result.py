#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the point fixture (pt1): usage check_result.py RESULT EXIT_STATUS.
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
if len(data) != 32:
    bad.append("the result record is %d bytes, not 32 (the application did not reach its end)" % len(data))
else:
    magic, stage = struct.unpack(">4sH", data[:6])
    # a Point is v then h; the record fields: SET at 8, ADD at 12, SUB at 16, EQ at 20
    set_v, set_h = struct.unpack(">2h", data[8:12])
    add_v, add_h = struct.unpack(">2h", data[12:16])
    sub_v, sub_h = struct.unpack(">2h", data[16:20])
    eq_same, eq_diff = data[20], data[21]
    angles = struct.unpack(">5h", data[22:32])
    if magic != b"PT1 ":
        bad.append("bad magic %r" % magic)
    if (set_h, set_v) != (40, -7):
        bad.append("SetPt(pt, 40, -7) left (h, v) = (%d, %d)" % (set_h, set_v))
    if (add_h, add_v) != (11, 22):
        bad.append("AddPt((1, 2), (10, 20)) gave (h, v) = (%d, %d), not (11, 22)" % (add_h, add_v))
    if (sub_h, sub_v) != (9, 18):
        bad.append("SubPt((1, 2), (10, 20)) gave (h, v) = (%d, %d), not (9, 18)" % (sub_h, sub_v))
    if eq_same != 1 or eq_diff != 0:
        bad.append("EqualPt gave %d for equal points and %d for different ones, not 1 and 0" % (eq_same, eq_diff))
    if angles != (0, 90, 180, 270, 45):
        bad.append("PtToAngle gave %r, expected (0, 90, 180, 270, 45)" % (angles,))
    if stage != 5:
        bad.append("the last check reached is %d, not 5" % stage)
if bad:
    print("FAIL: pt1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: pt1")
