#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the classic screen window fixture (cscreen2): usage check_result.py WORK MODE [INPUT].
WORK has CSCR2.p1, CSCR2.p2 and CSCR2.p3 (see code1.s); MODE is "screen" (the classic screen: the frames, FindWindow, the events
of SendBehind and HideWindow, and with INPUT "input" what the mouse did) or "windows" (windows of the window system: only the window
list after SendBehind). Prints PASS or FAIL lines and exits 0 or 1."""
import os
import struct
import sys

work, mode = sys.argv[1:3]
with_input = len(sys.argv) > 3 and sys.argv[3] == "input"
R1, R2, R3 = 132, 156, 28
IN_DESK, IN_MENU_BAR, IN_CONTENT, IN_DRAG, IN_GROW, IN_GO_AWAY, IN_ZOOM_IN, IN_ZOOM_OUT = 0, 1, 3, 4, 5, 6, 7, 8
UPDATE, ACTIVATE = 6, 8
bad = []


def read(name, size):
    try:
        data = open(os.path.join(work, name), "rb").read()
    except OSError:
        data = b""
    if len(data) < size:
        print("FAIL: cscreen2\n  %s is %d bytes (the application did not get that far)" % (name, len(data)))
        sys.exit(1)
    return data


p1 = read("CSCR2.p1", R1)
magic, stage = struct.unpack(">4sH", p1[:6])
base, row_bytes, top, left, bottom, right = struct.unpack(">IH4h", p1[6:20])
wins = struct.unpack(">6I", p1[20:44])
Z, D, R, X, P, S = wins
names = {Z: "Z", D: "D", R: "R", X: "X", P: "P", S: "S", 0: "NIL"}
list1 = struct.unpack(">7I", p1[44:72])
finds = [struct.unpack(">hI", p1[72 + 6 * i:78 + 6 * i]) for i in range(10)]
row_bytes &= 0x3FFF
width, height = right - left, bottom - top
if magic != b"CSC2" or stage != 5:
    bad.append("bad magic %r or stage %d" % (magic, stage))
if 0 in (wins if mode == "screen" else (Z, D, X, P, S)):
    bad.append("NewWindow returned NIL for %s" % ", ".join("ZDRXPS"[i] for i, w in enumerate(wins) if w == 0))


def show(lst):
    return ", ".join(names.get(w, hex(w)) for w in lst if w) or "empty"


def events(data):
    out = []
    for i in range(8):
        what, msg, mods = struct.unpack(">hIH", data[8 * i:8 * i + 8])
        if what:
            out.append((what, msg, mods & 1 if what == ACTIVATE else 0))
    return out


def show_events(evs):
    return ", ".join("%s %s%s" % ({UPDATE: "update", ACTIVATE: "activate"}[w], names.get(m, hex(m)),
                                  "" if w == UPDATE else (" on" if f else " off")) for w, m, f in evs) or "none"


p2 = read("CSCR2.p2", R2)
send, list2, hide = events(p2[0:64]), struct.unpack(">7I", p2[64:92]), events(p2[92:156])
# With windows of the window system the Window Manager follows Mac OS X 10.14: rDocProc makes no window (NewWindow gives NIL), and a
# dBoxProc window is a modal window, in a layer in front of the document windows (see MacWindows.c)
order, order_names = ([D, S, P, X, R, Z], "D, S, P, X, R, Z") if mode == "screen" else ([X, D, S, P, Z], "X, D, S, P, Z")
if [w for w in list2 if w] != order:
    bad.append("the window list after SendBehind(Z, NIL) is %s, not %s" % (show(list2), order_names))

if mode == "screen":
    if [w for w in list1 if w] != [Z, D, S, P, X, R]:
        bad.append("the window list is %s, not Z, D, S, P, X, R" % show(list1))
    expected = [((70, 260), IN_DRAG, Z, "Z's title bar"), ((70, 172), IN_GO_AWAY, Z, "Z's close box"),
                ((70, 347), IN_ZOOM_OUT, Z, "Z's zoom box"), ((215, 355), IN_GROW, Z, "Z's size box"),
                ((50, 32), IN_DRAG, D, "where the close box of the inactive D would be"), ((150, 100), IN_CONTENT, D, "D's content"),
                ((221, 300), IN_DESK, 0, "Z's shadow"), ((245, 240), IN_DESK, 0, "the border of the dBoxProc window X"),
                ((280, 240), IN_CONTENT, X, "X's content"), ((5, 5), IN_MENU_BAR, 0, "the menu bar")]
    for i, (pt, part, win, what) in enumerate(expected):
        if finds[i] != (part, win):
            bad.append("FindWindow at %s (%s) gives part %d window %s, not part %d window %s" %
                       (pt, what, finds[i][0], names.get(finds[i][1], hex(finds[i][1])), part, names[win]))
    if (ACTIVATE, Z, 0) not in send or (ACTIVATE, D, 1) not in send:
        bad.append("after SendBehind(Z, NIL) the events are %s: no deactivate of Z and activate of D" % show_events(send))
    if (UPDATE, D, 0) not in send:
        bad.append("after SendBehind(Z, NIL) the events are %s: no update of D, which Z uncovered" % show_events(send))
    if (UPDATE, Z, 0) in send:
        bad.append("after SendBehind(Z, NIL) Z got an update event, but nothing of it was uncovered")
    if (UPDATE, Z, 0) not in hide:
        bad.append("after HideWindow(D) the events are %s: no update of Z, which D uncovered" % show_events(hide))
    if (UPDATE, D, 0) in hide:
        bad.append("after HideWindow(D) the hidden D got an update event")

    def pixels_of(data, offset):
        pixels = data[offset:]
        if row_bytes == 0 or len(pixels) < row_bytes * height:
            bad.append("the screen's pixels are %d bytes, not %d" % (len(pixels), row_bytes * height))
            return None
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
        return pixel

    def expect(pixel, when, y, x, colour, what):
        got = pixel(y, x)
        if got != colour:
            bad.append("%s: the screen at (%d, %d), %s, is %s, not %s" % (when, y, x, what, got, colour))

    def desk(y, x):
        return "black" if (x + y) % 2 == 0 else "white"

    px = pixels_of(p1, R1)
    if px:
        w = "the windows made"
        expect(px, w, 65, 200, "black", "a line of Z's active title bar")
        expect(px, w, 66, 200, "white", "between the lines of Z's title bar")
        expect(px, w, 65, 167, "black", "the outline of Z's close box")
        expect(px, w, 70, 172, "white", "inside Z's close box")
        expect(px, w, 41, 60, "black", "the top of D's outline")
        expect(px, w, 50, 60, "white", "D's inactive title bar")
        expect(px, w, 59, 60, "black", "the line under D's title bar")
        expect(px, w, 201, 100, "black", "D's shadow")
        expect(px, w, 201, 19, desk(201, 19), "the desk left of D's shadow")
        for y, colour in ((243, "black"), (244, "white"), (245, "black"), (246, "black"), (247, "white"), (249, "white")):
            expect(px, w, y, 240, colour, "X's double border")
        expect(px, w, 39, 440, "black", "P's outline")
        expect(px, w, 40, 440, "white", "P's content")
        expect(px, w, 150, 480, "black", "S's outline")
        expect(px, w, 150, 481, "black", "S's shadow")
        expect(px, w, 150, 482, "black", "S's shadow")
        expect(px, w, 202, 450, "black", "S's shadow")
        expect(px, w, 221, 20, desk(221, 20), "the desk in R's rounded corner")
        expect(px, w, 221, 80, "black", "the top of R's outline")
        expect(px, w, 226, 40, "white", "R's inactive title bar")
        expect(px, w, 0, 0, "black", "the screen's rounded corner")
        expect(px, w, height - 1, width - 1, "black", "the screen's rounded corner")
        for y in range(325, 333):
            for x in range(440, 448):
                expect(px, w, y, x, desk(y, x), "the desk")
    p2px = pixels_of(p2, R2)
    if p2px:
        w = "after SendBehind and HideWindow"
        expect(p2px, w, 150, 100, desk(150, 100), "the desk where D was")
        expect(p2px, w, 150, 101, desk(150, 101), "the desk where D was")
        expect(p2px, w, 160, 230, "white", "Z's content where D was in front of it")
    if with_input:
        p3 = read("CSCR2.p3", R3)
        downs, p_1, p_2, p_3, grow, goaway = struct.unpack(">h3hIH", p3[:14])
        parts = (p_1, p_2, p_3)
        origin = struct.unpack(">2h", p3[14:18])
        port = struct.unpack(">4h", p3[18:26])
        if downs != 3 or list(parts) != [IN_DRAG, IN_GROW, IN_GO_AWAY]:
            bad.append("the mouse-downs are %d with the parts %s, not 3 in the title bar, the size box and the close box" % (downs, parts[:downs]))
        if origin != (110, 190):
            bad.append("after DragWindow Z's content is at %s, not (110, 190)" % (origin,))
        if grow != (160 << 16 | 230):
            bad.append("GrowWindow gave 0x%08X, not 160 high and 230 wide" % grow)
        if port != (0, 0, 160, 230):
            bad.append("after SizeWindow Z's portRect is %s, not (0, 0, 160, 230)" % (port,))
        if goaway >> 8 != 1:
            bad.append("TrackGoAway gave 0x%04X, not TRUE" % goaway)
if bad:
    print("FAIL: cscreen2 (%s)" % mode)
    for line in bad[:30]:
        print("  " + line)
    sys.exit(1)
print("PASS: cscreen2 (%s%s)" % (mode, ", with the mouse" if with_input else ""))
