#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the crsrvec1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1.

Covers a quirk (GUESS.tsv CV1, the QUIRK comment in classic_lowmem.c): the QuickDraw cursor jump vectors JHideCursor, JShowCursor, JShieldCursor and
JCrsrObscure are known by name and address only. Each must hold a routine: JHideCursor, JShowCursor and JCrsrObscure the routines of _HideCursor,
_ShowCursor and _ObscureCursor, JShieldCursor one that takes the rectangle by value and removes it. The OS trap table's slot of _SwapMMUMode (0x574),
which the same programs call directly, answers in D0 what the trap answers. Every call returns with the stack balanced and D3-D7 and A2-A4 kept."""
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
if len(data) != 48:
    bad.append("the result record is %d bytes, not 48 (the application did not reach its end)" % len(data))
else:
    magic, vhide, vshow, vshield, vobscure, v574, thide, tshow, tobscure, tswap, mvec, mtrap, calls, failed = struct.unpack(">4s9IHHHH", data)
    if magic != b"CRV1":
        bad.append("bad magic %r" % magic)
    for name, v in (("JHideCursor", vhide), ("JShowCursor", vshow), ("JShieldCursor", vshield), ("JCrsrObscure", vobscure), ("0x574", v574)):
        if v < 0x10000:
            bad.append("%s is 0x%08X, not the address of a routine" % (name, v))
    for name, v, t in (("JHideCursor", vhide, thide), ("JShowCursor", vshow, tshow), ("JCrsrObscure", vobscure, tobscure), ("0x574", v574, tswap)):
        if v != t:
            bad.append("%s is 0x%08X, the trap's routine is at 0x%08X" % (name, v, t))
    if not bad:
        if calls != 6:
            bad.append("%d calls through the vectors returned, not 6" % calls)
        for i, name in enumerate(("JHideCursor", "JShieldCursor", "JShowCursor", "JShowCursor (second)", "JCrsrObscure", "0x574 (twice)")):
            if failed & (1 << i):
                bad.append("after the call through %s the stack or a kept register differs" % name)
        if mvec != mtrap or mvec not in (0, 1):
            bad.append("the call through 0x574 answered mode %d, _SwapMMUMode answered %d" % (mvec, mtrap))
if bad:
    print("FAIL: crsrvec1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: crsrvec1")
