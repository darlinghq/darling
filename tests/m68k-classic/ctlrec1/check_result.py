#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the ctlrec1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    got = struct.unpack(">4sLLLLHH", data[:24])
    want = (b"CRC1", 0x12345678, 0x000A000C, 0x0BADCAFE, 0x00C0FFEE, 1, 0)
    names = ("magic", "contrlRfCon after _NewControl", "top and left of contrlRect", "_GetCRefCon after the record was written",
             "contrlRfCon after _SetCRefCon", "contrlValue after _SetCtlValue", "_GetCtlValue after the record was written")
    for name, g, w in zip(names, got, want):
        if g != w:
            bad.append("%s: %r, not %r" % (name, g, w))
if bad:
    print("FAIL: ctlrec1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: ctlrec1")
