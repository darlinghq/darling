#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the Standard File eject fixture (sfeject1): usage check_result.py RESULT [EXIT_STATUS]. The Eject button is dimmed
(255) while the startup volume is shown and enabled (0) with the floppy disk's volume shown; and the scroll bar of a list that is one file longer
than fits is drawn and is not a black block. Eject takes the disk's volume away: the drive has no volume afterwards. Prints PASS or FAIL and exits
0 or 1."""
import struct
import sys

path = sys.argv[1]
rc = int(sys.argv[2]) if len(sys.argv) > 2 else 0
try:
    d = open(path, "rb").read()
except OSError:
    d = b""
bad = []
if len(d) != 24 or d[:4] != b"SFE1":
    print("FAIL: sfeject1")
    print("  the result record is %d bytes, not 24 (the application did not reach its dialog)" % len(d))
    sys.exit(1)
step, phases, start, floppy, after, before_vinfo, after_vinfo, dark, samples = struct.unpack(">HHHHHhhHH", d[4:22])
if rc != 0:
    bad.append("the launcher exited with status %d" % rc)
if step != 2 or phases != 3:
    bad.append("the application stopped at step %d, the hook after %d of 3 null events" % (step, phases))
if start != 255:
    bad.append("Eject has hilite %d with the startup volume shown, not 255 (dimmed)" % start)
if floppy != 0:
    bad.append("Eject has hilite %d with the disk shown, not 0" % floppy)
if before_vinfo != 0:
    bad.append("drive 1 has no volume before Eject (error %d)" % before_vinfo)
print("after Eject: hilite %d, drive 1 volume error %d" % (after, after_vinfo))
if after_vinfo == 0:
    bad.append("drive 1 still has its volume after Eject")
if samples == 0 or dark == 0 or dark * 2 >= samples:
    bad.append("%d of %d pixels sampled in the scroll bar are dark: it is a black block or not drawn" % (dark, samples))
print("scroll bar: %d of %d sampled pixels are dark" % (dark, samples))
if bad:
    print("FAIL: sfeject1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: sfeject1")
