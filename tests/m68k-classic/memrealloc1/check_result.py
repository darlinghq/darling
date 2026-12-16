#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the ReallocateHandle and EmptyHandle fixture (memrealloc1): usage check_result.py RESULT EXIT_STATUS. Prints PASS or
FAIL lines and exits 0 or 1. The expected results are those of Inside Macintosh: Memory ("Allocating and Releasing Relocatable Blocks"): noErr (0),
memFullErr (-108), nilHandleErr (-109) and memPurErr (-112)."""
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
if len(data) != 36:
    bad.append("the result record is %d bytes, not 36 (the application did not reach its end)" % len(data))
else:
    magic, e_empty, master_empty, e_realloc, size, has_block, data8, e_full, master_full = struct.unpack(">4shihhh8shi", data[:30])
    e_locked, locked_has, e_nil = struct.unpack(">hhh", data[30:36])
    if magic != b"MRH1":
        bad.append("bad magic %r" % magic)
    if e_empty != 0 or master_empty != 0:
        bad.append("EmptyHandle gave %d and left the master pointer 0x%x, not noErr and NIL" % (e_empty, master_empty))
    if e_realloc != 0 or size != 32 or has_block != 1:
        bad.append("ReallocateHandle(32) gave %d, a handle of %d bytes with%s a block, not noErr and 32 bytes with a block" % (
            e_realloc, size, "" if has_block else "out"))
    if data8 != b"ZYXWVUTS":
        bad.append("the bytes written to the new block read back as %r, not 'ZYXWVUTS'" % data8)
    if e_full != -108 or master_full != 0:
        bad.append("ReallocateHandle(0x70000000) gave %d and master pointer 0x%x, not memFullErr (-108) and NIL" % (e_full, master_full))
    if e_locked != -112 or locked_has != 1:
        bad.append("EmptyHandle on a locked handle gave %d and %s the block, not memPurErr (-112) and the block kept" % (
            e_locked, "kept" if locked_has else "lost"))
    if e_nil != -109:
        bad.append("EmptyHandle on a NIL handle gave %d, not nilHandleErr (-109)" % e_nil)
if bad:
    print("FAIL: memrealloc1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: memrealloc1")
