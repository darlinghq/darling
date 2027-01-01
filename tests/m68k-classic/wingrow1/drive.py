#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Runs the window growth fixture (wingrow1) in the guest and looks at its window on the screen.
The window was made 200 points tall and then 360 points tall; the program drew into the new rows at once.

  drive.py MODE APPDIR [MODEL]

MODE is x11 (the X server in $DISPLAY, with a window manager, xdotool and ImageMagick's import) or wayland ($WAYLAND_DISPLAY, $XDG_RUNTIME_DIR and
the headless sway of $SWAYSOCK; the screen is read with grim). The fixture's window is 360 points tall on a screen of 480, entirely on it, and the last 20
rows of it are black. Where the window system puts the window is its own business (a Wayland compositor decides it), but the window shows
all of what the program drew in it: the black rows are there. The result is printed as "OK ..." and "FAIL ..." lines, which check_result.py reads.
Needs python3 with PIL.
"""
import io
import json
import os
import signal
import subprocess
import sys
import time

from PIL import Image

LAUNCH = "/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp"
WIDTH = 260
BAR_ROWS = 20


def step_of(path):
    try:
        data = open(path, "rb").read()
    except OSError:
        return 0
    return int.from_bytes(data[4:6], "big") if len(data) >= 6 and data[:4] == b"WPL1" else 0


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
    result = os.path.join(appdir, "WPL1.result")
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
    guest = subprocess.Popen(["timeout", "-s", "KILL", "120", darling, "shell", "env"] + env + [LAUNCH, "/Volumes/SystemRoot" + os.path.join(appdir, "wingrow1")],
                             stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT, cwd=appdir)
    try:
        # An X11 window manager answers a request for a new size when it gets to it: one that is busy is given here by stopping
        # the window manager while the program grows its window and draws into it
        manager = int(os.environ.get("WINGROW_WM_PID", "0")) if mode == "x11" else 0
        if manager and wait_step(result, 1, guest):
            os.kill(manager, signal.SIGSTOP)
            try:
                wait_step(result, 2, guest, 60)
                time.sleep(1)
            finally:
                os.kill(manager, signal.SIGCONT)
        if not wait_step(result, 2, guest):
            print("FAIL: the application never drew its window")
        else:
            time.sleep(6)  # the window system has had time to show what the application drew
            image = screen.shot("wingrow1")
            if image is None:
                print("FAIL the window is not up")
            else:
                # the last rows of the window are the ones the program drew after it grew: black on the left, white on the right
                half = WIDTH // 2
                left = black(image.crop((0, image.height - BAR_ROWS, half, image.height)))
                right = black(image.crop((half, image.height - BAR_ROWS, WIDTH, image.height)))
                area = half * BAR_ROWS
                ok = image.height >= 360 and left >= area * 0.9 and right <= area * 0.1
                print(("OK" if ok else "FAIL") + " what was drawn into the rows a window gained is shown (black pixels: %d of %d left, %d right, window %dx%d)" % (left, area, right, image.width, image.height))
    finally:
        try:
            guest.wait(timeout=140)
        except subprocess.TimeoutExpired:
            guest.kill()
            guest.wait()
        subprocess.run([darling, "shutdown"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=60)
    print("guest exit status %d" % guest.returncode)
    return 0


if __name__ == "__main__":
    sys.exit(main())
