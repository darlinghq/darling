#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the scriptutil1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1.

The ScriptUtil trap (0xA8B5) takes a selector on the stack (Inside Macintosh: Text, Script Manager). A system with only the Roman script answers: the variable
a program sets is read back, FontScript and IntlScript are the Roman script (0), CharType of 'A' says an upper case ASCII letter (0x4001), SetScriptVariable
for the Roman script succeeds, an odd verb is smBadVerb (-1), InitDateCache succeeds, LongSecondsToDate of 0 is Friday 1 January 1904, and StringToDate reads
12/22/2026 with the United States formats."""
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
if len(data) != 36:
    bad.append("the result record is %d bytes, not 36 (the application did not reach its end)" % len(data))
else:
    magic, set_, get, font, intl, ctype, setsv, badverb, cache, year, dow = struct.unpack(">4shlhhhhhhhh", data[:26])
    sdstat, sdused, sdyear, sdmonth, sdday = struct.unpack(">hhhhh", data[26:36])
    if magic != b"SUT1":
        bad.append("bad magic %r" % magic)
    want = (("SetScriptManagerVariable(8, 5)", set_, 0), ("GetScriptManagerVariable(8) after it", get, 5), ("FontScript", font, 0), ("IntlScript", intl, 0),
            ("CharType('A')", ctype, 0x4001), ("SetScriptVariable(0, 4, 5)", setsv, 0), ("SetScriptManagerVariable(1, 5)", badverb, -1),
            ("InitDateCache", cache, 0), ("the year of LongSecondsToDate(0)", year, 1904), ("its day of the week", dow, 6),
            ("StringToDate status", sdstat, 0), ("its length used", sdused, 10), ("its year", sdyear, 2026), ("its month", sdmonth, 12),
            ("its day", sdday, 22))
    for name, got, expect in want:
        if got != expect:
            bad.append("%s is %d, not %d" % (name, got, expect))
if bad:
    print("FAIL: scriptutil1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: scriptutil1")
