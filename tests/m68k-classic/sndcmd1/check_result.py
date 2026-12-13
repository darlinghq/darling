#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the sndcmd1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, new, cmd, after, cmd2, cmd3 = struct.unpack(">4sHHHHH", data[:14])
    if magic != b"SND1":
        bad.append("bad magic %r" % magic)
    if new != 0:
        bad.append("SndNewChannel gave %d" % new)
    if cmd != 0:
        bad.append("SndDoCommand of a bufferCmd with a flagged header pointer gave %d" % cmd)
    if cmd2 != 0:
        bad.append("SndDoCommand of a bufferCmd whose samplePtr is in low memory gave %d" % cmd2)
    if cmd3 != 0:
        bad.append("SndDoCommand of a bufferCmd whose samplePtr has a flag byte gave %d" % cmd3)
    if after != 0xABCD:
        bad.append("the program did not reach its end (marker 0x%04x)" % after)
if bad:
    print("FAIL: sndcmd1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: sndcmd1")
