#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks what drive.py of the window mode fixture winmode1 saw: usage check_result.py DRIVE_LOG.
A window that is not shown (NewWindow with visible FALSE) is not on the screen until ShowWindow, and the screen of a program that shares it (the window
mode) does not hide the desktop. Prints PASS or FAIL lines and exits 0 or 1."""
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
    print("FAIL: winmode1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: winmode1")
