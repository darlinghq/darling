#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Runs the Standard File type selection fixture (sftype1) in the guest and types in its dialogs.

  drive.py MODE APPDIR [MODEL]

MODE is x11 (the X server in $DISPLAY, with a window manager and xdotool) or wayland ($WAYLAND_DISPLAY, $XDG_RUNTIME_DIR and the headless sway
of $SWAYSOCK; the keys are typed with wtype after the dialog's window is focused). APPDIR holds the fixture (sftype1, sftype1.rsrc), which is
launched with the files it offers beside it (alpha.txt, hide.txt of the Finder type 'TEXT', beta.dat of no type, and a folder 'zdir' that sorts
after them). The application writes SFTYPE1.result before each dialog (the step word). In the keys below a number is a pause in seconds.
"""
import json
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "sf1"))
import drive  # noqa: E402  the environment of the guest and the files, shared with the Standard File fixtures


# 2.5 seconds is longer than the 60 ticks (twice KeyThresh) after which the typed string starts anew
KEYS = (["z", 2.5, "h", "Return"], ["f", "Return"], ["Tab", "h", "Return", "Return"], ["Tab", "Tab", "q", "Return"], ["h", "Return"])


def focus_window():
    """Gives the keyboard focus to the application's window in sway (a headless sway has no pointer to click with)"""
    tree = json.loads(subprocess.run(["swaymsg", "-t", "get_tree"], capture_output=True, text=True, timeout=30).stdout)
    found = []

    def walk(node):
        children = node.get("nodes", []) + node.get("floating_nodes", [])
        if not children and node.get("pid") and node.get("type") in ("con", "floating_con"):
            found.append(node["id"])
        for child in children:
            walk(child)
    walk(tree)
    if found:
        subprocess.run(["swaymsg", "[con_id=%d] focus" % found[-1]], capture_output=True, timeout=30)
        time.sleep(1)


def step_of(path):
    try:
        data = open(path, "rb").read()
    except OSError:
        return 0
    return int.from_bytes(data[4:6], "big") if len(data) >= 6 and data[:4] == b"SFK1" else 0


def wait_step(path, n, guest, seconds=150):
    end = time.time() + seconds
    while time.time() < end:
        if step_of(path) == n:
            return True
        if guest.poll() is not None:
            return step_of(path) >= n
        time.sleep(0.5)
    return False


def press_keys(mode, keys):
    """Types the key names (xdotool names, which are also the keysym names wtype takes) one after the other"""
    if mode == "x11":
        for k in keys:
            if isinstance(k, float):
                time.sleep(k)
                continue
            subprocess.run(["xdotool", "key", k], timeout=30, check=True)
            time.sleep(1)
    else:
        focus_window()
        for k in keys:
            if isinstance(k, float):
                time.sleep(k)
                continue
            subprocess.run(["wtype", "-s", "200", "-P", k, "-s", "300", "-p", k], check=True, timeout=30)
            time.sleep(1)


def main():
    mode, appdir = sys.argv[1], os.path.abspath(sys.argv[2])
    model = sys.argv[3] if len(sys.argv) > 3 else "68030"
    result = os.path.join(appdir, "SFTYPE1.result")
    darling = os.environ.get("DARLING", "darling")
    env, _user = drive.environment(mode)
    env.append("DARLING_M68K_MODEL=" + model)
    drive.make_files(appdir)
    os.makedirs(os.path.join(appdir, "zdir"), exist_ok=True)
    try:
        os.unlink(result)
    except FileNotFoundError:
        pass
    log = open(os.path.join(appdir, "run.log"), "w")
    guest = subprocess.Popen(["timeout", "-s", "KILL", "300", darling, "shell", "env"] + env + [drive.LAUNCH, "/Volumes/SystemRoot" + os.path.join(appdir, "sftype1")],
                             stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT, cwd=appdir)
    failures = 0
    try:
        for n, keys in enumerate(KEYS, 1):
            if not wait_step(result, n, guest):
                print("FAIL: dialog %d is never shown" % n)
                failures += 1
                break
            time.sleep(6)  # the window is up and has the keyboard focus
            press_keys(mode, keys)
        wait_step(result, len(KEYS) + 1, guest, 60)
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
