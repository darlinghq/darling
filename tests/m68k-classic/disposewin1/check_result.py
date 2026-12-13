#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks what drive.py of the disposed window fixture disposewin1 saw: usage check_result.py DRIVE_LOG.
A window that the program disposed of leaves the screen, and the window that was in front of it keeps showing its own content. Prints PASS or FAIL lines and
exits 0 or 1."""
import sys

try:
    lines = open(sys.argv[1]).read().splitlines()
except OSError:
    lines = []
ok = [l for l in lines if l.startswith("OK ")]
bad = [l[5:] if l.startswith("FAIL ") else l for l in lines if l.startswith("FAIL")]
if len(ok) != 4 and not bad:
    bad.append("the driver reported %d of 4 checks" % len(ok))
if bad:
    print("FAIL: disposewin1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: disposewin1")
