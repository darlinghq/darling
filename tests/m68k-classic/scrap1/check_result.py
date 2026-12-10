#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the Scrap Manager fixture (scrap1): usage check_result.py RESULT EXIT_STATUS [PRE], where PRE is the
text another program put on the scrap before the fixture ran (the fixture must have read it), or - for none.
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
pre = sys.argv[3] if len(sys.argv) > 3 and sys.argv[3] != "-" else None
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 68:
    bad.append("the result record is %d bytes, not 68 (the application did not reach its end)" % len(data))
else:
    (magic, pre_len, pre_data, info_size, zero, zero_count, zero_size, put1, put2, info_after, get_len, get_data,
     get_tail, get_off, get_nil, get_none, load, state) = struct.unpack(">4siIIiHHiiIiIIiiiiH", data[:66])
    if magic != b"SCP1":
        bad.append("bad magic %r" % magic)
    if pre is not None:
        if pre_len != len(pre) or pre_data != struct.unpack(">I", pre.encode()[:4])[0]:
            bad.append("GetScrap before anything gave length %d and 0x%08x, not the %d bytes %r that another program put there"
                       % (pre_len, pre_data, len(pre), pre))
        if info_size != len(pre):
            bad.append("InfoScrap's scrapSize is %d at the start, not %d (what is on the scrap)" % (info_size, len(pre)))
    elif pre_len > 0 and info_size <= 0:
        bad.append("GetScrap found %d bytes but InfoScrap's scrapSize is %d" % (pre_len, info_size))
    if zero != 0:
        bad.append("ZeroScrap answered %d, not noErr" % zero)
    if zero_count != 1:
        bad.append("scrapCount changed by %d after ZeroScrap, not 1" % zero_count)
    if zero_size != 0:
        bad.append("scrapSize is %d after ZeroScrap, not 0" % zero_size)
    if (put1, put2) != (0, 0):
        bad.append("PutScrap answered %d and %d, not noErr" % (put1, put2))
    if info_after != 15:
        bad.append("scrapSize is %d after putting 11 and 4 bytes, not 15" % info_after)
    if get_len != 11:
        bad.append("GetScrap('TEXT') answered %d, not 11" % get_len)
    if struct.pack(">I", get_data) != b"Hell" or struct.pack(">I", get_tail) != b"crap":
        bad.append("the handle holds %r ... %r after GetScrap, not 'Hell' ... 'crap'" % (struct.pack(">I", get_data), struct.pack(">I", get_tail)))
    if get_off != 0:
        bad.append("GetScrap's offset is %d, not 0" % get_off)
    if get_nil != 11:
        bad.append("GetScrap with a NIL handle answered %d, not the length 11" % get_nil)
    if get_none != -102:
        bad.append("GetScrap('PICT') answered %d, not noTypeErr (-102)" % get_none)
    if load != 0:
        bad.append("LoadScrap and UnloadScrap answered %d, not noErr" % load)
    if state <= 0:
        bad.append("scrapState is %d after LoadScrap, not in memory (> 0)" % state)
if bad:
    print("FAIL: scrap1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: scrap1")
