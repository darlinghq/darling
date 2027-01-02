#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the jswap1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1.

FMSwapFont(inRec: FMInput): FMOutPtr (Inside Macintosh volume IV, Font Manager) is reachable by its trap and through the low-memory vector JSwapFont;
both answer a request for the system font at 12 points with an FMOutput record without error and with the same metrics, and the record carries the scale factors
of the request."""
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
if len(data) != 60:
    bad.append("the result record is %d bytes, not 60 (the application did not reach its end)" % len(data))
else:
    magic, vec = struct.unpack(">4sI", data[:8])
    if magic != b"JSW1":
        bad.append("bad magic %r" % magic)
    if vec < 0x10000:
        bad.append("JSwapFont is 0x%08X, not the address of a routine" % vec)
    for name, rec in (("vector", data[8:34]), ("trap", data[34:60])):
        err, handle, bold, ital, uloff, ulsh, ulth, shadow, extra, asc, desc, wid, lead, cur, nv, nh, dv, dh = struct.unpack(">hIBBBBBBbBBBbbhhhh", rec)
        if err != 0:
            bad.append("FMSwapFont through the %s: errNum is %d, not 0" % (name, err))
        if asc == 0 or desc == 0 or wid == 0:
            bad.append("FMSwapFont through the %s: ascent %d, descent %d, widMax %d are not all positive" % (name, asc, desc, wid))
        if (nv, nh, dv, dh) != (1, 1, 1, 1):
            bad.append("FMSwapFont through the %s: scale factors %d,%d / %d,%d, not 1,1 / 1,1" % (name, nv, nh, dv, dh))
    if data[14:34] != data[40:60]:
        bad.append("the vector and the trap answer differently")
if bad:
    print("FAIL: jswap1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: jswap1")
