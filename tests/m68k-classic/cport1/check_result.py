#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the cport1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, wport, cport, width, height = struct.unpack(">4sLLHH", data[:16])
    if magic != b"CPT1":
        bad.append("bad magic %r" % magic)
    if wport == 0 or cport == 0:
        bad.append("GetWMgrPort gave 0x%08x, GetCWMgrPort 0x%08x: a Window Manager port exists on a Mac with Color QuickDraw" % (wport, cport))
    elif wport != cport:
        bad.append("the Window Manager's port is one port here, but the two calls gave 0x%08x and 0x%08x" % (wport, cport))
    elif width <= 0 or height <= 0:
        bad.append("the port covers %dx%d pixels, not the screen" % (width, height))
if bad:
    print("FAIL: cport1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: cport1")
