#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the partition fixture (partition1): usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits
0 or 1.
- The application asks for a preferred partition of 768 KiB in its SIZE resource and gets it (Inside Macintosh: Macintosh Toolbox Essentials,
  "The Size Resource"): after MaxApplZone the heap from ApplZone to ApplLimit is at least the preferred size less 64 KiB (a Mac's partition
  also holds the stack and the A5 world), and most of it is free.
- OpenPort and OpenCPort make ports that draw into the screen (Inside Macintosh: Imaging With QuickDraw): opening them takes at most a few KiB of
  the heap for their regions and handles, not a pixel image of the screen's size.
- An offscreen world's pixel image is a block of the application heap ("Offscreen Graphics Worlds"): a world of 256 x 256 pixels of 8 bits takes at
  least its 64 KiB of pixels from the heap and DisposeGWorld gives them back; a world of 1 MiB, more than the partition, is refused."""
import struct
import sys

PREFERRED = 0xC0000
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
    magic, zone, free0, free1, free2, err_small, err_big, free3, free4 = struct.unpack(">4sIIIIhhII", data)
    if magic != b"PRT1":
        bad.append("bad magic %r" % magic)
    if zone < PREFERRED - 0x10000:
        bad.append("the heap after MaxApplZone is %d bytes, less than the preferred partition of %d less 64 KiB" % (zone, PREFERRED))
    if free0 < PREFERRED - 0x30000:
        bad.append("FreeMem after MaxApplZone is %d bytes of the %d-byte preferred partition" % (free0, PREFERRED))
    if free0 - free1 > 0x2000:
        bad.append("OpenPort took %d bytes of the heap (a port that draws into the screen has no pixel image of its own)" % (free0 - free1))
    if free1 - free2 > 0x2000:
        bad.append("OpenCPort took %d bytes of the heap (a port that draws into the screen has no pixel image of its own)" % (free1 - free2))
    if err_small != 0:
        bad.append("NewGWorld of 256 x 256 x 8 bits failed with %d" % err_small)
    else:
        if free2 - free3 < 0x10000:
            bad.append("NewGWorld of 256 x 256 x 8 bits took only %d bytes of the heap (its pixel image belongs there)" % (free2 - free3))
        if free4 + 0x1000 < free2:
            bad.append("DisposeGWorld left the heap at %d bytes free, %d before NewGWorld" % (free4, free2))
    if err_big == 0:
        bad.append("NewGWorld of 1024 x 1024 x 8 bits succeeded in a %d-byte partition" % PREFERRED)
if bad:
    print("FAIL: partition1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: partition1")
