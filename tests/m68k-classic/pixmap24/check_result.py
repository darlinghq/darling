#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the pixmap24 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
LIMIT = 1 << 24
if len(data) != 32:
    bad.append("the result record is %d bytes, not 32 (the application did not reach its end)" % len(data))
else:
    magic, handle, master, size, table, tmaster, tsize, pixel_size = struct.unpack(">4sLLLLLLh", data[:30])
    if magic != b"PXM1":
        bad.append("bad magic %r" % magic)
    # a program with 24-bit addressing reaches only its 16 MB (Inside Macintosh: Memory)
    if handle == 0 or handle >= LIMIT:
        bad.append("NewPixMap gave the handle 0x%08x, not one in the program's 16 MB" % handle)
    if master == 0 or master >= LIMIT:
        bad.append("the pixel map's master pointer is 0x%08x" % master)
    # the PixMap record is 50 bytes (Imaging With QuickDraw)
    if size < 50:
        bad.append("GetHandleSize of the pixel map gave %d, not at least 50" % size)
    if table == 0 or table >= LIMIT or tmaster == 0 or tmaster >= LIMIT:
        bad.append("the pixel map's colour table handle is 0x%08x, its master pointer 0x%08x" % (table, tmaster))
    # a ColorTable has an 8-byte header
    if tsize < 8:
        bad.append("GetHandleSize of the colour table gave %d, not at least 8" % tsize)
if bad:
    print("FAIL: pixmap24")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: pixmap24")
