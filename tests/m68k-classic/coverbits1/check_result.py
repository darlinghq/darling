#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the fixture coverbits1: usage check_result.py RESULT EXIT_STATUS [...]. A copy into the portBits of a window is on the screen
when CopyBits returns, whatever port is the current one, and is clipped to what is visible of the window only when that one is the current port. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 24:
    bad.append("the result record is %d bytes, not 24 (the application did not reach its end; exit status %d)" % (len(data), rc))
else:
    magic, stage, own, a, b, again, winpix, over, overpix, bar = struct.unpack(">4s9H", data[:22])
    if magic != b"CBT1" or stage != 6:
        bad.append("magic %r, stage %d of 6" % (magic, stage))
    for what, got, want in (("the port of the window is current", own, 0xAAAA), ("the current port draws into A, B is copied", a, 0x5555),
                            ("the current port draws into A, A is copied", b, 0xAAAA), ("the current port draws into B, B is copied", again, 0x5555)):
        if got != want:
            bad.append("%s: the screen has 0x%04x at the window's top left, not 0x%04x" % (what, got, want))
    if over != 0xAAAA or overpix != 0:
        bad.append("a copy into the portBits of a covered window: the screen has 0x%04x, not 0xaaaa, and the window in front 0x%04x at (1, 0), not 0" % (over, overpix))
    if bar != 0x5555:
        bad.append("a copy into the portBits above the window: the menu bar's place has 0x%04x, not 0x5555" % bar)
    if winpix != 0x0100:
        bad.append("GetPixel at (1, 0) of the window after the last copy is 0x%04x, not 0x0100" % winpix)
if bad:
    print("FAIL: coverbits1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: coverbits1")
