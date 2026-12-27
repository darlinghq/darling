#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the register fixture regs1: usage check_result.py RESULT EXIT_STATUS.
After a Toolbox trap the program finds the high half of D1 clean and D2 as it had it (GUESS.tsv C66). Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 20:
    bad.append("the result record is %d bytes, not 20 (the application did not reach its end)" % len(data))
else:
    magic, d1, d2 = struct.unpack(">4sII", data[:12])
    if magic != b"RGS1":
        bad.append("bad magic %r" % magic)
    if d1 >> 16 != 0:
        bad.append("D1 is 0x%08x after the Toolbox trap: its high half is not clean" % d1)
    # GUESS.tsv C66: D2 comes back as the program had it
    if d2 != 0x12345678:
        bad.append("D2 is 0x%08x after the Toolbox trap, not 0x12345678 as the program had it" % d2)
if bad:
    print("FAIL: regs1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: regs1")
