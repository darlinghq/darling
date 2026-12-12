#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the classic screen fixture (cscreen1): usage check_result.py RESULT WINDOWS MODE BACKEND SCREEN WINDOW.
WINDOWS has the titles and sizes (WxH) of the window system's windows, one per line, separated by a tab; MODE is "screen" (the
application must have the classic screen, SCREEN in size, shown in a window of the window system of WINDOW in size) or "windows"
(each window is a window of the window system). Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, windows, mode, backend, screen_size, window_size = sys.argv[1:7]
RECORD = 96
A_RECT, B_RECT, C_RECT = (80, 100, 220, 300), (60, 60, 260, 400), (100, 140, 240, 340)
IN_DESK, IN_MENU_BAR, IN_CONTENT, IN_DRAG = 0, 1, 3, 4
bad = []
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) < RECORD:
    print("FAIL: cscreen1\n  the result record is %d bytes (the application did not reach its end of the checks)" % len(data))
    sys.exit(1)
magic, stage = struct.unpack(">4sH", data[:6])
base, row_bytes, top, left, bottom, right = struct.unpack(">IH4h", data[8:22])
mbar, = struct.unpack(">h", data[22:24])
a, b, c = struct.unpack(">3I", data[24:36])
lst = struct.unpack(">4I", data[36:52])
gv, gh, _, _ = struct.unpack(">4h", data[52:60])
finds = [struct.unpack(">hI", data[60 + 6 * i:66 + 6 * i]) for i in range(6)]
row_bytes &= 0x3FFF
width, height = right - left, bottom - top
if magic != b"CSC1" or stage != 8:
    bad.append("bad magic %r or stage %d" % (magic, stage))
if not (a and b and c):
    bad.append("NewWindow returned NIL")
if (mode == "screen" or backend != "wayland") and (gv, gh) != A_RECT[:2]:
    bad.append("LocalToGlobal(0, 0) in A is (%d, %d), not A's top left (%d, %d)" % (gv, gh) + A_RECT[:2])
names = {a: "A", b: "B", c: "C", 0: "NIL"}

def expect_find(i, part, window, what):
    got = finds[i]
    if got != (part, window):
        bad.append("FindWindow at %s gives part %d window %s, not part %d window %s" %
                   (what, got[0], names.get(got[1], hex(got[1])), part, names[window]))

# A Wayland compositor places a window of the window system where it likes: the windows are where the application put them only
# on the classic screen and on X11
if mode == "screen" or backend != "wayland":
    expect_find(0, IN_CONTENT, a, "A's content")
    expect_find(1, IN_CONTENT, c, "C's content below A")
    expect_find(2, IN_CONTENT, b, "B's content")
    expect_find(3, IN_DRAG, a, "A's title bar")
try:
    lines = [l.split("\t") for l in open(windows).read().splitlines() if l.strip()]
except OSError:
    lines = []
titles = [l[0].strip() for l in lines]
sizes = {l[0].strip(): l[1].strip() for l in lines if len(l) > 1}
ours = sorted(t for t in titles if t in ("front", "mid", "back"))

if mode == "screen":
    if "%dx%d" % (width, height) != screen_size:
        bad.append("screenBits is %dx%d, not the %s of the classic screen" % (width, height, screen_size))
    if mbar != 20:
        bad.append("MBarHeight is %d, not 20" % mbar)
    if lst != (a, c, b, 0):
        bad.append("the window list is %s, not A, C, B" % ", ".join(names.get(w, hex(w)) for w in lst))
    expect_find(4, IN_DESK, 0, "the desk")
    expect_find(5, IN_MENU_BAR, 0, "the menu bar")
    if ours:
        bad.append("the windows %s are windows of the window system" % ours)
    if titles and "cscreen1" not in titles:
        bad.append("no window of the window system is the screen (found %r)" % titles)
    elif titles and sizes.get("cscreen1") != window_size:
        bad.append("the screen's window is %s, not %s" % (sizes.get("cscreen1"), window_size))
    pixels = data[RECORD:]
    if row_bytes == 0 or len(pixels) < row_bytes * height:
        bad.append("the screen's pixels are %d bytes, not %d" % (len(pixels), row_bytes * height))
    else:
        depth = row_bytes * 8 // width

        def pixel(y, x):
            if depth == 1:
                return "black" if pixels[y * row_bytes + x // 8] & (0x80 >> (x % 8)) else "white"
            if depth == 8:
                v = pixels[y * row_bytes + x]
                return {0: "white", 255: "black"}.get(v, "index %d" % v)
            if depth == 32:
                v = pixels[y * row_bytes + 4 * x + 1:y * row_bytes + 4 * x + 4]
                return {b"\0\0\0": "black", b"\xff\xff\xff": "white"}.get(bytes(v), v.hex())
            return "depth %d" % depth

        def expect(y, x, colour, what):
            got = pixel(y, x)
            if got != colour:
                bad.append("the screen at (%d, %d), %s, is %s, not %s" % (y, x, what, got, colour))

        expect(150, 200, "black", "A's content")
        expect(200, 250, "black", "where A is in front of C")
        expect(230, 200, "white", "where C is in front of B")
        expect(250, 80, "black", "B's content")
        expect(150, A_RECT[1] - 1, "black", "the left edge of A's frame")
        expect(230, C_RECT[1] - 1, "black", "the left edge of C's frame")
        # the desk: the standard gray pattern, black where x + y is even
        for y in range(300, 308):
            for x in range(450, 458):
                expect(y, x, "black" if (x + y) % 2 == 0 else "white", "the desk")
else:
    if "%dx%d" % (width, height) == screen_size:
        bad.append("screenBits is the %s of the classic screen" % screen_size)
    if backend != "wayland" and ours != ["back", "front", "mid"]:
        bad.append("the windows of the window system are %r, not front, mid and back" % titles)
    if backend == "wayland" and ours and ours != ["back", "front", "mid"]:
        bad.append("the windows of the window system are %r, not front, mid and back" % titles)
if bad:
    print("FAIL: cscreen1 (%s)" % mode)
    for line in bad[:20]:
        print("  " + line)
    sys.exit(1)
print("PASS: cscreen1 (%s)" % mode)
