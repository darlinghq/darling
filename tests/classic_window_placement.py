#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
#
# Runs the guest program classic_window_placement (a classic program with three overlapping windows) on a compositor
# that gives a client no way to place a toplevel and asks it where the windows are.
#
#   classic_window_placement.py MODE PROGRAM
#
# MODE is sway (a headless sway of its own; KWin offers the plasma shell to every client and places windows itself). PROGRAM is the
# 32-bit classic_window_placement built for the guest (the host path); DARLING names the launcher.
#
# What is checked, in terms of the classic Window Manager and not of any application:
#   - all the windows of the program belong to the first one that was shown, and the ones that lie inside it are attached to it
#     (the program is not switched to a classic screen: every window has its own surface and frame); a window that reaches
#     past it is a toplevel of its own, related to it;
#   - each other window is at its exact place relative to that first window: its title strip (drawn by the client)
#     is in the screenshot where the program's rectangle puts it;
#   - a window shown later than the one that reaches past the first window, and lying inside both, is in front of it (attached
#     to it); one made behind it is behind it (attached to the first window and covered);
#   - when the first window is closed the next one is the toplevel and the rest follow it at the same relative places.
import os
import subprocess
import sys
import tempfile
import time

import carbon_window_placement as cwp


def rect(text):
    left, top, right, bottom = [int(v) for v in text.split(",")]
    return left, top, right, bottom


def strip_is_there(image, anchor, anchor_rect, window_rect, label):
    """The title strip of a window lies above its top edge, gray; its close box is at the left of it."""
    x = anchor["x"] + window_rect[0] - anchor_rect[0]
    y = anchor["y"] + window_rect[1] - anchor_rect[1]
    middle = cwp.pixel(image, x + 23, y - 11)
    cwp.check(all(abs(c - 219) <= 6 for c in middle), label + ": the title strip is where the program put the window",
              "pixel %s at %s,%s" % (middle, x + 23, y - 11))
    box = cwp.pixel(image, x + 13, y - 11)
    cwp.check(box[0] > 180 and box[1] < 110, label + ": the close box is at the left of the strip", "pixel %s" % (box,))


def strip_is_covered(image, front, front_rect, window_rect, label):
    """Where the title strip of a window behind another one would be, the window in front is seen."""
    x = front["x"] + window_rect[0] - front_rect[0]
    y = front["y"] + window_rect[1] - front_rect[1]
    middle = cwp.pixel(image, x + 23, y - 11)
    cwp.check(not all(abs(c - 219) <= 6 for c in middle), label + ": the window in front covers its title strip",
              "pixel %s at %s,%s" % (middle, x + 23, y - 11))


def main():
    mode, program = sys.argv[1], sys.argv[2]
    work = tempfile.mkdtemp(prefix="classic-placement-", dir=os.environ.get("TMPDIR"))
    log = os.path.join(work, "guest.out")
    if mode == "sway":
        session = cwp.Sway(work)
    else:
        sys.exit("unknown mode " + mode)
    guest = None
    try:
        guest = cwp.run_guest(session.guest_env(), program, log)
        if not cwp.wait_for(log, "WINDOWS_READY", 120):
            print(cwp.read(log))
            cwp.check(False, "the program shows its windows")
            return cwp.finish(session, guest)
        line = [l for l in cwp.read(log).splitlines() if l.startswith("WINDOWS_READY")][-1]
        values = dict(item.split("=") for item in line.split()[1:])
        a, b, c, d = rect(values["a"]), rect(values["b"]), rect(values["c"]), rect(values["d"])
        e, f = rect(values["e"]), rect(values["f"])
        time.sleep(1)
        windows = session.windows()
        print("windows:", cwp.json.dumps(cwp.brief(windows)))
        # b and c lie inside the first window and are attached to it; d reaches past it and is a toplevel of its own
        names = sorted(w["caption"] for w in windows)
        cwp.check(names == ["ClassA", "ClassD"], "the compositor sees the first window and the one that reaches past it",
                  str(names))
        anchor = cwp.by_caption(windows, "ClassA")

        if anchor is not None and mode == "sway":
            image = cwp.ppm_pixels(session.socket)
            strip_is_there(image, anchor, a, b, "the second window")
            strip_is_there(image, anchor, a, c, "the third window")
            front = cwp.by_caption(windows, "ClassD")
            if front is not None:
                strip_is_there(image, front, d, e, "the window shown after the one past the first window")
                strip_is_covered(image, front, d, f, "the window made behind the one past the first window")
        cwp.screenshot(mode, session, "classic-before")

        if not cwp.wait_for(log, "FRONT_CLOSED", 60):
            cwp.check(False, "the program closes the windows in front")
            return cwp.finish(session, guest)

        if not cwp.wait_for(log, "ANCHOR_CLOSED", 60):
            cwp.check(False, "the program closes its first window")
            return cwp.finish(session, guest)
        time.sleep(2)
        windows = session.windows()
        print("windows after the first one was closed:", cwp.json.dumps(cwp.brief(windows)))
        names = sorted(w["caption"] for w in windows)
        cwp.check(names == ["ClassB", "ClassD"], "the next window is the toplevel now", str(names))
        b_window = cwp.by_caption(windows, "ClassB")
        if b_window is not None and mode == "sway":
            image = cwp.ppm_pixels(session.socket)
            strip_is_there(image, b_window, b, c, "the third window after the first was closed")
        cwp.screenshot(mode, session, "classic-after")
        cwp.check(cwp.wait_for(log, "PASS classic_window_placement", 60), "the program ends well")
    finally:
        pass
    return cwp.finish(session, guest)


if __name__ == "__main__":
    sys.exit(main())
