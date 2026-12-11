#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the Device Manager fixture (devmgr1): usage check_result.py RESULT EXIT_STATUS.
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
    magic, stage, pad = struct.unpack(">4sHH", data[:8])
    calls = struct.unpack(">12h", data[8:32])
    if magic != b"DEV1":
        bad.append("bad magic %r" % magic)
    names = ["-9 (the empty unit 8)", "-1 (the unit 0)", "-48 (the last unit of the default table)", "-49 (no unit)", "5", "-100"]
    want = [-22, -22, -22, -21, -21, -21]   # unitEmptyErr for the empty units, badUnitErr for a number that names none
    for i, name in enumerate(names):
        d0, ioresult = calls[2 * i], calls[2 * i + 1]
        if d0 != want[i]:
            bad.append("PBControlSync with ioCRefNum %s answered %d, not %d" % (name, d0, want[i]))
        if ioresult != want[i]:
            bad.append("PBControlSync with ioCRefNum %s left ioResult %d, not %d" % (name, ioresult, want[i]))
    if stage != 3:
        bad.append("the last check reached is %d, not 3" % stage)
if bad:
    print("FAIL: devmgr1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: devmgr1")
