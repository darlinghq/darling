#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Runs the Standard File dialog hook fixture (sf3) in the guest and plays the user of its dialog.

  drive.py MODE APPDIR [MODEL]

MODE is x11 (the X server in $DISPLAY, with a window manager and xdotool) or wayland ($WAYLAND_DISPLAY and $XDG_RUNTIME_DIR name a headless sway;
wtype gives it the key). APPDIR holds the fixture (sf3, sf3.rsrc). The application writes SF3.result before the dialog (the step word); this script
waits for it, takes a screenshot of the dialog (APPDIR/shot.png: import on x11, grim on wayland), presses Down (selects the first entry, the folder AAfolder) and
presses Escape (Cancel). DARLING names the launcher (default: darling);
DARLING_M68K_MODEL is set from MODEL.
"""
import os
import subprocess
import sys
import time

LAUNCH = "/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp"


def step_of(path):
    try:
        data = open(path, "rb").read()
    except OSError:
        return 0
    return int.from_bytes(data[4:6], "big") if len(data) >= 6 and data[:4] == b"SFP3" else 0


def wait_step(path, n, guest, seconds=150):
    end = time.time() + seconds
    while time.time() < end:
        if step_of(path) == n:
            return True
        if guest.poll() is not None:
            return step_of(path) >= n
        time.sleep(0.5)
    return False


def press(mode, *keys):
    if mode == "x11":
        subprocess.run(["xdotool", "key"] + list(keys), timeout=30, check=True)
    else:
        # the pause lets the client get the new virtual keyboard's keymap before the key
        cmd = ["wtype", "-s", "200"]
        for k in keys:
            cmd += ["-k", k]
        subprocess.run(cmd, timeout=30, check=True)


def shot(mode, path):
    if mode == "x11":
        subprocess.run(["import", "-window", "root", path], timeout=60, check=True)
    else:
        subprocess.run(["grim", path], timeout=60, check=True)


def main():
    mode, appdir = sys.argv[1], os.path.abspath(sys.argv[2])
    model = sys.argv[3] if len(sys.argv) > 3 else "68030"
    result = os.path.join(appdir, "SF3.result")
    darling = os.environ.get("DARLING", "darling")
    if mode == "wayland":
        env = ["DARLING_APPKIT_BACKEND=wayland", "WAYLAND_DISPLAY=" + os.environ["WAYLAND_DISPLAY"]]
        if os.environ.get("XDG_RUNTIME_DIR"):
            env.append("XDG_RUNTIME_DIR=" + os.environ["XDG_RUNTIME_DIR"])
    elif mode == "x11":
        env = ["DISPLAY=" + os.environ["DISPLAY"]]
    else:
        sys.exit("unknown mode " + mode)
    env.append("DARLING_M68K_MODEL=" + model)
    try:
        os.unlink(result)
    except FileNotFoundError:
        pass
    log = open(os.path.join(appdir, "run.log"), "w")
    guest = subprocess.Popen(["timeout", "-s", "KILL", "300", darling, "shell", "env"] + env + [LAUNCH, "/Volumes/SystemRoot" + os.path.join(appdir, "sf3")],
                             stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT, cwd=appdir)
    failures = 0
    try:
        if not wait_step(result, 1, guest):
            print("FAIL: the dialog is never shown")
            failures += 1
        else:
            time.sleep(6)  # the window is up and has the keyboard focus
            shot(mode, os.path.join(appdir, "shot.png"))
            press(mode, "Down")  # from the first item, the folder, and back to it
            time.sleep(2)
            press(mode, "Up")
            time.sleep(4)
            press(mode, "Escape")
        wait_step(result, 2, guest, 60)
    finally:
        try:
            guest.wait(timeout=30)
        except subprocess.TimeoutExpired:
            guest.kill()
            guest.wait()
        subprocess.run([darling, "shutdown"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=60)
    print("guest exit status %d" % guest.returncode)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
