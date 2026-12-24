#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Runs the busy drawing fixture (busydraw1) in the guest and looks at the host's screen while the program draws its frames.

  drive.py MODE APPDIR [MODEL]

MODE is x11 (the X server in $DISPLAY, ImageMagick's import) or wayland ($WAYLAND_DISPLAY, $XDG_RUNTIME_DIR, grim and the headless sway of
$SWAYSOCK). The fixture has the classic screen and a window as large as it, and then, asking for no event, draws with QuickDraw a black bar of
80 x 40 pixels that moves eight pixels every tenth of a second. The host's screen is photographed four times, 1.3 seconds apart; the bar must
show in the window of the classic screen at three places at least (the screen may be shown at a scale: the bar is found by its rows of black).
Prints "OK ..." and "FAIL ..." lines for check_result.py, and keeps the shots as APPDIR/shotN.png.
Needs python3 with PIL."""
import importlib.util
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "sf1"))
import drive  # noqa: E402  the launcher's path, shared with the Standard File fixtures

# the photographs and the window's place, as the poll and write fixture takes them
_spec = importlib.util.spec_from_file_location("pollwrite_drive", os.path.join(HERE, "..", "pollwrite1", "drive.py"))
pollwrite = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(pollwrite)

TITLE = "busydraw1"


def step_of(path):
    try:
        data = open(path, "rb").read()
    except OSError:
        return 0
    return int.from_bytes(data[4:6], "big") if len(data) >= 6 and data[:4] == b"BSY1" else 0


def find_bar(image):
    """The left edge of the bar: the most common start of the runs of at least 60 black pixels on a row (the bar's rows), or None"""
    w, h = image.size
    data = image.tobytes()
    starts = {}
    for y in range(h):
        row = data[y * w:(y + 1) * w]
        x = 0
        while x < w:
            if row[x] < 64:
                s = x
                while x < w and row[x] < 64:
                    x += 1
                if 60 <= x - s < w // 2:
                    starts[s] = starts.get(s, 0) + 1
            else:
                x += 1
    best = max(starts.items(), key=lambda kv: kv[1], default=None)
    return best[0] if best and best[1] >= 20 else None


def main():
    mode, appdir = sys.argv[1], os.path.abspath(sys.argv[2])
    model = sys.argv[3] if len(sys.argv) > 3 else "68030"
    result = os.path.join(appdir, "BSY1.result")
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
    guest = subprocess.Popen(["timeout", "-s", "KILL", "300", darling, "shell", "env"] + env + [drive.LAUNCH, "/Volumes/SystemRoot" + os.path.join(appdir, "busydraw1")],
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
                image = pollwrite.shoot(mode)
                image.save(os.path.join(appdir, "shot%d.png" % n))
                rect = pollwrite.window_rect(mode, TITLE)
                places.append(find_bar(image.crop((rect[0], rect[1], rect[0] + rect[2], rect[1] + rect[3]))) if rect else None)
                time.sleep(1.3)
            xs = sorted(set(p for p in places if p is not None))
            ok = len(xs) >= 3
            print(("OK" if ok else "FAIL") + " the bar that a program drew with QuickDraw without asking for events is on the host's screen at %d places of 4 shots (%s)"
                  % (len(xs), ", ".join("%d" % p if p is not None else "none" for p in places)))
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
