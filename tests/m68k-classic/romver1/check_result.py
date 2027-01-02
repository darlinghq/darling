#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the romver1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG MODEL. Prints PASS or FAIL lines and exits 0 or 1.

A program that checks the ROM reads ROM85 (0x28E: the high bit is set for the 64K ROM) and the ROM version word at ROMBase + 8 (Inside Macintosh
volume V, Compatibility Guidelines, and Technical Note OV04). The word at ROMBase + 8 is the version of the ROM of the machine that Gestalt 'mach'
names: 0x0075 for the Macintosh Plus (a 68000 or 68010), 0x0078 for the Macintosh II (68020), 0x067C for the Macintosh IIci and the Quadra 700
(68030, 68040); Gestalt 'romv' answers the same number."""
import struct
import sys

path, rc, log, model = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
want_rom, want_mach = {"68000": (0x0075, 4), "68010": (0x0075, 4), "68020": (0x0078, 6), "68030": (0x067C, 11), "68040": (0x067C, 22)}[model]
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
if len(data) != 12:
    bad.append("the result record is %d bytes, not 12 (the application did not reach its end)" % len(data))
else:
    magic, rom85, romvers, romv, mach = struct.unpack(">4sHHHH", data)
    if magic != b"RMV1":
        bad.append("bad magic %r" % magic)
    if rom85 & 0x8000:
        bad.append("ROM85 is 0x%04X: the high bit says a 64K ROM" % rom85)
    if romvers != want_rom:
        bad.append("the word at ROMBase + 8 is 0x%04X, not 0x%04X" % (romvers, want_rom))
    if romv != want_rom:
        bad.append("Gestalt 'romv' is 0x%04X, not 0x%04X" % (romv, want_rom))
    if mach != want_mach:
        bad.append("Gestalt 'mach' is %d, not %d" % (mach, want_mach))
if bad:
    print("FAIL: romver1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: romver1")
