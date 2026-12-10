#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""check_capture.py CAPTURE.raw [RATE]: checks the recording of the Sound Manager trap test (16-bit signed little-endian stereo, 44100 Hz
unless RATE is given): some part of it is not silent, and the loudest second is a square wave of 22050 Hz / 32 = 689 Hz (the test plays
a square wave of 16 samples high and 16 low at 22050 Hz): the zero crossings of the left channel are counted over that stretch."""
import sys

rate = int(sys.argv[2]) if len(sys.argv) > 2 else 44100
data = open(sys.argv[1], "rb").read()
n = len(data) // 4
if n == 0:
    print("FAIL: the capture is empty")
    sys.exit(1)
left = [int.from_bytes(data[i * 4:i * 4 + 2], "little", signed=True) for i in range(n)]
win = rate // 4
best, best_at = 0, 0
for at in range(0, max(1, n - win), win):
    seg = left[at:at + win]
    rms = (sum(v * v for v in seg) / len(seg)) ** 0.5
    if rms > best:
        best, best_at = rms, at
if best < 500:
    print("FAIL: the capture is silent (the loudest quarter second has RMS %.1f)" % best)
    sys.exit(1)
seg = left[best_at:best_at + win]
mid = (max(seg) + min(seg)) / 2
crossings = sum(1 for a, b in zip(seg, seg[1:]) if (a < mid) != (b < mid))
freq = crossings / 2 / (len(seg) / rate)
if abs(freq - 22050 / 32) > 60:
    print("FAIL: the loudest stretch has a pitch of %.0f Hz, not 689 Hz" % freq)
    sys.exit(1)
print("PASS: the capture has a square wave of %.0f Hz (RMS %.0f)" % (freq, best))
