#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the low-memory fixture (lowmem1): usage check_result.py RESULT EXIT_STATUS.
Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 84:
    bad.append("the result record is %d bytes, not 84 (the application did not reach its end)" % len(data))
else:
    (magic, dbl, caret, row, rowbytes, monkey, paint, mask, offset, aph, msg, count, theport, black, white, gray, lo3, strip, soundglue) = \
        struct.unpack(">4sIIHHHHIIIHHIIIIIII", data[:64])
    minusone, dbra, scc, scsi, vres, hres, curres, noalert, cleared = struct.unpack(">I5H2hH", data[64:])
    if magic != b"LMG1":
        bad.append("bad magic %r" % magic)
    if dbl != 32 or caret != 32:
        bad.append("DoubleTime is %d and CaretTime %d, not 32 and 32 ticks" % (dbl, caret))
    if row == 0 or row != rowbytes:
        bad.append("ScreenRow is %d but qd.screenBits.rowBytes is %d" % (row, rowbytes))
    if monkey != 0xFFFF:
        bad.append("MonkeyLives is 0x%04x, not 0xffff (GUESS.tsv C44: a program reads a word of 0 or more as a test tool running)" % monkey)
    if paint != 0xFFFF:
        bad.append("PaintWhite is 0x%04x, not TRUE (0xffff)" % paint)
    if (mask, offset) != (0xFFFFFFFF, 0):
        bad.append("MouseMask is 0x%08x and MouseOffset 0x%08x, not an identity (0xffffffff, 0)" % (mask, offset))
    if aph == 0:
        bad.append("AppParmHandle is NIL, not a handle to Finder information with no files")
    elif (msg, count) != (0, 0):
        bad.append("the Finder information of AppParmHandle has message %d and %d files, not appOpen (0) and none" % (msg, count))
    if theport != 0:
        bad.append("qd.thePort is 0x%08x after InitGraf, not NIL" % theport)
    if lo3 != 0x00FFFFFF:
        bad.append("Lo3Bytes is 0x%08x, not 0x00ffffff (Inside Macintosh volume I, Memory Manager)" % lo3)
    if strip != 0x00123456:
        bad.append("0x80123456 stripped with the ROM85 test and Lo3Bytes is 0x%08x, not 0x00123456" % strip)
    if black != 0xFFFFFFFF or white != 0 or gray != 0xAA55AA55:
        bad.append("qd.black, qd.white and qd.gray start with 0x%08x, 0x%08x and 0x%08x, not 0xffffffff, 0 and 0xaa55aa55" % (black, white, gray))
    if soundglue != 0xFFFFFFFF:
        bad.append("SoundGlue is 0x%08x, not the unavailable sentinel 0xffffffff (QUIRK C158)" % soundglue)
    if minusone != 0xFFFFFFFF:
        bad.append("MinusOne is 0x%08x, not the Memory Manager's long constant 0xffffffff" % minusone)
    if (dbra, scc, scsi) != (4166, 1000, 1000):
        bad.append("TimeDBRA, TimeSCCDB and TimeSCSIDB are %d, %d and %d, not 4166, 1000 and 1000 (GUESS.tsv C176)" % (dbra, scc, scsi))
    if (vres, hres) != (72, 72):
        bad.append("ScrVRes and ScrHRes are %d and %d, not 72 dots per inch" % (vres, hres))
    if curres <= 0:
        bad.append("CurResFile is %d, not the application's resource file" % curres)
    if noalert != -1:
        bad.append("StopAlert without an ALRT resource returned %d, not -1 (Macintosh Toolbox Essentials, StopAlert)" % noalert)
    if cleared != 1:
        bad.append("NewHandleClear gave no block of zeros")
if bad:
    print("FAIL: lowmem1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: lowmem1")
