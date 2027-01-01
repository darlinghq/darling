#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the sound fixture (sound1): usage check_result.py RESULT EXIT_STATUS [MODEL]. Prints PASS or FAIL lines
and exits 0 or 1. The tone itself is checked from a recording of the sound output (tests/ppc-cfm/mm68k-sound/check_capture.py)."""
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
    magic, step, version, calls, err = struct.unpack(">4sHHIh", data[:14])
    if magic != b"SND1":
        bad.append("bad magic %r" % magic)
    if step:
        bad.append("check %d of the application failed (1 version, 2 SndNewChannel, 3 no channel, 4 SndPlayDoubleBuffer, 5 too few "
                   "double-back calls, 6 SndDoImmediate, 7 SndDisposeChannel, 8 SndNewChannel of no data type); version %d, double-back calls %d, SndPlayDoubleBuffer result %d" % (step, version, calls, err))
    if version < 3:
        bad.append("SndSoundManagerVersion gave major revision %d, not 3 or later" % version)
    if calls < 3:
        bad.append("the double-back procedure ran %d times, not at least 3" % calls)
if bad:
    print("FAIL: sound1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: sound1 (the double-back procedure ran %d times)" % calls)
