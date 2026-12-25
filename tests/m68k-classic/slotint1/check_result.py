#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the slotint1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, v1, v2, e1, runs, a1, parm, e2, runs2 = struct.unpack(">4s2s2shHLLhH", data[:24])
    if magic != b"SIN1":
        bad.append("bad magic %r" % magic)
    # the Start Manager's default video device (Inside Macintosh volume V): none at first, then what SetVideoDefault set
    if v1 != b"\x00\x00":
        bad.append("the first GetVideoDefault gave sdSlot %d, sdsResource %d, not 0 and 0 (no default device)" % (v1[0], v1[1]))
    if v2 != b"\x0b\x80":
        bad.append("GetVideoDefault after SetVideoDefault(11, 0x80) gave %d, 0x%02x" % (v2[0], v2[1]))
    # the slot interrupt queue (Inside Macintosh: Devices; GUESS C108: the routine runs at every vertical retrace)
    if e1 != 0:
        bad.append("SIntInstall gave %d" % e1)
    if not 10 <= runs <= 45:
        bad.append("the routine ran %d times in about 30 ticks (about 30 expected)" % runs)
    if a1 != parm:
        bad.append("the routine saw A1 = 0x%08x, not sqParm 0x%08x" % (a1, parm))
    if e2 != 0 or runs2 != 0:
        bad.append("after SIntRemove: result %d and the routine ran %d more times" % (e2, runs2))
if bad:
    print("FAIL: slotint1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: slotint1")
