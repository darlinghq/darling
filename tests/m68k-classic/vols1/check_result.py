#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the volumes fixture (vols1): usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    d = open(path, "rb").read()
except OSError:
    d = b""
if len(d) != 76:
    bad.append("the result record is %d bytes, not 76 (the application did not reach its end)" % len(d))
else:
    u16 = lambda at: struct.unpack(">H", d[at:at + 2])[0]
    s16 = lambda at: struct.unpack(">h", d[at:at + 2])[0]
    u32 = lambda at: struct.unpack(">I", d[at:at + 4])[0]
    if d[:4] != b"VOL1":
        bad.append("bad magic %r" % d[:4])
    if u16(4) < 2:
        bad.append("PBHGetVInfo lists %d volumes by index, not at least 2 (the startup volume and the attached image)" % u16(4))
    if u16(6) < 2:
        bad.append("the volume ClassicFixture is not among the volumes PBHGetVInfo lists (index %d)" % u16(6))
    else:
        vref = s16(8)
        if vref >= -100:
            bad.append("the volume ClassicFixture has vRefNum %d, not one below the startup volume's -100" % vref)
        if u16(10) & 0x8000 == 0:
            bad.append("ioVAtrb of ClassicFixture is 0x%04x: the read-only image's volume must be software locked (0x8000)" % u16(10))
        if u16(12) != 0x4244:
            bad.append("ioVSigWord of ClassicFixture is 0x%04x, not 0x4244" % u16(12))
        if s16(14) != 0 or u32(16) != 2 or u32(20) != 1:
            bad.append("GetCatInfo of the root directory (dirID 2) with the volume's number: error %d, directory ID %d, parent ID %d (0, 2 and 1 expected)"
                       % (s16(14), u32(16), u32(20)))
        if d[24 + 1:24 + 1 + d[24]] != b"ClassicFixture":
            bad.append("the root directory's name is %r, not 'ClassicFixture'" % d[25:25 + d[24]])
        if s16(44) != -43:
            bad.append("GetCatInfo of dirID 1 (the parent of the root) with the volume's number gave %d, not fnfErr (-43)" % s16(44))
        if s16(46) != 0 or s16(48) != vref:
            bad.append("GetCatInfo of the full path ClassicFixture:Nested:Cafe gave error %d and volume %d (0 and %d expected)" % (s16(46), s16(48), vref))
        if s16(50) != 0:
            bad.append("HOpen of :Nested:Cafe on the volume gave %d" % s16(50))
        elif s16(52) not in (0, -39) or u32(54) != 15 or d[58:73] != b"Plain spelling\n":
            bad.append("reading the file gave error %d, %d bytes, %r (0, 15 bytes and 'Plain spelling\\n' expected)" % (s16(52), u32(54), d[58:74]))
if bad:
    print("FAIL: vols1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: vols1")
