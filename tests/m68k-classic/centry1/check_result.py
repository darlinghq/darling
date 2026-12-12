#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the centry1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, err, base, reserved, unreserved, prot, unprot, restored = struct.unpack(">4sHHLLHHH", data[:22])
    if magic != b"CEN1":
        bad.append("bad magic %r" % magic)
    if err != 0:
        bad.append("NewGWorld gave %d" % err)
    elif base != 100:
        bad.append("Color2Index of the colour of entry 100 gave %d, not 100" % base)
    else:
        if reserved == 100:
            bad.append("Color2Index still gave the entry that ReserveEntry reserved")
        if unreserved != 100:
            bad.append("Color2Index gave %d after the entry was unreserved, not 100" % unreserved)
        if prot != 0:
            bad.append("SetEntries changed a protected entry")
        if unprot != 1:
            bad.append("SetEntries did not change the entry after it was unprotected")
        if restored != 1:
            bad.append("RestoreDeviceClut did not return")
if bad:
    print("FAIL: centry1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: centry1")
