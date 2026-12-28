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
if len(data) != 84:
    bad.append("the result record is %d bytes, not 84 (the application did not reach its end)" % len(data))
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
    newref, topref2, nextref, afterref = struct.unpack(">hhhh", data[76:])
    if newref <= 0:
        bad.append("_OpenResFile of the second resource file answered %d" % newref)
    elif (topref2, nextref, afterref) != (newref, curap, curap):
        bad.append("with the second file (%d) open the chain led to %d then %d, after closing it to %d; the application's file is %d"
                   % (newref, topref2, nextref, afterref, curap))
    if d2 != 0x434F4445:
        bad.append("D2 was 'CODE' before _GetResource and 0x%08x after it" % d2)
if bad:
    print("FAIL: topmap1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: topmap1")
