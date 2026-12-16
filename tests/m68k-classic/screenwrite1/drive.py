#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Runs the screen writes fixture (screenwrite1) in the guest and looks at the screen while it waits.

  drive.py MODE APPDIR [MODEL]

MODE is x11 (the X server in $DISPLAY, with a window manager, xdotool and ImageMagick's import) or wayland ($WAYLAND_DISPLAY, $XDG_RUNTIME_DIR and the headless
sway of $SWAYSOCK; the screen is read with grim). The fixture has two windows, the second in front of the first over part of it. In step 1 it has written a black bar of 80 x 40 pixels
straight into the screen's memory, over both (a program that shares the screen: its windows are windows of the window system); the part over the
window in front must show in it. In step 2 the window in front is hidden: the window behind must show the bar only where it was over it (a pixel belongs to the window that
showed the place). In step 3 the program drew in the window behind with QuickDraw, which replaces the bar. In steps 4 to 6 the order in time decides: it writes a bar and
draws right after it (EraseRect, then DrawString) without an event call between, and the drawing is on top; then it draws a gray pattern and writes a bar over it, and the bar is on top. The checks count the black pixels in the window's rectangle and are printed as
"OK ..." and "FAIL ..." lines, which check_result.py reads; the application writes SWR1.result while it waits (the step word). Needs python3 with PIL.
"""
import io
import json
import os
import subprocess
import sys
import time

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "sf1"))
import drive  # noqa: E402  the launcher's path, shared with the Standard File fixtures

BAR = 80 * 40  # pixels of the black bar: 22 columns over the window behind, 58 over the one in front
BEHIND = 22 * 40  # of them over the window behind
FRONT = BAR - BEHIND  # and over the one in front
ORDER_BAR = 64 * 20  # pixels of the bars of the order checks


def step_of(path):
    try:
        data = open(path, "rb").read()
    except OSError:
        return 0
    return int.from_bytes(data[4:6], "big") if len(data) >= 6 and data[:4] == b"SWR1" else 0


def wait_step(path, n, guest, seconds=150):
    end = time.time() + seconds
    while time.time() < end:
        if step_of(path) == n:
            return True
        if guest.poll() is not None:
            return step_of(path) >= n
        time.sleep(0.5)
    return False


class X11Screen:
    def shot(self, name):
        """The window's rectangle of the screen as an image, or None"""
        ids = subprocess.run(["xdotool", "search", "--onlyvisible", "--name", "^%s$" % name], capture_output=True, text=True, timeout=30).stdout.split()
        if not ids:
            return None
        geo = subprocess.run(["xdotool", "getwindowgeometry", "--shell", ids[-1]], capture_output=True, text=True, timeout=30).stdout
        values = dict(line.split("=") for line in geo.split())
        x, y, w, h = (int(values[k]) for k in ("X", "Y", "WIDTH", "HEIGHT"))
        png = subprocess.run(["import", "-window", "root", "png:-"], capture_output=True, timeout=60).stdout
        return Image.open(io.BytesIO(png)).convert("RGB").crop((x, y, x + w, y + h))


class WaylandScreen:
    def shot(self, name):
        tree = json.loads(subprocess.run(["swaymsg", "-t", "get_tree"], capture_output=True, text=True, timeout=30).stdout)
        found = []

        def walk(node):
            if node.get("name") == name and node.get("rect", {}).get("width", 0) > 0:
                found.append(node["rect"])
            for child in node.get("nodes", []) + node.get("floating_nodes", []):
                walk(child)
        walk(tree)
        if not found:
            return None
        r = found[-1]
        png = subprocess.run(["grim", "-t", "png", "-"], capture_output=True, timeout=60).stdout
        return Image.open(io.BytesIO(png)).convert("RGB").crop((r["x"], r["y"], r["x"] + r["width"], r["y"] + r["height"]))


def black(image):
    """The number of pixels of the image whose brightest component is below 64"""
    r, g, b = (band.tobytes() for band in image.split())
    return sum(1 for pixel in zip(r, g, b) if max(pixel) < 64)


def main():
    mode, appdir = sys.argv[1], os.path.abspath(sys.argv[2])
    model = sys.argv[3] if len(sys.argv) > 3 else "68030"
    result = os.path.join(appdir, "SWR1.result")
    darling = os.environ.get("DARLING", "darling")
    if mode == "wayland":
        env = ["DARLING_APPKIT_BACKEND=wayland", "WAYLAND_DISPLAY=" + os.environ["WAYLAND_DISPLAY"]]
        if os.environ.get("XDG_RUNTIME_DIR"):
            env.append("XDG_RUNTIME_DIR=" + os.environ["XDG_RUNTIME_DIR"])
        screen = WaylandScreen()
    else:
        env = ["DISPLAY=" + os.environ["DISPLAY"]]
        screen = X11Screen()
    env.append("DARLING_M68K_MODEL=" + model)
    try:
        os.unlink(result)
    except FileNotFoundError:
        pass
    log = open(os.path.join(appdir, "run.log"), "w")
    guest = subprocess.Popen(["timeout", "-s", "KILL", "300", darling, "shell", "env"] + env + [drive.LAUNCH, "/Volumes/SystemRoot" + os.path.join(appdir, "screenwrite1")],
                             stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT, cwd=appdir)
    try:
        if not wait_step(result, 1, guest):
            print("FAIL: the application never reached step 1")
        else:
            time.sleep(5)  # the window system has had time to show what the application wrote
            # the window in front: the part of the bar that is over its content (a window system may place the windows where it likes, so
            # the check is of the window and not of the screen under it)
            image = screen.shot("frontwin")
            if image is None:
                print("FAIL the window in front is not up")
            else:
                n = black(image)
                print(("OK" if FRONT * 0.9 <= n <= FRONT * 1.1 else "FAIL") + " the bar written to the screen's memory shows over the window in front (%d black pixels, %d expected)" % (n, FRONT))
        if not wait_step(result, 2, guest):
            print("FAIL: the application never reached step 2")
        else:
            time.sleep(3)
            image = screen.shot("screenwrite1")
            if image is None:
                print("FAIL the document window is not up after step 2")
            else:
                n = black(image)
                # the window in front went away: the window behind has only the part of the bar that was over it
                print(("OK" if BEHIND * 0.8 <= n <= BEHIND * 1.3 else "FAIL") + " the window behind has only the pixels that were over it (%d black pixels, %d expected)" % (n, BEHIND))
        if not wait_step(result, 3, guest):
            print("FAIL: the application never reached step 3")
        else:
            time.sleep(3)
            image = screen.shot("screenwrite1")
            if image is None:
                print("FAIL the document window is not up after step 3")
            else:
                n = black(image)
                print(("OK" if n <= BEHIND * 0.1 else "FAIL") + " the window's own drawing replaces the bar (%d black pixels)" % n)
        # QuickDraw drawn into the window right after the program wrote into the screen's memory (no event call between): the drawing is the later
        # of the two, so the half of the bar that it erased is white. In the other order (drawn first, written after) the whole area is black.
        for step, ok, text in (
                (4, lambda n: ORDER_BAR * 0.45 <= n <= ORDER_BAR * 0.55,
                 "QuickDraw drawn right after a write to the screen's memory replaces it (the half of the bar that was erased is white, {n} black pixels, %d expected)" % (ORDER_BAR // 2)),
                (5, lambda n: 600 <= n <= ORDER_BAR * 0.94,
                 "a string drawn right after a write to the screen's memory has its box over the bar ({n} black pixels, a whole bar is %d)" % ORDER_BAR),
                (6, lambda n: n >= ORDER_BAR * 0.97,
                 "a write to the screen's memory after QuickDraw drew shows over it ({n} black pixels, %d expected)" % ORDER_BAR)):
            if not wait_step(result, step, guest):
                print("FAIL: the application never reached step %d" % step)
                continue
            time.sleep(4)
            image = screen.shot("screenwrite1")
            if image is None:
                print("FAIL the document window is not up after step %d" % step)
                continue
            n = black(image)
            print(("OK " if ok(n) else "FAIL ") + text.format(n=n))
        wait_step(result, 7, guest, 60)
    finally:
        try:
            guest.wait(timeout=30)
        except subprocess.TimeoutExpired:
            guest.kill()
            guest.wait()
        subprocess.run([darling, "shutdown"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=60)
    print("guest exit status %d" % guest.returncode)
    return 0


if __name__ == "__main__":
    sys.exit(main())
