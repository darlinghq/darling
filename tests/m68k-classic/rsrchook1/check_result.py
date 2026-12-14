#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the rsrchook1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, calls, handle, b1 = struct.unpack(">4sLLB", data[:13])
    l2 = struct.unpack(">L", data[16:20])[0]
    b3 = data[20]
    if magic != b"RH01":
        bad.append("bad magic %r" % magic)
    if calls != 3:
        bad.append("the hook of $A0FC ran %d times for three resources, not 3" % calls)
    if handle == 0:
        bad.append("GetResource gave NIL for a resource that is there")
    if b1 != 0x5A:
        bad.append("the resource the hook changed in place starts with 0x%02x, not 0x5a" % b1)
    if l2 != 0x4E455721:
        bad.append("the handle the hook put in the reference was not the result: 0x%08x, not 'NEW!'" % l2)
    if b3 != 0x43:
        bad.append("a hook that chains to the default routine changed the resource: 0x%02x, not 0x43" % b3)
if bad:
    print("FAIL: rsrchook1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: rsrchook1")
