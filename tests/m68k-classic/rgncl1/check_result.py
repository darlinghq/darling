#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the rgncl1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG BITS. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc, log, bits = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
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
    magic, rgn, pin, pout, pin2, pout2, left, cin, cout, defined, din, dcorner, dright = struct.unpack(">4sLHHHHHHHLHHH", data)
    if magic != b"RGNC":
        bad.append("bad magic %r" % magic)
    want = dict(pin=1, pout=0, pin2=1, pout2=0, left=112, cin=1, cout=0, din=1, dcorner=0, dright=53)
    got = dict(pin=pin, pout=pout, pin2=pin2, pout2=pout2, left=left, cin=cin, cout=cout,
               din=din, dcorner=dcorner, dright=dright)
    for k in want:
        if got[k] != want[k]:
            bad.append("%s is %d, expected %d (region handle 0x%08X) with %s-bit addressing" % (k, got[k], want[k], rgn, bits))
    if defined == 0:
        bad.append("NewRgn returned NIL for the region defined by drawing")
if bad:
    print("FAIL: rgncl1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: rgncl1")
