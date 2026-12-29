#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the menusize1 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 20:
    bad.append("the result record is %d bytes, not 20 (the application did not reach its end)" % len(data))
else:
    magic, cw, ch, mw, mh, result = struct.unpack(">4shhhhh", data[:14])
    pw, ph = struct.unpack(">hh", data[16:20])
    if magic != b"MSZ1":
        bad.append("bad magic %r" % magic)
    if result != 0:
        bad.append("HandToHand gave %d" % result)
    if mw <= 0 or mh <= 0:
        bad.append("the menu GetMenu made has the size %d x %d" % (mw, mh))
    if (cw, ch) != (mw, mh):
        bad.append("CalcMenuSize left a copy of the menu's record at %d x %d, not %d x %d" % (cw, ch, mw, mh))
    if (pw, ph) != (mw, mh):
        bad.append("CalcMenuSize on the purgeable copy gave %d x %d, not %d x %d" % (pw, ph, mw, mh))
if bad:
    print("FAIL: menusize1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: menusize1")
