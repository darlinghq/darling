#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Runs the poll and write fixture (pollwrite1) in the guest and looks at the host's screen while the program runs its frames.

  drive.py MODE APPDIR [MODEL]

MODE is x11 (the X server in $DISPLAY, ImageMagick's import) or wayland ($WAYLAND_DISPLAY, $XDG_RUNTIME_DIR, grim and the headless sway of
$SWAYSOCK). The fixture has a window as large as its screen and then, with no event call, writes a black bar of 80 x 40 pixels into the screen's
memory that moves eight pixels every tenth of a second, polling only the keyboard and the clock between the frames. The host's screen is photographed
four times, 1.3 seconds apart; the bar must show (black, with white around it) in the program's window at three places at least. Prints "OK ..." and "FAIL ..." lines for
check_result.py, and keeps the shots as APPDIR/shotN.png.
Needs python3 with PIL."""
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

BAR_W, BAR_H = 80, 40


def step_of(path):
    try:
        data = open(path, "rb").read()
    except OSError:
        return 0
    return int.from_bytes(data[4:6], "big") if len(data) >= 6 and data[:4] == b"PWR1" else 0


def shoot(mode):
    cmd = ["grim", "-t", "png", "-"] if mode == "wayland" else ["import", "-window", "root", "png:-"]
    return Image.open(io.BytesIO(subprocess.run(cmd, capture_output=True, timeout=60).stdout)).convert("L")


def window_rect(mode, title):
    """The place on the host's screen of the window with the given title: x11 asks xdotool, wayland asks the sway of $SWAYSOCK"""
    if mode == "wayland":
        tree = json.loads(subprocess.run(["swaymsg", "-t", "get_tree"], capture_output=True, text=True, timeout=30).stdout)
        found = []

        def walk(node):
            if node.get("name") == title and node.get("rect", {}).get("width", 0) > 0:
                found.append(node["rect"])
            for child in node.get("nodes", []) + node.get("floating_nodes", []):
                walk(child)
        walk(tree)
        return (found[-1]["x"], found[-1]["y"], found[-1]["width"], found[-1]["height"]) if found else None
    ids = subprocess.run(["xdotool", "search", "--onlyvisible", "--name", "^%s$" % title], capture_output=True, text=True, timeout=30).stdout.split()
    if not ids:
        return None
    geo = subprocess.run(["xdotool", "getwindowgeometry", "--shell", ids[-1]], capture_output=True, text=True, timeout=30).stdout
    v = dict(line.split("=") for line in geo.split())
    return int(v["X"]), int(v["Y"]), int(v["WIDTH"]), int(v["HEIGHT"])


def find_bar(image):
    """The place of a block of BAR_W x BAR_H black pixels with white pixels all around it (8 pixels on each side), or None"""
    w, h = image.size
    data = image.tobytes()
    dark = lambda x, y: data[y * w + x] < 64
    light = lambda x, y: data[y * w + x] > 192
    for y in range(8, h - BAR_H - 8):
        row = data[y * w:(y + 1) * w]
        x = 8
        while x < w - BAR_W - 8:
            if row[x] < 64 and row[x - 1] > 192 and row[x + BAR_W - 1] < 64:
                if all(dark(x + i, y + j) for i in range(0, BAR_W, 4) for j in range(0, BAR_H, 4)) and all(
                        light(x + i, y - 4) and light(x + i, y + BAR_H + 4) for i in range(0, BAR_W, 8)) and all(
                        light(x - 4, y + j) and light(x + BAR_W + 4, y + j) for j in range(0, BAR_H, 8)):
                    return x, y
            x += 1
    return None


def main():
    mode, appdir = sys.argv[1], os.path.abspath(sys.argv[2])
    model = sys.argv[3] if len(sys.argv) > 3 else "68030"
    result = os.path.join(appdir, "PWR1.result")
    darling = os.environ.get("DARLING", "darling")
    if mode == "wayland":
        env = ["DARLING_APPKIT_BACKEND=wayland", "WAYLAND_DISPLAY=" + os.environ["WAYLAND_DISPLAY"]]
        if os.environ.get("XDG_RUNTIME_DIR"):
            env.append("XDG_RUNTIME_DIR=" + os.environ["XDG_RUNTIME_DIR"])
    else:
        env = ["DISPLAY=" + os.environ["DISPLAY"]]
    env.append("DARLING_M68K_MODEL=" + model)
    try:
        os.unlink(result)
    except FileNotFoundError:
        pass
    log = open(os.path.join(appdir, "run.log"), "w")
    guest = subprocess.Popen(["timeout", "-s", "KILL", "300", darling, "shell", "env"] + env + [drive.LAUNCH, "/Volumes/SystemRoot" + os.path.join(appdir, "pollwrite1")],
                             stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT, cwd=appdir)
    try:
        end = time.time() + 150
        while time.time() < end and step_of(result) < 1 and guest.poll() is None:
            time.sleep(0.5)
        if step_of(result) < 1:
            print("FAIL: the application never started its frames")
        else:
            time.sleep(1.5)
            places = []
            for n in range(4):
                image = shoot(mode)
                image.save(os.path.join(appdir, "shot%d.png" % n))
                # only the program's own window counts: the host may show the screen's memory in a surface of its own as well
                rect = window_rect(mode, "pollwrite")
                places.append(find_bar(image.crop((rect[0], rect[1], rect[0] + rect[2], rect[1] + rect[3]))) if rect else None)
                time.sleep(1.3)
            xs = sorted(set(p[0] for p in places if p))
            ok = len(xs) >= 3
            print(("OK" if ok else "FAIL") + " the bar written to the screen's memory by a program that only polls is on the host's screen at %d places of 4 shots (%s)"
                  % (len(xs), ", ".join("%d,%d" % p if p else "none" for p in places)))
    finally:
        try:
            guest.wait(timeout=int(os.environ.get("HOLD_WAIT", "200")))
        except subprocess.TimeoutExpired:
            guest.kill()
            guest.wait()
        subprocess.run([darling, "shutdown"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT, timeout=60)
    print("guest exit status %d" % guest.returncode)
    return 0


if __name__ == "__main__":
    sys.exit(main())
