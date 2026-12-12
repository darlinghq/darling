#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the pal1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc, log = sys.argv[1], int(sys.argv[2]), sys.argv[3]
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
    try:
        for line in open(log, errors="replace"):
            if "LaunchCFMApp" in line:
                bad.append(line.strip())
    except OSError:
        pass
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 32:
    bad.append("the result record is %d bytes, not 32 (the application did not reach its end)" % len(data))
else:
    magic, pal, red, green, blue, usage, tol, disposed = struct.unpack(">4sLHHHHHH", data[:20])
    if magic != b"PAL1":
        bad.append("bad magic %r" % magic)
    if pal == 0:
        bad.append("NewPalette returned NIL")
    elif (red, green, blue) != (0x1234, 0x5678, 0x9ABC):
        bad.append("GetEntryColor gave %04x %04x %04x, not what SetEntryColor stored (1234 5678 9abc)" % (red, green, blue))
    if pal != 0 and (usage, tol) != (4, 0xFF):
        bad.append("GetEntryUsage gave usage %d, tolerance %d, not 4 and 255" % (usage, tol))
    if pal != 0 and disposed != 1:
        bad.append("DisposePalette did not return")
if bad:
    print("FAIL: pal1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: pal1")
