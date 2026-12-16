#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the System Folder fixture sysfolder1: usage check_result.py RESULT.
The blessed folder that a classic program reads from the Finder information of the volume (PBHGetVInfo, ioVFndrInfo, first long word) is a folder
the program can make files in, write and read back, and so is its folder Preferences (a partial pathname from it): the Classic environment of
Mac OS X gave Mac OS programs a System Folder of their own, which the user could write to.
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

bad = []
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) != 48:
    bad.append("the result record is %d bytes, not 48 (the application did not reach its end)" % len(data))
else:
    magic, stage, vinfo_err, dirid = struct.unpack(">4sHhI", data[:12])
    if magic != b"SYF1":
        bad.append("bad magic %r" % magic)
    if stage != 4:
        bad.append("the application stopped at stage %d of 4" % stage)
    if vinfo_err != 0:
        bad.append("PBHGetVInfo gave %d" % vinfo_err)
    if dirid == 0:
        bad.append("the volume's Finder information has no blessed folder (ioVFndrInfo[0] is 0)")
    for name, off in (("the System Folder", 12), ("the folder Preferences", 30)):
        create, open_w, write, open_r, read = struct.unpack(">5h", data[off:off + 10])
        back = data[off + 10:off + 18]
        for what, err in (("make the file", create), ("open it for writing", open_w), ("write it", write), ("open it for reading", open_r),
                          ("read it", read)):
            if err != 0:
                bad.append("%s: %s gave %d, not 0" % (name, what, err))
        if back != b"SYSFOLD1":
            bad.append("%s: the file reads back %r, not b'SYSFOLD1'" % (name, back))
if bad:
    print("FAIL: sysfolder1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: sysfolder1")
