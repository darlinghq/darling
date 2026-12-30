#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Runs the Standard File fixture (sf1) in the guest and plays the user of its dialogs.

  drive.py MODE APPDIR [MODEL]

MODE is x11 (the X server in $DISPLAY, with a window manager and xdotool) or wayland ($WAYLAND_DISPLAY and $XDG_RUNTIME_DIR name a headless
sway whose windows float; $SWAYSOCK or the socket in $XDG_RUNTIME_DIR; $KEYS_INJECTOR is virtual-keyboard-keys, which takes a pause in
milliseconds and evdev key codes with :1 and :0 for press and release). APPDIR holds the fixture (sf1, sf1.rsrc), which is
launched with the files it offers beside it. The application writes SF1.result before each dialog (the step word); this script
answers each dialog when it is shown:
  1 Save (StandardPutFile): types the name sf1out and accepts
  2 Open (StandardGetFile): clicks alpha.txt, the one file the type list and the file filter leave enabled, and accepts; on Wayland, where
    no pointer can be injected into a headless sway (only keys: virtual-keyboard-keys), cancels
  3 Open (SFGetFile): cancels
  4 Save (SFPutFile): accepts the proposed name
  5 Save (SFPutFile with a hook that reads the name item): accepts the proposed name
DARLING names the launcher (default: darling); DARLING_M68K_MODEL is set from MODEL.
"""
import json
import os
import subprocess
import sys
import time

LAUNCH = "/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp"
EVDEV = {"Return": 28, "Escape": 1, "ctrl": 29, "a": 30, "s": 31, "f": 33, "1": 2, "o": 24, "u": 22, "t": 20}
# the row of alpha.txt (the first row of the file list), from the top left corner of the dialog window's content
ROW_X, ROW_Y = 237, 81


def step_of(path):
    try:
        data = open(path, "rb").read()
    except OSError:
        return 0
    return int.from_bytes(data[4:6], "big") if len(data) >= 6 and data[:4] == b"SFP1" else 0


def wait_step(path, n, guest, seconds=150):
    end = time.time() + seconds
    while time.time() < end:
        if step_of(path) == n:
            return True
        if guest.poll() is not None:
            return step_of(path) >= n
        time.sleep(0.5)
    return False


class X11User:
    def key(self, combo):
        subprocess.run(["xdotool", "key", combo], timeout=30, check=True)

    def type(self, text):
        subprocess.run(["xdotool", "type", "--delay", "80", text], timeout=30, check=True)

    def window(self):
        out = subprocess.run(["xdotool", "search", "--onlyvisible", "--name", "^(Open|Save)$"], capture_output=True, text=True, timeout=30).stdout.split()
        if not out:
            return None
        geo = subprocess.run(["xdotool", "getwindowgeometry", "--shell", out[-1]], capture_output=True, text=True, timeout=30).stdout
        v = dict(line.split("=") for line in geo.split())
        return int(v["X"]), int(v["Y"])

    def click(self, dx, dy):
        w = self.window()
        if w is None:
            return False
        subprocess.run(["xdotool", "mousemove", str(w[0] + dx), str(w[1] + dy), "mousedown", "1", "sleep", "0.12", "mouseup", "1"], timeout=30, check=True)
        return True


class WaylandUser:
    def __init__(self):
        self.injector = os.environ["KEYS_INJECTOR"]

    def _evdev(self, name):
        return EVDEV[name]

    def key(self, combo):
        codes = [self._evdev(n) for n in combo.split("+")]
        args = ["%d:1" % c for c in codes] + ["%d:0" % c for c in reversed(codes)]
        subprocess.run([self.injector, "100"] + args, timeout=30, check=True)

    def type(self, text):
        for ch in text:
            self.key(ch)

    def window(self):
        tree = json.loads(subprocess.run(["swaymsg", "-t", "get_tree"], capture_output=True, text=True, timeout=30).stdout)
        found = []

        def walk(node):
            if node.get("name") in ("Open", "Save") and node.get("rect", {}).get("width", 0) > 100:
                found.append(node["rect"])
            for child in node.get("nodes", []) + node.get("floating_nodes", []):
                walk(child)
        walk(tree)
        return (found[-1]["x"], found[-1]["y"]) if found else None

    def click(self, dx, dy):
        w = self.window()
        if w is None:
            return False
        for cmd in ("cursor set %d %d" % (w[0] + dx, w[1] + dy), "cursor press button1", "cursor release button1"):
            subprocess.run(["swaymsg", "seat", "-", *cmd.split()], capture_output=True, timeout=30, check=True)
            time.sleep(0.1)
        return True


def environment(mode):
    """The guest environment (a list of NAME=value) and the user object for MODE"""
    env = []
    if mode == "wayland":
        env += ["DARLING_APPKIT_BACKEND=wayland", "WAYLAND_DISPLAY=" + os.environ["WAYLAND_DISPLAY"]]
        if os.environ.get("XDG_RUNTIME_DIR"):
            env.append("XDG_RUNTIME_DIR=" + os.environ["XDG_RUNTIME_DIR"])
        return env, WaylandUser()
    if mode == "x11":
        return ["DISPLAY=" + os.environ["DISPLAY"]], X11User()
    sys.exit("unknown mode " + mode)


def make_files(appdir):
    """The files the dialogs offer: alpha.txt and hide.txt have the Finder type 'TEXT' (the extended attribute that holds the Finder information
    in the Darling prefix), beta.dat has none"""
    for name in ("alpha.txt", "beta.dat", "hide.txt"):
        with open(os.path.join(appdir, name), "w") as f:
            f.write("hello" if name == "alpha.txt" else "other")
    finder_info = b"TEXTttxt" + bytes(24)
    for name in ("alpha.txt", "hide.txt"):
        os.setxattr(os.path.join(appdir, name), "user.com.apple.FinderInfo", finder_info)


def main():
    mode, appdir = sys.argv[1], os.path.abspath(sys.argv[2])
    model = sys.argv[3] if len(sys.argv) > 3 else "68030"
    result = os.path.join(appdir, "SF1.result")
    darling = os.environ.get("DARLING", "darling")
    env, user = environment(mode)
    env.append("DARLING_M68K_MODEL=" + model)
    make_files(appdir)
    try:
        os.unlink(result)
    except FileNotFoundError:
        pass
    log = open(os.path.join(appdir, "run.log"), "w")
    guest = subprocess.Popen(["timeout", "-s", "KILL", "400", darling, "shell", "env"] + env + [LAUNCH, "/Volumes/SystemRoot" + os.path.join(appdir, "sf1")],
                             stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT, cwd=appdir)
    failures = 0
    actions = {
        1: lambda: (user.key("ctrl+a"), user.type("sf1out"), user.key("Return")),
        2: (lambda: user.key("Escape")) if mode == "wayland" else (lambda: (user.click(ROW_X, ROW_Y), time.sleep(1), user.key("Return"))),
        3: lambda: user.key("Escape"),
        4: lambda: user.key("Return"),
        5: lambda: user.key("Return"),
    }
    try:
        for n in (1, 2, 3, 4, 5):
            if not wait_step(result, n, guest):
                print("FAIL: dialog %d is never shown" % n)
                failures += 1
                break
            time.sleep(6)  # the window is up and has the keyboard focus
            actions[n]()
        wait_step(result, 6, guest, 60)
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
