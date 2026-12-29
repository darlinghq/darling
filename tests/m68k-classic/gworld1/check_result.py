#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the offscreen world fixture (gworld1): usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and
exits 0 or 1. The painted rectangle is black on a white world: an 8-bit world with the default colour table has white at index 0 and black
at 255, a 32-bit world has the colour in the low 24 bits of a pixel."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 64:
    bad.append("the result record is %d bytes, not 64 (the application did not reach its end)" % len(data))
else:
    magic, restored, curgw, upd = struct.unpack(">4sHHI", data[:12])
    if magic != b"GWD1":
        bad.append("bad magic %r" % magic)
    if restored != 1:
        bad.append("SetGWorld(old port) did not make GetGWorld give the old port again")
    if curgw != 3:
        bad.append("after SetGWorld(world), GetGWorld %s give the world and GetPort %s" % (
            "did" if curgw & 1 else "did not", "did" if curgw & 2 else "did not"))
    if upd & 0x80000000:
        bad.append("UpdateGWorld for the same size and depth returned gwFlagErr (0x%08x)" % upd)
    for name, off, image, depth, black, white in (("8-bit", 16, 48, 8, 0xFF, 0x00), ("32-bit", 32, 56, 32, 0x000000, 0xFFFFFF)):
        err, lock, pdepth, rowbytes, inside, outside = struct.unpack(">hHHHII", data[off:off + 16])
        handle, _, size = struct.unpack(">HHi", data[image:image + 8])
        # the pixel image is a relocatable block of the heap (Inside Macintosh: Imaging With QuickDraw, "Offscreen Graphics Worlds")
        if handle != 1:
            bad.append("%s world: RecoverHandle of the base address gave no handle of the pixel image" % name)
        elif size < rowbytes * 16:
            bad.append("%s world: the pixel image's block is %d bytes, less than 16 rows of %d" % (name, size, rowbytes))
        mask = 0xFF if depth == 8 else 0xFFFFFF
        if err != 0:
            bad.append("%s world: NewGWorld returned %d" % (name, err))
        if lock != 1:
            bad.append("%s world: LockPixels returned %d, not TRUE" % (name, lock))
        if pdepth != depth:
            bad.append("%s world: the pixel map's pixelSize is %d" % (name, pdepth))
        if rowbytes < 16 * depth // 8:
            bad.append("%s world: rowBytes %d is too small for 16 pixels" % (name, rowbytes))
        if inside & mask != black:
            bad.append("%s world: the painted pixel is 0x%x, not 0x%x" % (name, inside, black))
        if outside & mask != white:
            bad.append("%s world: the erased pixel is 0x%x, not 0x%x" % (name, outside, white))
if bad:
    print("FAIL: gworld1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: gworld1")
