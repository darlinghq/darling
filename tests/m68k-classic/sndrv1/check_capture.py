#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks a recording (raw signed 16-bit little-endian, mono or stereo, RATE Hz) of the Sound Driver fixture's output: usage check_capture.py FILE [RATE [CHANNELS]].
The program plays, one after another and with no gap, a square wave of 440 Hz and a chord of the four-tone synthesizer (square waves of 440, 660, 880 and
1320 Hz). The recording is cut into windows of half a second inside the sound (the runs above the silence floor, joined); the windows are classified
(a square wave of 440 Hz has the fundamental and odd harmonics, no 660 or 880 Hz; the chord has all four tones among the strongest peaks), and the check wants
both kinds, the square wave's windows all before the chord's. Prints PASS or FAIL and exits 0 or 1."""
import sys

import numpy as np

path = sys.argv[1]
rate = int(sys.argv[2]) if len(sys.argv) > 2 else 44100
chan = int(sys.argv[3]) if len(sys.argv) > 3 else 1
raw = np.frombuffer(open(path, "rb").read(), dtype="<i2").astype(float)
if chan > 1:
    raw = raw[: len(raw) // chan * chan].reshape(-1, chan).mean(axis=1)
raw /= 32768.0
win = rate // 20
n = len(raw) // win
env = np.array([np.abs(raw[i * win:(i + 1) * win]).max() for i in range(n)])
loud = env > 0.02
segs = []
i = 0
while i < n:
    if loud[i]:
        j = i
        while j < n and (loud[j] or (j + 1 < n and loud[j + 1]) or (j + 2 < n and loud[j + 2])):
            j += 1
        if j - i >= 8:
            segs.append((i * win, j * win))
        i = j + 1
    else:
        i += 1


def peaks(x, count):
    x = x * np.hanning(len(x))
    spec = np.abs(np.fft.rfft(x, 1 << 17))
    freqs = np.fft.rfftfreq(1 << 17, 1.0 / rate)
    spec[freqs < 60] = 0
    out = []
    for _ in range(count):
        k = int(spec.argmax())
        out.append(freqs[k])
        lo, hi = max(0, k - 400), k + 400
        spec[lo:hi] = 0
    return out


bad = []
loud_samples = np.concatenate([raw[a:b] for a, b in segs]) if segs else np.zeros(0)
half = rate // 2
kinds = []
for k in range(len(loud_samples) // half):
    # the first and last window of the sound may hold a start or an end that the recording lost: only whole windows count
    found = peaks(loud_samples[k * half:(k + 1) * half], 12)
    has = lambda want: any(abs(f - want) < want * 0.02 for f in found)
    top = peaks(loud_samples[k * half:(k + 1) * half], 4)
    near = lambda want: any(abs(f - want) < want * 0.02 for f in top)
    if has(440) and has(660) and has(880) and has(1320):
        kinds.append("chord")
    elif near(440) and not has(660) and not has(880):
        kinds.append("square")
    else:
        kinds.append("other")
if "square" not in kinds:
    bad.append("no window of the recording is the 440 Hz square wave (windows: %s)" % ", ".join(kinds))
if "chord" not in kinds:
    bad.append("no window of the recording is the four-tone chord of 440, 660, 880 and 1320 Hz (windows: %s)" % ", ".join(kinds))
if "square" in kinds and "chord" in kinds and kinds.index("chord") < len(kinds) - 1 - kinds[::-1].index("square"):
    bad.append("the chord comes before the end of the square wave (windows: %s)" % ", ".join(kinds))
if bad:
    print("FAIL: sndrv1 capture")
    for x in bad:
        print("  " + x)
    sys.exit(1)
print("PASS: sndrv1 capture (the square wave is 440 Hz, the chord has 440, 660, 880 and 1320 Hz)")
