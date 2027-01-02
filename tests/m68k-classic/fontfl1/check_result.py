#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the fontfl1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1.

SetFScaleDisable and SetFractEnable store their flag in the Font Manager's low-memory bytes FScaleDisable (0xA63) and FractEnable (0xBF4)."""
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
if len(data) != 8:
    bad.append("the result record is %d bytes, not 8 (the application did not reach its end)" % len(data))
else:
    magic, scale_on, scale_off, fract_on, fract_off = struct.unpack(">4sBBBB", data)
    if magic != b"FNF1":
        bad.append("bad magic %r" % magic)
    if scale_on != 1:
        bad.append("FScaleDisable after SetFScaleDisable(TRUE) is %d, not 1" % scale_on)
    if scale_off != 0:
        bad.append("FScaleDisable after SetFScaleDisable(FALSE) is %d, not 0" % scale_off)
    if fract_on != 1:
        bad.append("FractEnable after SetFractEnable(TRUE) is %d, not 1" % fract_on)
    if fract_off != 0:
        bad.append("FractEnable after SetFractEnable(FALSE) is %d, not 0" % fract_off)
if bad:
    print("FAIL: fontfl1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: fontfl1")
