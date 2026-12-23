#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the movie controller fixture (qtplay1): usage check_result.py RESULT EXIT_STATUS.
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 68:
    bad.append("the result record is %d bytes, not 68 (the application did not reach its end)" % len(data))
else:
    magic, stage, found, default, new, mc = struct.unpack(">4s5h", data[:14])
    visible = struct.unpack(">l", data[14:18])[0]
    bounds = struct.unpack(">4h", data[18:26])
    play = struct.unpack(">l", data[26:30])[0]
    pixels = [struct.unpack(">3H", data[o:o + 6]) for o in (30, 38, 44, 50)]
    done = struct.unpack(">h", data[36:38])[0]
    bounds2 = struct.unpack(">4h", data[56:64])
    events = struct.unpack(">h", data[64:66])[0]
    want = [("magic", magic, b"QTP1"), ("last step", stage, 9), ("FindNextComponent", found, 1),
            ("OpenDefaultComponent", default, 1), ("NewMovieFromFile", new, 0), ("NewMovieController", mc, 1),
            ("MCGetVisible", visible, 1), ("bounds", bounds, (0, 0, 64, 64)), ("MCDoAction", play, 0),
            ("IsMovieDone", done, 1), ("bounds after the move", bounds2, (100, 100, 164, 164)),
            ("MCIsPlayerEvent", events, 1)]
    bad += ["%s is %r, not %r" % (n, got, exp) for n, got, exp in want if got != exp]

    def colour(p):
        high = [c >> 8 for c in p]
        if high[0] > 200 and high[1] < 80 and high[2] < 80:
            return "red"
        if high[1] > 200 and high[0] < 80 and high[2] < 80:
            return "green"
        return "%02x%02x%02x" % tuple(high)

    for n, p, exp in zip(("first pixel", "last pixel", "pixel after going back", "pixel at the new place"), pixels,
                         ("red", "green", "red", "red")):
        if colour(p) != exp:
            bad.append("%s is %s, not %s" % (n, colour(p), exp))
if bad:
    print("FAIL: qtplay1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: qtplay1")
