#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the osflags1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1.

Bit 8 of an Operating System trap word only says whether the caller gets A0 back from the routine or its own A0 (Inside Macintosh: Operating
System Utilities, Trap Manager); the routine is the same for both words."""
import struct
import sys

SENTINEL = 0x5A5A5A5A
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
if len(data) != 64:
    bad.append("the result record is %d bytes, not 64 (the application did not reach its end)" % len(data))
else:
    (magic, total_a, contig_a, total_d, kept_d, mb_d, mb_a, free_d, free_a, mm_a, grow_a, mm_d, kept_mm_d, sys_total, sys_contig,
     _) = struct.unpack(">4s15L", data)
    if magic != b"OSF1":
        bad.append("bad magic %r" % magic)
    if mb_d == 0 or mb_d > 0x7FFFFFFF:
        bad.append("MaxBlock gave %d" % mb_d)
    if contig_a == 0 or contig_a > total_a:
        bad.append("PurgeSpace 0xA162 gave contiguous %d (A0) for total %d (D0)" % (contig_a, total_a))
    if total_a < mb_d:
        bad.append("PurgeSpace 0xA162 gave total %d for MaxBlock %d" % (total_a, mb_d))
    if total_d != total_a:
        bad.append("PurgeSpace 0xA062 gave total %d, 0xA162 gave %d" % (total_d, total_a))
    if kept_d != SENTINEL:
        bad.append("PurgeSpace 0xA062 (bit 8 clear) did not give the caller's A0 back: A0 is %#x" % kept_d)
    if mb_a != mb_d:
        bad.append("MaxBlock 0xA161 gave %d, 0xA061 gave %d" % (mb_a, mb_d))
    if free_a != free_d or free_d == 0:
        bad.append("FreeMem 0xA11C gave %d, 0xA01C gave %d" % (free_a, free_d))
    if mm_a != mm_d or mm_d == 0:
        bad.append("MaxMem 0xA11D gave %d, 0xA01D gave %d" % (mm_a, mm_d))
    if grow_a != 0:
        bad.append("MaxMem 0xA11D gave a grow amount of %d in A0 (the zone cannot grow)" % grow_a)
    if kept_mm_d != SENTINEL:
        bad.append("MaxMem 0xA01D (bit 8 clear) did not give the caller's A0 back: A0 is %#x" % kept_mm_d)
    if sys_contig == 0 or sys_contig > sys_total:
        bad.append("PurgeSpaceSys 0xA562 gave contiguous %d (A0) for total %d (D0)" % (sys_contig, sys_total))
if bad:
    print("FAIL: osflags1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: osflags1")
