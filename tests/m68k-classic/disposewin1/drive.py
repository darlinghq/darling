#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Runs the disposed window fixture (disposewin1) in the guest and looks at the window system while it waits.

  drive.py MODE APPDIR [MODEL]

MODE is x11 (the X server in $DISPLAY, with a window manager, xdotool and ImageMagick's import) or wayland ($WAYLAND_DISPLAY, $XDG_RUNTIME_DIR and the headless
sway of $SWAYSOCK; the screen is read with grim). The fixture makes a large black window ("bigwin") and a small white one ("smallwin") in front of it.
Step 1: both are up, and the small one shows white (nothing of the large one over it). Step 2: the application has disposed of the large window: it is no longer
on the screen, and the small window still shows white. The checks are printed as "OK ..." and "FAIL ..." lines, which check_result.py reads. Needs python3 with PIL.
"""
import importlib.util
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("screenwrite_drive", os.path.join(HERE, "..", "screenwrite1", "drive.py"))
shared = importlib.util.module_from_spec(spec)
spec.loader.exec_module(shared)  # the screens (X11 and sway) and the launcher's path, shared with the screen writes fixture
drive = shared.drive


def step_of(path):
    try:
        data = open(path, "rb").read()
    except OSError:
        return 0
    return int.from_bytes(data[4:6], "big") if len(data) >= 6 and data[:4] == b"DSW1" else 0


def wait_step(path, n, guest, seconds=150):
    end = time.time() + seconds
    while time.time() < end:
        if step_of(path) == n:
            return True
        if guest.poll() is not None:
            return step_of(path) >= n
        time.sleep(0.5)
    return False


def main():
    mode, appdir = sys.argv[1], os.path.abspath(sys.argv[2])
    model = sys.argv[3] if len(sys.argv) > 3 else "68030"
    result = os.path.join(appdir, "DSW1.result")
    darling = os.environ.get("DARLING", "darling")
    if mode == "wayland":
        env = ["DARLING_APPKIT_BACKEND=wayland", "WAYLAND_DISPLAY=" + os.environ["WAYLAND_DISPLAY"]]
        if os.environ.get("XDG_RUNTIME_DIR"):
            env.append("XDG_RUNTIME_DIR=" + os.environ["XDG_RUNTIME_DIR"])
        screen = shared.WaylandScreen()
    else:
        env = ["DISPLAY=" + os.environ["DISPLAY"]]
        screen = shared.X11Screen()
    env.append("DARLING_M68K_MODEL=" + model)
    try:
        os.unlink(result)
    except FileNotFoundError:
        pass
    log = open(os.path.join(appdir, "run.log"), "w")
    guest = subprocess.Popen(["timeout", "-s", "KILL", "300", darling, "shell", "env"] + env + [drive.LAUNCH, "/Volumes/SystemRoot" + os.path.join(appdir, "disposewin1")],
                             stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT, cwd=appdir)
    try:
        for step in (1, 2):
            if not wait_step(result, step, guest):
                print("FAIL: the application never reached step %d" % step)
                continue
            time.sleep(4)  # the window system has had time to show what the application did
            big = screen.shot("bigwin")
            small = screen.shot("smallwin")
            if step == 1:
                print(("OK" if big is not None else "FAIL") + " the large window is up")
            else:
                print(("OK" if big is None else "FAIL") + " the large window is gone after DisposeWindow")
            if small is None:
                print("FAIL the small window is not up after step %d" % step)
            else:
                n = shared.black(small)
                total = small.size[0] * small.size[1]
                print(("OK" if n <= total * 0.02 else "FAIL") + " the small window shows its own content after step %d (%d of %d pixels black)" % (step, n, total))
        wait_step(result, 3, guest, 60)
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
