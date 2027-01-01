#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the screen colour table fixture (screenclut1): usage check_result.py RESULT EXIT_STATUS. The application has an
all-black 'clut' 8 of its own and a 256-colour screen. The main screen's table is the system's standard 8-bit table (white first, black last,
colours between), not the program's resource; GetCTable(8) gives the program's own table, the first 'clut' 8 of the resource chain (Inside
Macintosh: Imaging With QuickDraw, "Color QuickDraw", GetCTable). Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, depth, size, nonblack, r0, g0, b0, app_size, app_nonblack = struct.unpack(">4shhhHHHhh", data)
    if magic != b"SCL1":
        bad.append("bad magic %r" % magic)
    if depth != 8 or size != 255:
        bad.append("the main screen is %d bits with a table of %d entries, not 8 bits and 256" % (depth, size + 1))
    if (r0, g0, b0) != (0xFFFF, 0xFFFF, 0xFFFF):
        bad.append("entry 0 of the screen's table is %04x %04x %04x, not white" % (r0, g0, b0))
    if nonblack < 250:
        bad.append("only %d entries of the screen's table are not black (the program's all-black 'clut' 8 replaced the standard table)" % nonblack)
    if app_size != 255 or app_nonblack != 0:
        bad.append("GetCTable(8) gave %d entries, %d not black, not the program's own all-black table of 256" % (app_size + 1, app_nonblack))
if bad:
    print("FAIL: screenclut1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: screenclut1")
