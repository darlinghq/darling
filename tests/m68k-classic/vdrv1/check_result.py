#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the video driver fixture vdrv1: usage check_result.py RESULT WIDTH HEIGHT.
The driver of the main screen answers the video driver calls, the main device describes the screen of the size the classic screen has
(ClassicScreenSize), at 8 bits after the switch. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, width, height = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
bad = []
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 72:
    bad.append("the result record is %d bytes, not 72 (the application did not reach its end)" % len(data))
else:
    magic, stage, ref, err_cur, mode0, err_sw, mode1, depth, rowbytes = struct.unpack(">4sHhhHhHHH", data[:20])
    bounds = struct.unpack(">4h", data[20:28])
    gdrect = struct.unpack(">4h", data[28:36])
    base, err_set, err_get, got_index, got_r, got_g, got_b = struct.unpack(">IhhHHHH", data[36:52])
    err_gg, gptr, gchan, gcnt, gwidth, err_sg, err_gn, err_bad, err_code = struct.unpack(">hIHHHhhhh", data[52:72])
    want = (0, 0, height, width)
    if magic != b"VDV1":
        bad.append("bad magic %r" % magic)
    if stage != 7:
        bad.append("the application stopped at stage %d of 7" % stage)
    if err_cur != 0 or mode0 not in range(128, 134):
        bad.append("cscGetCurMode: result %d, depth mode %d" % (err_cur, mode0))
    if err_sw != 0 or mode1 != 131:
        bad.append("cscSwitchMode to depth mode 131: result %d, the mode afterwards is %d" % (err_sw, mode1))
    if depth != 8:
        bad.append("the main device's pixel map is %d bits deep after the switch to 8" % depth)
    if bounds != want:
        bad.append("the main device's pixel map bounds are %s, not the screen's %s (ClassicScreenSize)" % (bounds, want))
    if gdrect != want:
        bad.append("gdRect of the main device is %s, not the screen's %s (ClassicScreenSize)" % (gdrect, want))
    if rowbytes != width:
        bad.append("the pixel map's rowBytes is %d, not %d" % (rowbytes, width))
    if base == 0:
        bad.append("the pixel map has no baseAddr")
    if err_set != 0:
        bad.append("cscSetEntries gave %d" % err_set)
    if err_get != 0 or (got_index, got_r, got_g, got_b) != (11, 0, 0xFFFF, 0):
        bad.append("cscGetEntries: result %d, the entry read back is index %d, colour (%04x, %04x, %04x), not 11 and (0000, ffff, 0000)" %
                   (err_get, got_index, got_r, got_g, got_b))
    if err_gg != 0 or gptr == 0 or (gchan, gcnt, gwidth) != (1, 256, 8):
        bad.append("cscGetGamma: result %d, table 0x%08x of %d channels, %d values of %d bits" % (err_gg, gptr, gchan, gcnt, gwidth))
    if err_sg != 0 or err_gn != 0:
        bad.append("cscSetGamma gave %d with a table and %d with none" % (err_sg, err_gn))
    if err_bad != -21:
        bad.append("a status call on a driver number that no screen has gave %d, not badUnitErr (-21)" % err_bad)
    if err_code != -18:
        bad.append("a status call that the video driver does not have gave %d, not statusErr (-18)" % err_code)
if bad:
    print("FAIL: vdrv1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: vdrv1 (calls, device bounds and rowBytes)")
