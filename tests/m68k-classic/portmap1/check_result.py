#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the portmap1 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, offscreen, outside, done, field = struct.unpack(">4sLLLL", data)
    if magic != b"PMP1":
        bad.append("bad magic %r" % magic)
    if offscreen & 0xFFFFFF != 0:
        bad.append("PaintRect did not draw into the map stored in portPixMap (pixel 0x%08x)" % offscreen)
    if outside & 0xFFFFFF != 0xFFFFFF:
        bad.append("a pixel outside the rectangle changed (0x%08x)" % outside)
    if done != 1 or field != 1:
        bad.append("the port did not get its own map back (done %d, field %d)" % (done, field))
if bad:
    print("FAIL: portmap1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: portmap1")
