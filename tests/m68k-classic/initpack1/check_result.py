#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the Package Manager fixture initpack1: usage check_result.py RESULT EXIT_STATUS.
InitPack and InitAllPacks return (InitPack takes its package number off the stack). Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
if len(data) != 8:
    bad.append("the result record is %d bytes, not 8 (the application did not reach its end)" % len(data))
else:
    magic, stage, moved = struct.unpack(">4sHH", data)
    if magic != b"IPK1":
        bad.append("bad magic %r" % magic)
    if stage != 3:
        bad.append("the application stopped after call %d of 3 (InitPack, InitAllPacks)" % stage)
    if moved != 0:
        bad.append("the stack is %d bytes off after the calls (InitPack takes its one parameter off the stack)" % moved)
if bad:
    print("FAIL: initpack1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: initpack1")
