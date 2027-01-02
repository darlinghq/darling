#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the segment-placement fixture (seghigh1): usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS
or FAIL lines and exits 0 or 1."""
import struct
import sys

PTR_BYTES, GROWN_BYTES = 4000, 12000
path, rc, log = sys.argv[1], int(sys.argv[2]), sys.argv[3]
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
    magic, ptr, seg, err, size, returned = struct.unpack(">4sIIhHH", data[:18])
    if magic != b"SGH1":
        bad.append("bad magic %r" % magic)
    if ptr == 0:
        bad.append("NewPtr failed")
    if returned != 1:
        bad.append("segment 2's routine did not return")
    if err != 0:
        bad.append("SetPtrSize to %d gave %d, not noErr (segment 2 at 0x%x, block at 0x%x)" % (GROWN_BYTES, err, seg, ptr))
    if size != GROWN_BYTES:
        bad.append("the block is %d bytes after SetPtrSize, not %d" % (size, GROWN_BYTES))
    if returned == 1 and ptr <= seg < ptr + GROWN_BYTES:
        bad.append("segment 2 (0x%x) is in the room the block grew into (0x%x..0x%x)" % (seg, ptr, ptr + GROWN_BYTES))
if bad:
    print("FAIL: seghigh1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: seghigh1")
