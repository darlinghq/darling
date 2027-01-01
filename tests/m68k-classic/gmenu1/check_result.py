#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the gmenu1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 32:
    bad.append("the result record is %d bytes, not 32 (the application did not reach its end)" % len(data))
else:
    magic, err_missing, menu, err_after, nomenu, err_nomenu, err_res, err_named = struct.unpack(">4shLhLhhh", data[:22])
    if magic != b"GMN1":
        bad.append("bad magic %r" % magic)
    if err_named != -192:
        bad.append("ResError after GetNamedResource of a missing name is %d, not resNotFound (-192)" % err_named)
    if err_missing != 0:
        bad.append("ResError after GetResource of a type no file has is %d, not noErr" % err_missing)
    if err_res != 0:
        bad.append("ResError after a successful GetResource is %d, not noErr" % err_res)
    if menu == 0:
        bad.append("GetMenu(1000) gave NIL for a MENU resource the program has")
    if err_after != 0:
        bad.append("ResError after a successful GetMenu is %d, not noErr: a successful Resource Manager call clears it" % err_after)
    if nomenu != 0 or err_nomenu != -192:
        bad.append("GetMenu of a menu that does not exist gave 0x%08x and ResError %d, not NIL and -192" % (nomenu, err_nomenu))
if bad:
    print("FAIL: gmenu1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: gmenu1")
