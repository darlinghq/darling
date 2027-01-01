#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the width1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1.

Inside Macintosh: Text, "The Global Width Table": after FMSwapFont, the low-memory global WidthPtr points to the table of the font's widths, 256 Fixed
values followed by the request (fSize at 1038, the table's size at 1070), which WidthTabHandle holds; a width of the table is the width of that character
that CharWidth gives."""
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
if len(data) != 28:
    bad.append("the result record is %d bytes, not 28 (the application did not reach its end)" % len(data))
else:
    magic, ptr, handle, tab1, tabw, cw1, cww, fsize, tabsize = struct.unpack(">4sIIIIhhhh", data)
    if magic != b"WTB1":
        bad.append("bad magic %r" % magic)
    if ptr == 0 or (ptr & 0x00FFFFFF) != (handle & 0x00FFFFFF):
        bad.append("WidthPtr 0x%08X is not the table that WidthTabHandle holds (0x%08X)" % (ptr, handle))
    if cw1 <= 0 or cww <= cw1:
        bad.append("CharWidth('1') = %d, CharWidth('W') = %d are not those of a proportional font" % (cw1, cww))
    if tab1 != cw1 << 16 or tabw != cww << 16:
        bad.append("the table's widths 0x%08X, 0x%08X are not CharWidth's %d, %d" % (tab1, tabw, cw1, cww))
    if fsize != 9:
        bad.append("the table's fSize is %d, not 9" % fsize)
    if tabsize < 1072:
        bad.append("the table's tabSize is %d" % tabsize)
if bad:
    print("FAIL: width1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: width1")
