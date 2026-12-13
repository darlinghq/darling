#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Runs the window mode fixture (winmode1) in the guest and looks at the screen while it waits.

  drive.py MODE APPDIR [MODEL]

MODE is x11 (the X server in $DISPLAY, with a window manager and xdotool) or wayland ($WAYLAND_DISPLAY, $XDG_RUNTIME_DIR and the headless sway of $SWAYSOCK;
the screen is read with grim). The fixture has a document window and a second window that it never shows until its step 2. The desktop is given a solid
colour first (sway). In step 1 the window named hiddenw must not be on the screen and the desktop must still show (on X11: no window of the application is of
the desktop kind; on Wayland: a pixel outside the windows has the colour); in
step 2 hiddenw must be on the screen. The checks are printed as "OK ..." and "FAIL ..." lines, which check_result.py reads; the application writes WMD1.result
while it waits (the step word).
"""
import json
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "sf1"))
import drive  # noqa: E402  the launcher's path, shared with the Standard File fixtures

COLOUR = (0x33, 0x66, 0x99)
PROBE = (8, 8)  # a pixel at the top left of the screen, which no window of the fixture covers (Wayland)


def step_of(path):
    try:
        data = open(path, "rb").read()
    except OSError:
        return 0
    return int.from_bytes(data[4:6], "big") if len(data) >= 6 and data[:4] == b"WMD1" else 0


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
    def prepare(self):
        pass

    def window_up(self, name):
        out = subprocess.run(["xdotool", "search", "--onlyvisible", "--name", "^%s$" % name], capture_output=True, text=True, timeout=30).stdout.split()
        return bool(out)

    def desktop_shows(self):
        """No window of the application is of the desktop kind and on the screen (such a window replaces the desktop)"""
        ids = subprocess.run(["xdotool", "search", "--onlyvisible", "--class", "LaunchCFMApp"], capture_output=True, text=True, timeout=30).stdout.split()
        for wid in ids:
            kind = subprocess.run(["xprop", "-id", wid, "_NET_WM_WINDOW_TYPE"], capture_output=True, text=True, timeout=30).stdout
            if "_NET_WM_WINDOW_TYPE_DESKTOP" in kind:
                return False
        return True


class WaylandScreen:
    def prepare(self):
        subprocess.run(["swaymsg", "output", "*", "bg", "#%02x%02x%02x" % COLOUR, "solid_color"], capture_output=True, timeout=30, check=True)

    def window_up(self, name):
        tree = json.loads(subprocess.run(["swaymsg", "-t", "get_tree"], capture_output=True, text=True, timeout=30).stdout)
        found = []

        def walk(node):
            if node.get("name") == name and node.get("rect", {}).get("width", 0) > 0:
                found.append(node)
            for child in node.get("nodes", []) + node.get("floating_nodes", []):
                walk(child)
        walk(tree)
        return bool(found)

    def desktop_shows(self):
        """A pixel that no window covers has the colour of the desktop"""
        out = subprocess.run(["grim", "-g", "%d,%d 1x1" % PROBE, "-t", "ppm", "-"], capture_output=True, timeout=30).stdout
        return tuple(out[-3:]) == COLOUR


def main():
    mode, appdir = sys.argv[1], os.path.abspath(sys.argv[2])
    model = sys.argv[3] if len(sys.argv) > 3 else "68030"
    result = os.path.join(appdir, "WMD1.result")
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
    screen.prepare()
    try:
        os.unlink(result)
    except FileNotFoundError:
        pass
    log = open(os.path.join(appdir, "run.log"), "w")
    guest = subprocess.Popen(["timeout", "-s", "KILL", "300", darling, "shell", "env"] + env + [drive.LAUNCH, "/Volumes/SystemRoot" + os.path.join(appdir, "winmode1")],
                             stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT, cwd=appdir)
    try:
        if not wait_step(result, 1, guest):
            print("FAIL: the application never reached step 1")
        else:
            time.sleep(4)  # the window system has had time to show what the application drew
            if screen.window_up("winmode1"):
                print("OK the document window is up")
            else:
                print("FAIL the document window is not up")
            if screen.window_up("hiddenw"):
                print("FAIL the window that was never shown is on the screen")
            else:
                print("OK the window that was never shown is not on the screen")
            if screen.desktop_shows():
                print("OK the desktop shows")
            else:
                print("FAIL the screen of the program covers the desktop")
        if not wait_step(result, 2, guest):
            print("FAIL: the application never reached step 2")
        else:
            time.sleep(4)
            if screen.window_up("hiddenw"):
                print("OK the window is on the screen once it is shown")
            else:
                print("FAIL the window is not on the screen after ShowWindow")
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
