#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the run-loop fixture (run2) against what the program must have seen: usage
check_result.py RESULT EXIT_STATUS SHOT_LOG [shot]. Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 32:
    bad.append("the result record is %d bytes, not 32 (the application did not reach its end)" % len(data))
else:
    magic, flags, pixsize, pin, pout, mouse, keymsg, seg2, waits, returned = struct.unpack(">4sHHIIHIHHH", data[:28])
    if magic != b"RUN2":
        bad.append("bad magic %r" % magic)
    if flags != 0x0F:
        bad.append("flags 0x%04x, want 0x000f (0(A5) is thePort, randSeed is 1, the window exists, its pixels are readable)" % flags)
    if pixsize not in (1, 16, 32):
        bad.append("pixelSize %d" % pixsize)
    # a 68k application's screen is 1 bit (the window's pixels too): a set bit is black
    black = {1: (1,), 16: (0x0000, 0x8000), 32: (0xFF000000, 0x00000000)}.get(pixsize, ())
    white = {1: 0, 16: 0x7FFF, 32: 0xFFFFFFFF}.get(pixsize)
    if pixsize == 16:
        pin, pout = pin & 0xFFFF, pout & 0xFFFF
    if pin not in black:
        bad.append("the pixel inside the black fill is 0x%08x" % pin)
    if pout != white and not (pixsize == 16 and pout in (0xFFFF, 0x7FFF)):
        bad.append("the pixel outside every fill is 0x%08x, not white" % pout)
    if mouse < 1:
        bad.append("no mouse-down event came through WaitNextEvent")
    if (keymsg >> 8) & 0xFF != 0x41:
        bad.append("the key-down message is 0x%08x, its key code must be 0x41" % keymsg)
    if seg2 != 0x5A5A:
        bad.append("segment 2 returned 0x%04x through _LoadSeg" % seg2)
    if returned != 1:
        bad.append("the application did not get past the segment call")
if len(sys.argv) > 4:
    log = open(sys.argv[3]).read().strip()
    if not log.startswith("ok"):
        bad.append("screenshot: " + (log or "no output"))
if bad:
    print("FAIL: run2")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: run2")
