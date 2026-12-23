#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Runs the window placement fixture (winplace1) in the guest and looks at its window on the screen.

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
    guest = subprocess.Popen(["timeout", "-s", "KILL", "120", darling, "shell", "env"] + env + [LAUNCH, "/Volumes/SystemRoot" + os.path.join(appdir, "winplace1")],
                             stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT, cwd=appdir)
    try:
        if not wait_step(result, 1, guest):
            print("FAIL: the application never drew its window")
        else:
            time.sleep(6)  # the window system has had time to show what the application drew
            image = screen.shot("winplace1")
            if image is None:
                print("FAIL the window is not up")
            else:
                # the bottom rows of the window system's window are the last rows of the program's window
                bar = image.crop((0, image.height - BAR_ROWS, min(image.width, WIDTH), image.height))
                n = black(bar)
                expected = WIDTH * BAR_ROWS
                print(("OK" if n >= expected * 0.9 else "FAIL") + " the last rows of a window that is entirely on the screen are shown (%d black pixels of %d, window %dx%d)" % (n, expected, image.width, image.height))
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
