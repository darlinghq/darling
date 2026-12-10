#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the old-style File Manager fixture (files1) and the files it leaves: usage check_result.py WORKDIR EXIT_STATUS.
Prints PASS or FAIL lines and exits 0 or 1."""
import os
import struct
import sys

work, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(os.path.join(work, "FIL1.result"), "rb").read()
except OSError:
    data = b""
if len(data) != 280:
    bad.append("the result record is %d bytes, not 280 (the application did not reach its end)" % len(data))
else:
    v = struct.unpack(">4s" + "i" * 69, data)
    if v[0] != b"FIL1":
        bad.append("bad magic %r" % v[0])
    cyc = ["create", "create again", "open", "write", "write count", "setEOF", "getEOF", "EOF", "setFPos", "read", "read count",
           "read data", "getFPos", "position", "close", "setFInfo", "getFInfo", "type", "creator", "length", "file number", "rename",
           "getFInfo of the old name", "getFInfo of the new name", "delete"]
    want = [0, -48, 0, 0, 5, 0, 0, 3, 0, 0, 2, 0x454C, 0, 3, 0, 0, 0, 0x54455854, 0x46495831, 3, None, 0, -43, 0, None]
    for scope, (base, what, delete) in enumerate([(1, "by name in the default directory", True), (26, "through a working directory", False)]):
        w = list(want)
        w[24] = 0 if delete else 0x7FFF
        for i, name in enumerate(cyc):
            got = v[base + i]
            if w[i] is None:
                if name == "file number" and got == 0:
                    bad.append("%s: GetFInfo gave file number 0 (%s)" % (name, what))
            elif got != w[i]:
                bad.append("%s: %s answered %d (0x%x), not %d (%s)" % (what, name, got, got & 0xFFFFFFFF, w[i], what))
    x = {n: v[51 + i] for i, n in enumerate(["DirCreate", "directory ID", "OpenWD", "working directory", "GetWDInfo", "its directory ID",
                                             "its volume", "its user", "GetVInfo through it", "FlushVol through it", "GetVol", "its vRefNum",
                                             "SetVol", "Create in the default directory after SetVol", "SetVol back", "Eject",
                                             "CloseWD", "Create through the closed working directory", "GetVol after SetVol"])}
    for n in ["DirCreate", "OpenWD", "GetWDInfo", "GetVInfo through it", "FlushVol through it", "GetVol", "SetVol",
              "Create in the default directory after SetVol", "SetVol back", "CloseWD"]:
        if x[n] != 0:
            bad.append("%s answered %d, not noErr" % (n, x[n]))
    if x["directory ID"] <= 2:
        bad.append("DirCreate answered the directory ID %d, which is no new directory" % x["directory ID"])
    if x["working directory"] == 0 or x["working directory"] == -100:
        bad.append("OpenWD answered the reference number %d, not a working directory's" % x["working directory"])
    if x["its directory ID"] != x["directory ID"]:
        bad.append("GetWDInfo answered the directory ID %d, not %d" % (x["its directory ID"], x["directory ID"]))
    if x["its volume"] != -100:
        bad.append("GetWDInfo answered the volume %d, not -100" % x["its volume"])
    if x["its user"] != 0x46494C31:
        bad.append("GetWDInfo answered the user 0x%x, not FIL1" % (x["its user"] & 0xFFFFFFFF))
    if x["GetVol after SetVol"] != x["working directory"]:
        bad.append("GetVol after SetVol to the working directory answered %d, not its number %d" % (x["GetVol after SetVol"], x["working directory"]))
    if x["Eject"] != -47:
        bad.append("Eject of the startup volume answered %d, not -47 (GUESS F2)" % x["Eject"])
    if x["Create through the closed working directory"] != -35:
        bad.append("Create through a closed working directory answered %d, not nsvErr (-35)" % x["Create through the closed working directory"])
    # the files: the cycle in the default directory leaves nothing, the other one leaves keep.txt (HEL), SetVol made setvol.txt there
    keep = os.path.join(work, "files1.dir", "keep.txt")
    try:
        if open(keep, "rb").read() != b"HEL":
            bad.append("keep.txt in the directory of the working directory does not hold HEL")
    except OSError:
        bad.append("keep.txt is not in the directory of the working directory")
    if not os.path.exists(os.path.join(work, "files1.dir", "setvol.txt")):
        bad.append("setvol.txt, created by name after SetVol to the working directory, is not in its directory")
    for n in ["f1a", "f1b", "setvol.txt", "keep.txt", "w1a"]:
        if os.path.exists(os.path.join(work, n)):
            bad.append("%s is in the default directory, where no call made it" % n)
if bad:
    print("FAIL: files1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: files1")
