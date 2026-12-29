#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
#
# Runs the guest program classic_window_backdrop (a classic program that shows a backdrop and then a window that the backdrop lies
# fully inside of) on a compositor that gives a client no way to place a toplevel, and looks at the screen.
#
#   classic_window_backdrop.py sway PROGRAM
#
# PROGRAM is the 32-bit classic_window_backdrop built for the guest (the host path); DARLING names the launcher.
import os
import sys
import tempfile
import time

import carbon_window_placement as cwp

RED, GREEN, BLUE, YELLOW = (255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 0)
BACK, COVER = (40, 60), (40, 40)  # the left and top of the two large windows


def near(pixel, color):
    return all(abs(p - c) <= 6 for p, c in zip(pixel, color))


def stage(session, title, origin, wanted):
    """One toplevel with the title, and the colors at the program's coordinates."""
    windows = session.windows()
    print("windows:", cwp.json.dumps(cwp.brief(windows)))
    names = [w["caption"] for w in windows]
    cwp.check(names == [title], "the compositor sees one window, " + title, str(names))
    window = cwp.by_caption(windows, title)
    if window is None:
        return
    image = cwp.ppm_pixels(session.socket)
    for (x, y), color, what in wanted:
        got = cwp.pixel(image, window["x"] + x - origin[0], window["y"] + y - origin[1])
        cwp.check(near(got, color), title + ": " + what, "pixel %s" % (got,))


def main():
    mode, program = sys.argv[1], sys.argv[2]
    if mode != "sway":
        sys.exit("unknown mode " + mode)
    work = tempfile.mkdtemp(prefix="classic-backdrop-", dir=os.environ.get("TMPDIR"))
    log = os.path.join(work, "guest.out")
    session = cwp.Sway(work)
    guest = cwp.run_guest(session.guest_env(), program, log)
    stages = (
        ("BACKDROP_READY", "Back", BACK, (((60, 80), RED, "the backdrop"), ((320, 220), GREEN, "the window inside it"))),
        ("COVER_READY", "Cover", COVER, (((60, 45), BLUE, "above the backdrop"), ((60, 80), BLUE, "over the backdrop"),
                                         ((320, 220), BLUE, "over the window in the backdrop"),
                                         ((120, 120), YELLOW, "the window shown last"))),
        ("COVER_CLOSED", "Back", BACK, (((60, 80), RED, "the backdrop again"), ((320, 220), GREEN, "the window inside it again"),
                                        ((120, 120), YELLOW, "the window shown last"))),
        ("GROWN_READY", "Grown", COVER, (((60, 45), BLUE, "above the backdrop"), ((60, 80), BLUE, "over the backdrop"),
                                         ((320, 220), BLUE, "over the window in the backdrop"),
                                         ((120, 120), BLUE, "over the window shown before it"))),
    )
    for word, title, origin, wanted in stages:
        if not cwp.wait_for(log, word, 120):
            print(cwp.read(log))
            cwp.check(False, "the program gets to " + word)
            return cwp.finish(session, guest)
        time.sleep(1)
        stage(session, title, origin, wanted)
        cwp.screenshot(mode, session, "backdrop-" + word.lower())
    cwp.check(cwp.wait_for(log, "PASS classic_window_backdrop", 60), "the program ends well")
    return cwp.finish(session, guest)


if __name__ == "__main__":
    sys.exit(main())
