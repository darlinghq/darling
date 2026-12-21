#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the Sound Driver fixture (sndrv1): usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, step, ref, sw, ft, ff, asy, flag, vol, ctrl, kill, base, rom85, sdvol = struct.unpack(">4sHhhhhhHhhhLHH", data)
    if magic != b"SDV1":
        bad.append("bad magic %r" % magic)
    if step:
        bad.append("check %d of the application failed (1 PBOpen .Sound, 2 SoundBase, 3 ROM85 after writing through SoundBase, 4 square wave, "
                   "5 four tone, 6 free form, 7 async result, 8 completion routine, 9 volume call, 10 SdVolume, 11 controlErr, 12 kill)" % step)
    if ref != -4:
        bad.append("PBOpen of .Sound gave reference number %d, not -4" % ref)
    if sw or ft or ff:
        bad.append("the synchronous writes answered %d, %d, %d, not 0" % (sw, ft, ff))
    if asy != 0 or flag != 1:
        bad.append("the asynchronous write ended with %d and the completion routine ran %d times, not 0 and 1" % (asy, flag))
    if vol != 5:
        bad.append("SdVolume after the volume call is %d, not 5" % vol)
    if ctrl != -17:
        bad.append("an unknown control code answered %d, not controlErr (-17)" % ctrl)
    if kill != -27:
        bad.append("the killed write ended with %d, not abortErr (-27)" % kill)
    if base < 0x10000:
        bad.append("SoundBase is %#x, inside low memory" % base)
    if rom85 & 0x8000:
        bad.append("ROM85 is %#x after the program wrote through SoundBase" % rom85)
    if sdvol == 0 or sdvol > 7:
        bad.append("SdVolume at the start is %d, not 1 to 7" % sdvol)
if bad:
    print("FAIL: sndrv1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: sndrv1 (the Sound Driver: open, three synthesizers, completion, volume, kill)")
