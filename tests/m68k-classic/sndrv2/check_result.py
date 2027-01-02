#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the fixture sndrv2: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc, log = sys.argv[1], int(sys.argv[2]), sys.argv[3]
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0), see %s" % (rc, log))
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 32:
    bad.append("the result record is %d bytes, not 32 (the application did not reach its end)" % len(data))
else:
    magic, step, run, e1, e2, e3, e4, last, result, left, after = struct.unpack(">4sHh4HHhHH", data[:24])
    if magic != b"SDV2":
        bad.append("bad magic %r" % magic)
    if step:
        bad.append("check %d of the application failed (1 PBOpen .Sound, 2 the asynchronous write)" % step)
    # a tick is 370 samples at 22254.5 Hz, and a period has two changes of level; the hardware may write while the program reads
    for hz, got in zip((440, 1320, 660, 880), (e1, e2, e3, e4)):
        want = 2 * hz * 370 / 22254.5454
        if abs(got - want) > 3:
            bad.append("the note of %d Hz has %d changes of level in a tick, not about %.1f" % (hz, got, want))
    if run != 1:
        bad.append("the sound whose duration is stored on every tick ended with %d after 80 ticks" % run)
    if not 5 <= last <= 20 or result != 0 or left != 0:
        bad.append("after the last store of 10 the sound went on for %d ticks and ended with %d, duration %d" % (last, result, left))
    if after:
        bad.append("after its end the main sound buffer has %d changes of level, not silence" % after)
if bad:
    print("FAIL: sndrv2")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: sndrv2 (the rates of a four-tone record change while it plays, and its duration keeps it going)")
