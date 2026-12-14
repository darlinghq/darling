#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Runs the huge window fixture (hugewin1) in the guest and looks at the host's screen after the program wrote into the screen's memory.

  drive.py MODE APPDIR [MODEL]

MODE is x11 (the X server in $DISPLAY, ImageMagick's import) or wayland ($WAYLAND_DISPLAY, $XDG_RUNTIME_DIR, grim and the headless sway of
$SWAYSOCK). The fixture makes a plain window of -8000, -8000, 8000, 8000, draws nothing in it and writes a black bar of 80 x 40 pixels
straight into the screen's memory; the bar must show on the host's screen as a block of black pixels with white around it (the program's
screen is white where nothing is drawn). Prints "OK ..." and "FAIL ..." lines for check_result.py, and keeps the shot as APPDIR/shot.png.
Needs python3 with PIL."""
import io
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
    return int.from_bytes(data[4:6], "big") if len(data) >= 6 and data[:4] == b"HWN1" else 0


def shoot(mode):
    cmd = ["grim", "-t", "png", "-"] if mode == "wayland" else ["import", "-window", "root", "png:-"]
    return Image.open(io.BytesIO(subprocess.run(cmd, capture_output=True, timeout=60).stdout)).convert("L")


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


def stray_dark(image, where):
    """The number of dark pixels of the screen outside the bar at `where` (and a margin of 4 pixels around it): the program's windows show
    the screen's memory, so the bar shows once; a second surface of the window system with a copy of the screen shows it a second time"""
    w, h = image.size
    x0, y0 = where
    count = 0
    data = image.tobytes()
    for y in range(h):
        row = data[y * w:(y + 1) * w]
        if y0 - 4 <= y < y0 + BAR_H + 4:
            row = row[:max(x0 - 4, 0)] + row[min(x0 + BAR_W + 4, w):]
        count += sum(1 for v in row if v < 64)
    return count


def main():
    mode, appdir = sys.argv[1], os.path.abspath(sys.argv[2])
    model = sys.argv[3] if len(sys.argv) > 3 else "68030"
    result = os.path.join(appdir, "HWN1.result")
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
    guest = subprocess.Popen(["timeout", "-s", "KILL", "300", darling, "shell", "env"] + env + [drive.LAUNCH, "/Volumes/SystemRoot" + os.path.join(appdir, "hugewin1")],
                             stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT, cwd=appdir)
    try:
        end = time.time() + 150
        while time.time() < end and step_of(result) < 1 and guest.poll() is None:
            time.sleep(0.5)
        if step_of(result) < 1:
            print("FAIL: the application never wrote its bar")
        else:
            time.sleep(6)  # the window system has had time to show what the application wrote
            image = shoot(mode)
            image.save(os.path.join(appdir, "shot.png"))
            where = find_bar(image)
            print(("OK" if where else "FAIL") + " the bar written to the screen's memory shows on the host's screen (%s)" % ("at %d,%d" % where if where else "not found, a window of the program covers it"))
            if where:
                stray = stray_dark(image, where)
                print(("OK" if stray < 64 else "FAIL") + " the screen's memory is shown by the program's windows only (%d dark pixels outside the bar%s)" % (
                    stray, "" if stray < 64 else ": a second surface shows a copy of the screen"))
    finally:
        try:
            guest.wait(timeout=int(os.environ.get("HOLD_WAIT", "200")))
        except subprocess.TimeoutExpired:
            guest.kill()
            guest.wait()
        subprocess.run([darling, "shutdown"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=60)
    print("guest exit status %d" % guest.returncode)
    return 0


if __name__ == "__main__":
    sys.exit(main())
