#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the killctl1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, b1, b2, a1, a2, found = struct.unpack(">4sHHHHL", data[:16])
    if magic != b"KCT1":
        bad.append("bad magic %r" % magic)
    if b1 != 10 or b2 != 10:
        bad.append("before _KillControls _FindControl gave parts %d and %d, not inButton (10) twice" % (b1, b2))
    if a1 != 0 or a2 != 0 or found != 0:
        bad.append("after _KillControls _FindControl still gave parts %d and %d (control 0x%08x)" % (a1, a2, found))
if bad:
    print("FAIL: killctl1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: killctl1")
