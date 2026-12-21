#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the window picture fixture (winpic1): usage check_result.py RESULT EXIT_STATUS.
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 36:
    bad.append("the result record is %d bytes, not 36 (the application did not reach its end)" % len(data))
else:
    magic, stage, pad, get0, pic, get1, upd1, pxin, pxout, upd2, get2, pxctl = struct.unpack(">4sHHLLLHHHHLHxx", data)
    if magic != b"WPC1":
        bad.append("bad magic %r" % magic)
    if stage != 8:
        bad.append("the last check reached is %d, not 8" % stage)
    if get0 != 0:
        bad.append("GetWindowPic of a new window is 0x%x, not NIL" % get0)
    if pic == 0:
        bad.append("ClosePicture gave a NIL picture")
    if get1 != pic:
        bad.append("GetWindowPic gives 0x%x after SetWindowPic(window, 0x%x)" % (get1, pic))
    if upd1 != 0:
        bad.append("%d update events came for a window with a picture; the Window Manager draws it instead of generating them" % upd1)
    if pxin != 1:
        bad.append("the pixel inside the picture's black rectangle is not black (GetPixel %d): the picture was not drawn" % pxin)
    if pxout != 0:
        bad.append("the pixel outside the rectangle is not white (GetPixel %d)" % pxout)
    if pxctl != 1:
        bad.append("the rectangle that the program painted itself reads as GetPixel %d, not black: the test cannot see the window's pixels" % pxctl)
    if get2 != 0:
        bad.append("GetWindowPic gives 0x%x after SetWindowPic(window, NIL)" % get2)
    if upd2 < 1:
        bad.append("no update event came after SetWindowPic(window, NIL) and InvalRect")
if bad:
    print("FAIL: winpic1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: winpic1")
