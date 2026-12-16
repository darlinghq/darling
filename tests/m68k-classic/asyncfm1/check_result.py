#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the asyncfm1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1.
The record lists D0 and ioResult of each call (and for some a flag or value it answered). The expectations are Inside Macintosh: Files:
- an asynchronous call is complete when the trap returns here (the layer does the work at once), with ioResult the final result, and a completion
  routine (A0 the parameter block, D0 the result) called once; D0 of the trap is the result;
- the synchronous additions: result codes of the book (fLckedErr -45 on a locked file, rfNumErr -51 for a reference number that is not open, nsvErr
  -35 and fBsyErr -47 for OffLine, nsDrvErr -56 and volOnLinErr -55 for MountVol)."""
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
SIZE = 216
if len(data) != SIZE:
    bad.append("the result record is %d bytes, not %d (the application did not reach its end)" % (len(data), SIZE))
else:
    magic, calls, lastd0, bada0, badres, pbaddr = struct.unpack(">4sHhHHI", data[:16])
    vals = list(struct.unpack(">%dh" % ((SIZE - 16) // 2), data[16:]))
    if magic != b"AFM1":
        bad.append("bad magic %r" % magic)
    if calls != 5:
        bad.append("the completion routine ran %d times, not 5 (PBHRename, PBRstFLock, PBGetVol, PBOpenWD, the second PBLockRange)" % calls)
    if lastd0 != -51:
        bad.append("the completion routine of the last call saw D0 = %d, not rfNumErr -51" % lastd0)
    if bada0 or badres:
        bad.append("completion routine calls with A0 not the parameter block: %d; with ioResult not equal to D0: %d" % (bada0, badres))
    # (name, expected): a pair (D0, ioResult) is "r:NAME:value", a single value "w:NAME:value"
    drive = vals[19]
    plan = [
        ("r", "PBHRenameAsync AFM1A->AFM1B", 0), ("r", "GetFInfo of the old name", -43), ("r", "GetFInfo of the new name", 0),
        ("r", "PBSetFLockAsync", 0), ("r", "Delete of the locked file (fLckedErr)", -45), ("r", "PBRstFLockAsync", 0),
        ("r", "PBGetVolAsync", 0), ("w", "PBGetVolAsync answered a reference number", 1),
        ("r", "PBSetVolAsync", 0), ("r", "PBHGetVInfoAsync", 0), ("w", "drive number (unchecked)", None),
        ("r", "PBDirCreateAsync", 0), ("w", "PBDirCreateAsync answered a directory ID", 1),
        ("r", "PBOpenWDAsync", 0), ("w", "PBOpenWDAsync answered a reference number", 1),
        ("r", "PBGetWDInfoAsync", 0), ("w", "the working directory names the folder", 1),
        ("r", "PBCatMoveAsync of AFM1B into the folder", 0), ("r", "GetFInfo of AFM1B by the working directory", 0),
        ("r", "GetFInfo of AFM1B in the default directory", -43),
        ("r", "Open by the working directory", 0), ("w", "Open answered a reference number", 1),
        ("r", "PBGetFCBInfoAsync", 0), ("w", "the FCB's parent is the folder", 1),
        ("r", "PBLockRangeAsync", 0), ("r", "PBUnlockRange", 0), ("r", "PBLockRangeAsync, reference number not open", -51),
        ("r", "PBHGetVolParmsAsync", 0), ("w", "PBHGetVolParmsAsync answered bytes", 1),
        ("r", "Close", 0),
        ("r", "PBOpenDFAsync", 0), ("w", "PBOpenDFAsync answered a reference number", 1), ("r", "Close", 0),
        ("r", "PBHOpenDeny", 0), ("w", "PBHOpenDeny answered a reference number", 1), ("r", "Close", 0),
        ("r", "PBExchangeFiles", 0), ("w", "length of AFM1E after the exchange", 9), ("w", "length of AFM1F after the exchange", 3),
        ("r", "PBHGetDirAccess", 0),
        ("r", "PBHMapID of 0", 0), ("w", "PBHMapID answered a name", 1), ("r", "PBHMapName of that name", 0), ("w", "PBHMapName answered ID 0", 1),
        ("r", "PBOffLine of the startup volume (fBsyErr)", -47), ("r", "PBOffLine of a volume that is not there (nsvErr)", -35),
        ("r", "PBMountVol of the startup volume's drive", -55 if drive != 0 else -56), ("r", "PBMountVol of drive 99 (nsDrvErr)", -56),
        ("r", "PBMountVol of drive 0 (nsDrvErr)", -56),
        ("w", "FSMakeFSSpec", 0), ("w", "FSpSetFLock", 0), ("r", "Delete of the locked AFM1E (fLckedErr)", -45), ("w", "FSpRstFLock", 0),
        ("w", "FSpExchangeFiles", 0), ("w", "length of AFM1E after the second exchange", 3), ("w", "length of AFM1F after the second exchange", 9),
        ("w", "FSpCatMove of AFM1F into the folder", 0), ("r", "GetFInfo of AFM1F by the working directory", 0),
        ("r", "GetFInfo of AFM1F in the default directory", -43),
    ]
    i = 0
    for kind, name, want in plan:
        if kind == "r":
            d0, ior = vals[i], vals[i + 1]
            i += 2
            if want is not None and (d0 != want or ior != want):
                bad.append("%s: D0 %d and ioResult %d, expected %d" % (name, d0, ior, want))
        else:
            v = vals[i]
            i += 1
            if want is not None and v != want:
                bad.append("%s: %d, expected %d" % (name, v, want))
if bad:
    print("FAIL: asyncfm1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: asyncfm1")
