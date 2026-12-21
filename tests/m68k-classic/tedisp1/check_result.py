#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the TEDispatch fixture (tedisp1): usage check_result.py RESULT EXIT_STATUS.
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 32:
    bad.append("the result record is %d bytes, not 32 (the application did not reach its end)" % len(data))
else:
    (magic, flags, nruns0, scrapn, numstyles, nruns1, run1, numstyles2, feat0, hook0, hook1, telen, feat1) = struct.unpack(">4sHHHHHHHHIIHH", data)
    if magic != b"TED1":
        bad.append("bad magic %r" % magic)
    if flags != 0x0F:
        bad.append("flags 0x%04x, want 0x000f (the style handle of a styled record, none for a plain one, no scrap for a plain one, a scrap of a selection)" % flags)
    if nruns0 != 1:
        bad.append("nRuns of a new styled record is %d, not 1" % nruns0)
    if scrapn != 1:
        bad.append("the style scrap of a selection with one style has %d elements, not 1" % scrapn)
    if numstyles != 2:
        bad.append("TENumStyles after TEUseStyleScrap with two styles is %d, not 2" % numstyles)
    if nruns1 != 2 or run1 != 6:
        bad.append("the style record after it has %d runs, the second starting at %d (want 2 and 6)" % (nruns1, run1))
    if numstyles2 != 2:
        bad.append("TENumStyles after TESetStyleHandle is %d, not 2" % numstyles2)
    if hook0 != 0:
        bad.append("the first TECustomHook gave back 0x%08x, not the default (0)" % hook0)
    if hook1 != 0x12345678:
        bad.append("the second TECustomHook gave back 0x%08x, not the routine installed by the first (0x12345678)" % hook1)
    if telen != 16:
        bad.append("teLength after TEStylePaste of five characters at the end of eleven is %d, not 16" % telen)
    if feat0 != 0 or feat1 != 1:
        bad.append("TEFeatureFlag(teFAutoScroll, teBitSet) answered %d, then %d (want 0, then 1)" % (feat0, feat1))
if bad:
    print("FAIL: tedisp1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: tedisp1")
