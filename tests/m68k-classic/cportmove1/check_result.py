#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the moved color port fixture (cportmove1): usage check_result.py RESULT EXIT_STATUS [MODEL]. Prints PASS
or FAIL lines and exits 0 or 1. The model is only named in the messages."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
LEFT, TOP = 48, 74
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
    magic, btop, bleft, prtop, prleft, depth, inwhite, inblack, orgbefore, orgafter, done = struct.unpack(">4s5h4LH", data[:32])
    for ok, msg in (
        (magic == b"CPM1", "bad magic %r" % magic),
        (done == 1, "the program did not reach its end"),
        ((btop, bleft) == (-TOP, -LEFT), "portPixMap^^.bounds starts at (%d, %d), not (%d, %d), after MovePortTo" % (btop, bleft, -TOP, -LEFT)),
        ((prtop, prleft) == (0, 0), "portRect starts at (%d, %d), not (0, 0)" % (prtop, prleft)),
        (inwhite != inblack, "the screen pixel at the moved port's local (8, 8) did not change between a white and a black CopyBits "
            "(depth %d: %#x, %#x)" % (depth, inwhite, inblack)),
        (orgbefore == orgafter, "the screen pixel at global (8, 8) changed (%#x to %#x): the bits went to the top left of the screen"
            % (orgbefore, orgafter)),
    ):
        if not ok:
            bad.append(msg)
if bad:
    print("FAIL: cportmove1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: cportmove1")
