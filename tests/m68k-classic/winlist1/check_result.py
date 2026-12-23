#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the window list fixture (winlist1): usage check_result.py WORKDIR MODEL. The window list: Inside Macintosh:
Macintosh Toolbox Essentials, Window Manager, "The Window Record"."""
import struct
import sys

model = sys.argv[2]
try:
    data = open(sys.argv[1] + "/WLST.r1", "rb").read()
except OSError:
    data = b""
bad = []
if len(data) != 48 or data[:4] != b"WLS1":
    bad.append("no result record (the application did not reach its end)")
else:
    stage = struct.unpack(">H", data[4:6])[0]
    a, b, list1, nextb1, nexta1, list2, nexta2, nextb2, list3, nexta3 = struct.unpack(">10I", data[8:])
    if stage != 4 or not a or not b:
        bad.append("stage %d, A 0x%08x, B 0x%08x" % (stage, a, b))
    for name, got, want in (("WindowList, B in front", list1, b), ("nextWindow of B", nextb1, a), ("nextWindow of A", nexta1, 0),
                            ("WindowList after BringToFront(A)", list2, a), ("nextWindow of A then", nexta2, b),
                            ("nextWindow of B then", nextb2, 0), ("WindowList after DisposeWindow(B)", list3, a),
                            ("nextWindow of A then", nexta3, 0)):
        if got != want:
            bad.append("%s is 0x%08x, not 0x%08x" % (name, got, want))
if bad:
    print("FAIL: winlist1 (%s)" % model)
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: winlist1 (%s)" % model)
