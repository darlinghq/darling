#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the control drawing fixture (ctl1): usage check_result.py WORK screen|windows.
WORK has CTL.r1 (see code1.s): the pixels of the 1-bit window port with the standard controls drawn in it. They are checked
against the parts Inside Macintosh's Control Manager describes for a black and white screen: the outline, arrows, thumb and 50%
gray track of an active scroll bar, the outline alone of an inactive one, the rounded outline of a push button, the box and X of
a check box that is on, the circle and dot of a radio button that is on. Writes WORK/pixels.txt and prints PASS or FAIL lines."""
import os
import struct
import sys

work, case = sys.argv[1], sys.argv[2]
bad = []
try:
    data = open(os.path.join(work, "CTL.r1"), "rb").read()
except OSError:
    data = b""
if len(data) < 10:
    print("FAIL: ctl1 (%s)\n  CTL.r1 is %d bytes (the application did not get that far)" % (case, len(data)))
    sys.exit(1)
magic, stage, width, height = struct.unpack(">4s3H", data[:10])
rowbytes = width // 8
if magic != b"CTL1" or stage != 5 or len(data) < 10 + rowbytes * height:
    print("FAIL: ctl1 (%s)\n  bad magic %r or stage %d, not 5 (1: NewWindow, 2: NewControl, 3: DrawControls, 4: the pixels), "
          "or %d bytes" % (case, magic, stage, len(data)))
    sys.exit(1)
bits = data[10:]


def px(x, y):
    return (bits[y * rowbytes + x // 8] >> (7 - x % 8)) & 1


with open(os.path.join(work, "pixels.txt"), "w") as f:
    for y in range(height):
        f.write("".join("#" if px(x, y) else "." for x in range(width)) + "\n")


def black_line(what, points):
    white = [p for p in points if not px(*p)]
    if white:
        bad.append("%s: %d of %d pixels white, the first at %s" % (what, len(white), len(points), white[0]))


def white_area(what, x0, y0, x1, y1):
    black = [(x, y) for y in range(y0, y1 + 1) for x in range(x0, x1 + 1) if px(x, y)]
    if black:
        bad.append("%s: %d pixels black, the first at %s" % (what, len(black), black[0]))


def gray_area(what, x0, y0, x1, y1):
    # the 50% gray pattern: every pixel differs from its right and lower neighbours
    same = [(x, y) for y in range(y0, y1) for x in range(x0, x1) if px(x, y) == px(x + 1, y) or px(x, y) == px(x, y + 1)]
    if same:
        bad.append("%s: not the 50%% gray pattern at %d pixels, the first at %s" % (what, len(same), same[0]))


def frame(what, x0, y0, x1, y1):
    black_line(what + " outline", [(x, y0) for x in range(x0, x1 + 1)] + [(x, y1) for x in range(x0, x1 + 1)] +
               [(x0, y) for y in range(y0, y1 + 1)] + [(x1, y) for y in range(y0, y1 + 1)])


def expect(what, points, value):
    wrong = [p for p in points if px(*p) != value]
    if wrong:
        bad.append("%s: %s not %s" % (what, wrong, "black" if value else "white"))


# The active vertical scroll bar (10, 10)-(25, 149), value 0: arrow boxes of 16 at its ends, the thumb under the up arrow
frame("active vertical bar", 10, 10, 25, 149)
black_line("active vertical bar: the line under the up arrow", [(x, 25) for x in range(10, 26)])
black_line("active vertical bar: the line over the down arrow", [(x, 134) for x in range(10, 26)])
expect("active vertical bar: the tip of the up arrow", [(17, 13), (14, 22), (20, 22)], 1)
expect("active vertical bar: beside the tip of the up arrow", [(16, 13), (18, 13), (17, 18)], 0)
expect("active vertical bar: the tip of the down arrow", [(17, 146)], 1)
black_line("active vertical bar: the thumb's lower line", [(x, 40) for x in range(10, 26)])
white_area("active vertical bar: inside the thumb", 11, 26, 24, 39)
gray_area("active vertical bar: the track", 11, 41, 24, 133)
# The inactive vertical scroll bar (40, 10)-(55, 149): its outline with white inside
frame("inactive vertical bar", 40, 10, 55, 149)
white_area("inactive vertical bar: inside", 41, 11, 54, 148)
# The active horizontal scroll bar (10, 160)-(199, 175), value 5 of 10: the thumb in the middle of the track
frame("horizontal bar", 10, 160, 199, 175)
black_line("horizontal bar: the line right of the left arrow", [(25, y) for y in range(160, 176)])
black_line("horizontal bar: the line left of the right arrow", [(184, y) for y in range(160, 176)])
frame("horizontal bar: the thumb", 97, 160, 112, 175)
white_area("horizontal bar: inside the thumb", 98, 161, 111, 174)
gray_area("horizontal bar: the track left of the thumb", 26, 161, 96, 174)
gray_area("horizontal bar: the track right of the thumb", 113, 161, 183, 174)
# The push button (100, 20)-(179, 39): a rounded outline, white inside but for its title
expect("push button: the middle of its sides", [(140, 20), (140, 39), (100, 30), (179, 30)], 1)
expect("push button: its rounded corners", [(100, 20), (179, 20), (100, 39), (179, 39)], 0)
inside = [px(x, y) for y in range(22, 38) for x in range(103, 177)]
if not 0 < sum(inside) < len(inside) // 4:
    bad.append("push button: %d of %d pixels inside it black (its title only expected)" % (sum(inside), len(inside)))
# The check box that is on: a box of 12 at (100, 62) with an X, and its title
frame("check box", 100, 62, 111, 73)
expect("check box: the X", [(101, 63), (110, 63), (105, 67), (106, 67), (101, 72), (110, 72)], 1)
expect("check box: beside the X", [(105, 63), (101, 67)], 0)
if not any(px(x, y) for y in range(60, 76) for x in range(117, 220)):
    bad.append("check box: no title")
# The radio button that is on: a circle of 12 at (100, 92) with a dot
expect("radio button: the circle", [(104, 92), (107, 92), (100, 96), (111, 97), (104, 103)], 1)
expect("radio button: outside the circle", [(100, 92), (111, 92), (100, 103)], 0)
expect("radio button: the dot", [(105, 97), (106, 98)], 1)
expect("radio button: between the circle and the dot", [(102, 97)], 0)

if bad:
    print("FAIL: ctl1 (%s)" % case)
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: ctl1 (%s)" % case)
