#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks what drive.py of the screen writes fixture screenwrite1 saw: usage check_result.py DRIVE_LOG.
Pixels a program of Mac OS before Color QuickDraw writes into the screen's memory show over its windows (the screen is shared with the windows' pixels)
until the window draws there again; only the window that shows the place gets them. The order in time decides: QuickDraw right after a write replaces it, a write
after QuickDraw shows over it. Prints PASS or FAIL lines and exits 0 or 1."""
import sys

try:
    lines = open(sys.argv[1]).read().splitlines()
except OSError:
    lines = []
ok = [l for l in lines if l.startswith("OK ")]
bad = [l[5:] if l.startswith("FAIL ") else l for l in lines if l.startswith("FAIL")]
if len(ok) != 6 and not bad:
    bad.append("the driver reported %d of 6 checks" % len(ok))
if bad:
    print("FAIL: screenwrite1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: screenwrite1")
