#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the vref1 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 26:
    bad.append("the result record is %d bytes, not 26 (the application did not reach its end)" % len(data))
else:
    magic, e1, v1, a1, e2, v2, a2, ec, dc, ecr, eo = struct.unpack(">4shhHhhHhLhh", data)
    if magic != b"VRF1":
        bad.append("bad magic %r" % magic)
    if e2 != 0:
        bad.append("HGetVInfo with -100 gave %d" % e2)
    if e1 != 0:
        bad.append("HGetVInfo with vRefNum -1 gave %d, not noErr (-1 is the startup volume)" % e1)
    elif (v1, a1) != (v2, a2):
        bad.append("HGetVInfo answers vRefNum %d, attributes 0x%04x for -1 and %d, 0x%04x for -100" % (v1, a1, v2, a2))
    if ec != 0 or dc != 2:
        bad.append("GetCatInfo of the root folder with vRefNum -1 gave error %d, directory %d (noErr and 2 expected)" % (ec, dc))
    if ecr != 0:
        bad.append("HCreate with vRefNum -1 gave %d" % ecr)
    if eo != 0:
        bad.append("HOpen with vRefNum -1 gave %d" % eo)
if bad:
    print("FAIL: vref1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: vref1")
