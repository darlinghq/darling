#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the window stacking fixture (stack1): usage check_result.py RESULT STACKING BACKEND.
STACKING has the titles of the windows on the screen from the bottom to the top, one per line (empty when the window system gives none).
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, stacking, backend = sys.argv[1], sys.argv[2], sys.argv[3]
bad = []
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 36:
    bad.append("the result record is %d bytes, not 36 (the application did not reach its end of the checks)" % len(data))
else:
    magic, stage, pad, a, b, c = struct.unpack(">4sHHIII", data[:20])
    lst = struct.unpack(">4I", data[20:36])
    if magic != b"STK1":
        bad.append("bad magic %r" % magic)
    if not (a and b and c):
        bad.append("NewWindow returned NIL (A 0x%x, B 0x%x, C 0x%x)" % (a, b, c))
    elif backend == "wayland":
        # A Wayland compositor gives a new window the focus and puts it on top, and the Window Manager follows the focus (the window
        # that has it is in front): the order of the list can only be that of the windows that were shown, in any order
        if sorted(lst) != sorted((a, b, c, 0)):
            bad.append("the window list does not hold A, B and C exactly once")
    elif lst != (a, c, b, 0):
        names = {a: "A", b: "B", c: "C", 0: "end"}
        bad.append("the window list is %s, not A (front), C (behind A), B (behind all), end" %
                   ", ".join(names.get(w, "0x%x" % w) for w in lst))
try:
    titles = [l.strip() for l in open(stacking).read().splitlines() if l.strip()]
except OSError:
    titles = []
ours = [t for t in titles if t in ("front", "mid", "back")]
if backend != "wayland":
    if len(ours) != 3:
        bad.append("the stacking order of the windows on the screen is not available (found %r): needs an X server with an EWMH window manager" % ours)
    elif ours != ["back", "mid", "front"]:
        bad.append("the windows are stacked %s from the bottom to the top, not back, mid, front (the window made behind the others "
                   "is on top of them)" % ", ".join(ours))
if bad:
    print("FAIL: stack1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: stack1")
