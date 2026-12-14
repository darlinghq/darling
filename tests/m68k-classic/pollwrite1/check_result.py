#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks what pollwrite1 did and what drive.py saw of the host's screen: usage check_result.py RESULT_FILE DRIVE_LOG.
The program must have made its window and written bars into the screen's memory (the number of draws is in its result), and the host's screen
must have shown the bar at several places (a program that polls the keyboard and the clock and never waits for an event has its pictures shown).
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

bad = []
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) < 12 or data[:4] != b"PWR1":
    bad.append("the program did not write its result")
else:
    step, win, draws = struct.unpack(">HHI", data[4:12])
    if win != 1:
        bad.append("NewWindow gave no window")
    if step != 2:
        bad.append("the program did not finish its frames (step %d)" % step)
    if draws < 10:
        bad.append("the program drew only %d bars" % draws)
try:
    lines = open(sys.argv[2]).read().splitlines()
except OSError:
    lines = []
ok = [l for l in lines if l.startswith("OK ")]
bad += [l[5:] if l.startswith("FAIL ") else l for l in lines if l.startswith("FAIL")]
if not ok and not bad:
    bad.append("the driver reported no check")
if bad:
    print("FAIL: pollwrite1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: pollwrite1")
