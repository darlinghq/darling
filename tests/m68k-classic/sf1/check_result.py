#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the Standard File fixture (sf1): usage check_result.py RESULT [EXIT_STATUS [x11|wayland]]. Prints PASS or FAIL lines and
exits 0 or 1. See drive.py for the dialogs and what the user did in them."""
import struct
import sys

path = sys.argv[1]
rc = int(sys.argv[2]) if len(sys.argv) > 2 else 0
chosen = not (len(sys.argv) > 3 and sys.argv[3] == "wayland")  # on Wayland the user cancels dialog 2: no pointer can be injected
bad = []
try:
    d = open(path, "rb").read()
except OSError:
    d = b""
if len(d) != 160:
    print("FAIL: sf1")
    print("  the result record is %d bytes, not 160 (the application did not reach its first dialog)" % len(d))
    sys.exit(1)
u16 = lambda at: struct.unpack(">H", d[at:at + 2])[0]
s16 = lambda at: struct.unpack(">h", d[at:at + 2])[0]
u32 = lambda at: struct.unpack(">I", d[at:at + 4])[0]
pstr = lambda at: d[at + 1:at + 1 + d[at]]
if d[:4] != b"SFP1":
    bad.append("bad magic %r" % d[:4])
if rc != 0:
    bad.append("the launcher exited with status %d" % rc)
if u16(4) != 5:
    bad.append("the application stopped at dialog %d: it did not get past it" % u16(4))
# 1 StandardPutFile
if u16(6) != 1:
    bad.append("StandardPutFile: sfGood is %d, not 1 (the user typed a name and accepted)" % u16(6))
if pstr(10) != b"sf1out":
    bad.append("StandardPutFile: sfFile.name is %r, not 'sf1out' (the name the user typed)" % pstr(10))
if u16(8) != 0:
    bad.append("StandardPutFile: sfReplacing is %d for a name that is not in use" % u16(8))
if s16(42) == 0 or u32(44) == 0:
    bad.append("StandardPutFile: the file specification has volume %d and parent directory %d" % (s16(42), u32(44)))
# 2 StandardGetFile with the type list {'TEXT'} and a file filter that hides names that start with "h"
if chosen:
    if u16(48) != 1:
        bad.append("StandardGetFile: sfGood is %d, not 1 (the user chose alpha.txt)" % u16(48))
    if pstr(54) != b"alpha.txt":
        bad.append("StandardGetFile: sfFile.name is %r, not 'alpha.txt'" % pstr(54))
    if d[50:54] != b"TEXT":
        bad.append("StandardGetFile: sfType is %r, not 'TEXT' (the Finder type of the file)" % d[50:54])
    if u16(86) != 0:
        bad.append("StandardGetFile: sfIsFolder is set")
elif u16(48) != 0 or d[50:86] != bytes(36):
    bad.append("StandardGetFile: the record is not zero after the user cancelled")
if u16(88) < 2:
    bad.append("the file filter ran %d times, not at least 2 (for each file of the type 'TEXT': alpha.txt and hide.txt)" % u16(88))
if u16(90) != 3:
    bad.append("the file filter saw the names 0x%x, not 0x3 (alpha.txt, hide.txt and not beta.dat, which the type list leaves out)" % u16(90))
if u32(92) != 5:
    bad.append("the CInfoPBRec the file filter was given has ioFlLgLen %d, not 5 (the size of alpha.txt)" % u32(92))
if u16(96) & 0x10:
    bad.append("the CInfoPBRec the file filter was given says a directory (ioFlAttrib %02x)" % u16(96))
if s16(98) == 0 or (chosen and s16(98) != s16(100)):
    bad.append("the file filter's ioVRefNum %d is not the volume of sfFile (%d)" % (s16(98), s16(100)))
if chosen and u32(152) != u32(44):
    bad.append("the file StandardGetFile chose is in directory %d, not in the one StandardPutFile saved in (%d)" % (u32(152), u32(44)))
# 3 SFGetFile: cancelled; the hook saw its first and last call
if u16(102) != 0:
    bad.append("SFGetFile: good is %d after the user cancelled" % u16(102))
if u16(104) != 3:
    bad.append("the dialog hook of SFGetFile saw 0x%x, not 0x3 (the first call, -1, and the last call, -2, and no other item)" % u16(104))
# 4 SFPutFile
if u16(106) != 1:
    bad.append("SFPutFile: good is %d, not 1 (the user accepted the proposed name)" % u16(106))
if pstr(108) != b"second":
    bad.append("SFPutFile: fName is %r, not 'second' (the name the application proposed)" % pstr(108))
if not -32767 <= s16(140) <= -32728:
    bad.append("SFPutFile: vRefNum is %d, not a working directory reference number of the classic layer's table" % s16(140))
if u16(142) != 0:
    bad.append("SFPutFile: version is %d, not 0" % u16(142))
if u32(144) != u32(44) or s16(148) != -s16(42):
    bad.append("CurDirStore is %d and SFSaveDisk %d after the last dialog: not the directory and the negated volume of its file (%d, %d)"
               % (u32(144), s16(148), u32(44), -s16(42)))
if bad:
    print("FAIL: sf1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: sf1")
