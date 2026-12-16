#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the new-port fixture openport1: usage check_result.py RESULT.
The port of OpenPort has the screen as its portBits (qd.screenBits: baseAddr, rowBytes and bounds) and the screen's rectangle as its portRect; the port of
OpenCPort has a CGrafPort's portVersion (0xC000), the screen's memory in its pixel map (same baseAddr and row size, the flag bit of a pixel map set) and the
screen's rectangle as its portRect (Inside Macintosh: Imaging With QuickDraw, "OpenPort" and "OpenCPort").
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

bad = []
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) != 68:
    bad.append("the result record is %d bytes, not 68 (the application did not reach its end)" % len(data))
else:
    magic, stage, _pad, gp_base, gp_rowbytes = struct.unpack(">4sHHIH", data[:14])
    gp_bounds = struct.unpack(">4h", data[14:22])
    gp_rect = struct.unpack(">4h", data[22:30])
    sb_base, sb_rowbytes = struct.unpack(">IH", data[30:36])
    sb_bounds = struct.unpack(">4h", data[36:44])
    cp_version, cp_base, cp_rowbytes = struct.unpack(">HIH", data[44:52])
    cp_bounds = struct.unpack(">4h", data[52:60])
    cp_rect = struct.unpack(">4h", data[60:68])
    if magic != b"OPT1":
        bad.append("bad magic %r" % magic)
    if stage != 4:
        bad.append("the application stopped at stage %d of 4" % stage)
    if sb_base == 0 or sb_rowbytes == 0:
        bad.append("qd.screenBits is empty (baseAddr 0x%08x, rowBytes %d)" % (sb_base, sb_rowbytes))
    if gp_base != sb_base:
        bad.append("OpenPort: portBits.baseAddr is 0x%08x, not the screen's 0x%08x" % (gp_base, sb_base))
    if gp_rowbytes != sb_rowbytes:
        bad.append("OpenPort: portBits.rowBytes is %d, not the screen's %d" % (gp_rowbytes, sb_rowbytes))
    if gp_bounds != sb_bounds:
        bad.append("OpenPort: portBits.bounds is %s, not the screen's %s" % (gp_bounds, sb_bounds))
    if gp_rect != sb_bounds:
        bad.append("OpenPort: portRect is %s, not the screen's %s" % (gp_rect, sb_bounds))
    if cp_version != 0xC000:
        bad.append("OpenCPort: portVersion is 0x%04x, not 0xC000" % cp_version)
    if cp_base != sb_base:
        bad.append("OpenCPort: the pixel map's baseAddr is 0x%08x, not the screen's 0x%08x" % (cp_base, sb_base))
    if cp_rowbytes != 0x8000 | sb_rowbytes:
        bad.append("OpenCPort: the pixel map's rowBytes is 0x%04x, not 0x%04x" % (cp_rowbytes, 0x8000 | sb_rowbytes))
    if cp_bounds != sb_bounds:
        bad.append("OpenCPort: the pixel map's bounds are %s, not the screen's %s" % (cp_bounds, sb_bounds))
    if cp_rect != sb_bounds:
        bad.append("OpenCPort: portRect is %s, not the screen's %s" % (cp_rect, sb_bounds))
if bad:
    print("FAIL: openport1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: openport1")
