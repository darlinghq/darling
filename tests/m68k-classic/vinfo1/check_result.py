#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the volume information fixture vinfo1: usage check_result.py RESULT.
PBGetVInfo, the call without the H, fills the 64-byte volume parameter block of Inside Macintosh: Files and nothing after it: a program keeps the
block in a stack frame, and the bytes after it are other data of the program (the HFS record of PBHGetVInfo is longer, 128 bytes, and a call that
used it would overwrite them). The volume's allocation block size and count are in the old record, at offsets 48 and 46.
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

bad = []
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) != 32:
    bad.append("the result record is %d bytes, not 32 (the application did not reach its end)" % len(data))
else:
    magic, stage = struct.unpack(">4sH", data[:6])
    if magic != b"VIN1":
        bad.append("bad magic %r" % magic)
    if stage != 3:
        bad.append("the application stopped at stage %d of 3" % stage)
    for label, off in (("the default volume", 6), ("the first volume by index", 18)):
        err, dirty, vref, alsize, nal = struct.unpack(">hhhIH", data[off:off + 12])
        if err != 0:
            bad.append("PBGetVInfo of %s gave %d" % (label, err))
        if dirty != 0:
            bad.append("PBGetVInfo of %s changed %d of the 128 bytes after its 64-byte parameter block" % (label, dirty))
        if vref == 0:
            bad.append("PBGetVInfo of %s gave no volume reference number" % label)
        if alsize == 0 or alsize % 512 != 0:
            bad.append("PBGetVInfo of %s gave an allocation block size of %d (a multiple of 512 expected)" % (label, alsize))
        if nal == 0:
            bad.append("PBGetVInfo of %s gave no allocation blocks" % label)
if bad:
    print("FAIL: vinfo1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: vinfo1")
