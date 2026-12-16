#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the setvinfo1 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 12:
    bad.append("the result record is %d bytes, not 12 (the application did not reach its end)" % len(data))
else:
    magic, ok, nsv, crdate = struct.unpack(">4shhL", data)
    if magic != b"SVI1":
        bad.append("bad magic %r" % magic)
    if ok != 0:
        bad.append("PBSetVInfo for the startup volume gave %d, not noErr" % ok)
    if nsv != -35:
        bad.append("PBSetVInfo for a volume that is not there gave %d, not nsvErr (-35)" % nsv)
    if crdate != 0x12345678:
        bad.append("the call changed the record's ioVCrDate to 0x%08x" % crdate)
if bad:
    print("FAIL: setvinfo1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: setvinfo1")
