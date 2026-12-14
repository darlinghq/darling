#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks what hugewin1 saw and what drive.py saw of the host's screen: usage check_result.py RESULT_FILE DRIVE_LOG.
A window of -8000, -8000, 8000, 8000 keeps its classic size (its portRect is 16000 x 16000 and the bounds of its port's BitMap, which is the screen's,
start at the place of the screen in the window), whatever the
window system shows of it, and what the program writes into the screen's memory after the window was painted shows over the window.
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

bad = []
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) < 40 or data[:4] != b"HWN1":
    bad.append("the program did not write its result")
else:
    step, win = struct.unpack(">HH", data[4:8])
    rect = struct.unpack(">hhhh", data[8:16])
    pb = struct.unpack(">hhhh", data[16:24])
    if win != 1:
        bad.append("NewWindow gave no window")
    if rect != (0, 0, 16000, 16000):
        bad.append("the portRect is %r, not (0, 0, 16000, 16000)" % (rect,))
    # the BitMap of a window's port is the screen's: its bounds are the screen's rectangle in the window's coordinates, so the top left
    # corner of the screen is at 8000, 8000 in a window that starts at -8000, -8000
    small = struct.unpack(">hhhh", data[24:32])
    spb = struct.unpack(">hhhh", data[32:40])
    # a window of 100 x 100 that is partly off the screen has the screen's memory laid out for it as well: the bounds of its BitMap are the
    # screen's rectangle (the main screen of a program that shares the screen is 640 x 480 unless a setting says otherwise)
    if small != (0, 0, 100, 100):
        bad.append("the portRect of the small window is %r, not (0, 0, 100, 100)" % (small,))
    if (spb[2] - spb[0], spb[3] - spb[1]) != (480, 640):
        bad.append("the BitMap of the small window's port is %r, not the screen's 640 x 480" % (spb,))
    if pb[:2] != (8000, 8000):
        bad.append("the port's bounds start at %r, not 8000, 8000 (the place of the screen in the window)" % (pb[:2],))
try:
    lines = open(sys.argv[2]).read().splitlines()
except OSError:
    lines = []
ok = [l for l in lines if l.startswith("OK ")]
bad += [l[5:] if l.startswith("FAIL ") else l for l in lines if l.startswith("FAIL")]
if not ok and not bad:
    bad.append("the driver reported no check")
if bad:
    print("FAIL: hugewin1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: hugewin1")
