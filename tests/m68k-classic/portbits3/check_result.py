#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the SetPortBits fixture portbits3: usage check_result.py RESULT EXIT_STATUS ADDRESSING.
SetPortBits on a window that NewWindow made makes its port draw into the BitMap of the program; with the portBits the window had, the port draws
into the window again, at the same address as before.
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc, addressing = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
bad = []
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 28:
    bad.append("the result record is %d bytes, not 28 (the application did not reach its end; exit status %d)" % (len(data), rc))
else:
    magic, stage, _pad, base, offbase, backbase, offpainted, offout, untouched, painted = struct.unpack(">4sHHIIIHHHH", data)
    if magic != b"PBT3":
        bad.append("bad magic %r" % magic)
    if stage != 6:
        bad.append("the application stopped at stage %d of 6" % stage)
    if offbase == base or offbase == 0:
        bad.append("portBits.baseAddr is 0x%08x while the port draws into the BitMap of the program: the port did not take SetPortBits" % offbase)
    if offpainted != 0x0100:
        bad.append("the pixel PaintRect painted reads 0x%04x in the BitMap of the program, not 0x0100 (SetPortBits did not make the port draw there)" % offpainted)
    if offout != 0:
        bad.append("a pixel outside the painted rectangle reads 0x%04x in the BitMap of the program, not 0" % offout)
    if untouched != 0:
        bad.append("the window shows the rectangle painted while the port drew into the BitMap of the program (GetPixel 0x%04x, not 0)" % untouched)
    if backbase != base:
        bad.append("portBits.baseAddr is 0x%08x after SetPortBits with the saved portBits, not the window's 0x%08x" % (backbase, base))
    if painted != 0x0100:
        bad.append("the pixel PaintRect painted in the window after SetPortBits with its saved portBits is 0x%04x for GetPixel, not 0x0100" % painted)
if bad:
    print("FAIL: portbits3")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: portbits3")
