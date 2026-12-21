#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the gdev1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc, log = sys.argv[1], int(sys.argv[2]), sys.argv[3]
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
    try:
        for line in open(log, errors="replace"):
            if "LaunchCFMApp" in line:
                bad.append(line.strip())
    except OSError:
        pass
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 60:
    bad.append("the result record is %d bytes, not 60 (the application did not reach its end)" % len(data))
else:
    fields = struct.unpack(">4sLLLHHHHHHHHLLHHHHHHLL", data)
    (magic, main, ptr, pmap, flags, width, height, depth, in_list, is_cur, attr_main, attr_active, ctab, ctptr, ctsize,
     _pad, loop_calls, loop_depth, loop_flags, _loop_pad, loop_device, loop_data) = fields
    if magic != b"GDV1":
        bad.append("bad magic %r" % magic)
    if main == 0:
        bad.append("GetMainDevice returned NIL")
    elif main >= 1 << 24 or ptr >= 1 << 24 or pmap >= 1 << 24:
        bad.append("the device (handle 0x%08x, record 0x%08x, pixel map handle 0x%08x) is out of the reach of 24 address bits" % (main, ptr, pmap))
    if main != 0:
        if flags & 0xA800 != 0xA800:
            bad.append("gdFlags 0x%04x lack mainScreen, screenDevice or screenActive" % flags)
        if width <= 0 or height <= 0:
            bad.append("the device's rectangle is %dx%d" % (width, height))
        # the fixture has a SIZE resource and no colour resources: Automatic gives it 256 colours (GUESS S1)
        if depth != 8:
            bad.append("the pixel map of a 68k application with a SIZE resource is 8 bits, not %d" % depth)
        if ctab == 0:
            bad.append("the pixel map has no color table (pmTable is NIL)")
        elif ctab >= 1 << 24 or ctptr & 0xFFFFFF == 0:
            bad.append("the color table (handle 0x%08x, master pointer 0x%08x) is out of the reach of 24 address bits" % (ctab, ctptr))
        elif ctsize != 255:
            bad.append("the 8-bit color table has ctSize %d, not 255 (256 entries)" % ctsize)
        if not in_list:
            bad.append("GetDeviceList did not return the main device")
        if not is_cur:
            bad.append("GetGDevice did not return the main device")
        if attr_main >> 8 != 1 or attr_active >> 8 != 1:
            bad.append("TestDeviceAttribute: mainScreen 0x%04x, screenActive 0x%04x, not TRUE" % (attr_main, attr_active))
        if loop_calls != 1:
            bad.append("DeviceLoop called the drawing procedure %d times, not once for the one screen" % loop_calls)
        if loop_depth != depth:
            bad.append("DeviceLoop passed depth %d, not the device depth %d" % (loop_depth, depth))
        if loop_flags != flags:
            bad.append("DeviceLoop passed device flags 0x%04x, not gdFlags 0x%04x" % (loop_flags, flags))
        if loop_device != main:
            bad.append("DeviceLoop passed device 0x%08x, not the main device 0x%08x" % (loop_device, main))
        if loop_data != 0x13572468:
            bad.append("DeviceLoop passed userData 0x%08x, not 0x13572468" % loop_data)
if bad:
    print("FAIL: gdev1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: gdev1")
