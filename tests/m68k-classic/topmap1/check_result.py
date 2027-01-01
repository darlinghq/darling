#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the topmap1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 152:
    bad.append("the result record is %d bytes, not 152 (the application did not reach its end)" % len(data))
else:
    (magic, curap, mapref, topmap, rerr, eerr, rcount, eof, filehead, maphead, serr, r2err,
     filefields, mapfields, d2) = struct.unpack(">4shhLhhLL16s16shh6s6sL", data[:76])
    if magic != b"TMP1":
        bad.append("bad magic %r" % magic)
    if curap <= 0:
        bad.append("CurApRefNum is %d" % curap)
    # the File Manager reads the application's resource file through CurApRefNum (Inside Macintosh: Files, Read, GetEOF, SetFPos)
    if rerr != 0 or rcount != 16:
        bad.append("_Read of 16 bytes at 0 through CurApRefNum gave error %d, %d bytes" % (rerr, rcount))
    data_off, map_off, data_len, map_len = struct.unpack(">LLLL", filehead)
    if eerr != 0 or eof == 0:
        bad.append("_GetEOF of CurApRefNum gave error %d, end of file %d" % (eerr, eof))
    elif rerr == 0 and not (map_off + map_len <= eof and data_off + data_len <= eof and map_len >= 28):
        bad.append("the header read through CurApRefNum is not a resource header of a %d-byte fork: %s" % (eof, filehead.hex()))
    if serr != 0 or r2err != 0:
        bad.append("_SetFPos to the map gave %d, _Read at the mark %d" % (serr, r2err))
    # TopMapHndl: the map of the application's file, as the file has it, with its reference number (Inside Macintosh volume I, The Resource Manager)
    if topmap == 0:
        bad.append("TopMapHndl is NIL")
    else:
        if mapref != curap:
            bad.append("the map's file reference number is %d, CurApRefNum %d" % (mapref, curap))
        if maphead != filehead:
            bad.append("the map in memory starts with %s, the file's resource header is %s" % (maphead.hex(), filehead.hex()))
        if mapfields != filefields:
            bad.append("the map's attributes and list offsets are %s in memory, %s in the file" % (mapfields.hex(), filefields.hex()))
    # QUIRK (GUESS.tsv C66): D2 comes back from a Toolbox trap as the program had it
    # the chain after each step: newest first, the application's file last, then NIL (six words of zero follow the last reference number)
    second, third, fourth, fifth = struct.unpack(">4h", data[138:146])
    if min(second, third, fourth, fifth) <= 0:
        bad.append("the four opens answered %d %d %d %d" % (second, third, fourth, fifth))
    else:
        for at, step, want in ((76, "with four files opened", [fifth, fourth, third, second, curap]),
                               (88, "after closing one in the middle", [fifth, fourth, second, curap]),
                               (100, "after closing the top one", [fourth, second, curap]),
                               (112, "after UseResFile", [fourth, second, curap]),
                               (124, "after closing the rest", [curap])):
            got = list(struct.unpack(">6h", data[at:at + 12]))
            if got != want + [0] * (6 - len(want)):
                bad.append("%s the chain is %s, not %s" % (step, got, want))
        curmap = struct.unpack(">h", data[136:138])[0]
        if curmap != second:
            bad.append("CurMap is %d after UseResFile(%d)" % (curmap, second))
    if struct.unpack(">L", data[148:152])[0] != 1:
        bad.append("the program did not get past closing files whose maps it had damaged")
    if d2 != 0x434F4445:
        bad.append("D2 was 'CODE' before _GetResource and 0x%08x after it" % d2)
if bad:
    print("FAIL: topmap1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: topmap1")
