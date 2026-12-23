#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Runs the dialog input fixture (dlgin1) in the guest and plays its user: in the first modal dialog the user types "abc" and clicks OK, in the second
the user clicks Cancel.

  drive.py MODE APPDIR [MODEL]

MODE is x11 (the X server in $DISPLAY, with a window manager and xdotool) or wayland ($WAYLAND_DISPLAY, $XDG_RUNTIME_DIR, the headless sway of $SWAYSOCK; the keys
are typed with wtype and the pointer is $WAYLAND_POINTER, the helper of the guest-testing scripts that reads move, press and release from its input). The fixture has the classic screen to itself, which is one window of the window system
whose content is the 512 by 342 screen at a whole-number scale; the points of the dialog are in the screen's coordinates. The application writes
DGI1.result before each dialog (the step word).
"""
import json
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "sf1"))
import drive  # noqa: E402  the launcher's path, shared with the Standard File fixtures

NAME = "dlgin1"
# the global points of the dialog's items (the dialog is at top 80, left 60; the OK button is local (20, 80) to (90, 100), Cancel (150, 80) to (220, 100))
OK = (60 + 55, 80 + 90)
CANCEL = (60 + 185, 80 + 90)


def step_of(path):
    try:
        data = open(path, "rb").read()
    except OSError:
        return 0
    return int.from_bytes(data[4:6], "big") if len(data) >= 6 and data[:4] == b"DGI1" else 0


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
    def window(self):
        """The top left corner and the width of the application's window (its client area)"""
        out = subprocess.run(["xdotool", "search", "--onlyvisible", "--name", "^%s$" % NAME], capture_output=True, text=True, timeout=30).stdout.split()
        if not out:
            return None
        info = subprocess.run(["xwininfo", "-id", out[-1]], capture_output=True, text=True, timeout=30).stdout
        v = {}
        for line in info.splitlines():
            if ":" in line:
                k, _, val = line.partition(":")
                v[k.strip()] = val.strip()
        return out[-1], int(v["Absolute upper-left X"]), int(v["Absolute upper-left Y"]), int(v["Width"])

    def focus(self):
        w = self.window()
        if w:
            subprocess.run(["xdotool", "windowfocus", w[0]], timeout=30)
            time.sleep(1)

    def type(self, text):
        for ch in text:
            subprocess.run(["xdotool", "key", ch], timeout=30, check=True)
            time.sleep(0.3)

    def click(self, point):
        w = self.window()
        if w is None:
            return False
        scale = max(1, w[3] // 512)
        subprocess.run(["xdotool", "mousemove", str(w[1] + point[0] * scale), str(w[2] + point[1] * scale), "click", "1"], timeout=30, check=True)
        return True


class WaylandUser:
    def __init__(self):
        # the pointer is one virtual pointer that lives for the whole test (a pointer made for one click is gone before the next; a headless sway has no other)
        # the helper takes positions in an output of the size WIDTH x HEIGHT (1920x1080 unless told): tell it the size of the sway's output
        outputs = json.loads(subprocess.run(["swaymsg", "-t", "get_outputs"], capture_output=True, text=True, timeout=30).stdout)
        rect = next(o["rect"] for o in outputs if o.get("active"))
        self.pointer = subprocess.Popen([os.environ.get("WAYLAND_POINTER", "wp")], stdin=subprocess.PIPE, text=True,
                                        env=dict(os.environ, WIDTH=str(rect["width"]), HEIGHT=str(rect["height"])))
        time.sleep(1)

    def close(self):
        self.pointer.stdin.write("quit\n")
        self.pointer.stdin.flush()
        self.pointer.wait(timeout=30)

    def window(self):
        tree = json.loads(subprocess.run(["swaymsg", "-t", "get_tree"], capture_output=True, text=True, timeout=30).stdout)
        found = []

        def walk(node):
            if node.get("name") == NAME and node.get("rect", {}).get("width", 0) > 100:
                found.append(node)
            for child in node.get("nodes", []) + node.get("floating_nodes", []):
                walk(child)
        walk(tree)
        return found[-1] if found else None

    def focus(self):
        w = self.window()
        if w:
            subprocess.run(["swaymsg", "[con_id=%d] focus" % w["id"]], capture_output=True, timeout=30)
            time.sleep(1)

    def type(self, text):
        for ch in text:
            subprocess.run(["wtype", "-s", "200", "-P", ch, "-s", "300", "-p", ch], timeout=30, check=True)
            time.sleep(0.3)

    def click(self, point):
        w = self.window()
        if w is None:
            return False
        r = w["rect"]
        scale = max(1, r["width"] // 512)
        x, y = r["x"] + point[0] * scale, r["y"] + point[1] * scale
        for cmd in ("move %d %d" % (x, y), "press", "release"):
            self.pointer.stdin.write(cmd + "\n")
            self.pointer.stdin.flush()
            time.sleep(0.3)
        return True


def main():
    mode, appdir = sys.argv[1], os.path.abspath(sys.argv[2])
    model = sys.argv[3] if len(sys.argv) > 3 else "68030"
    result = os.path.join(appdir, "DGI1.result")
    darling = os.environ.get("DARLING", "darling")
    if mode == "wayland":
        env = ["DARLING_APPKIT_BACKEND=wayland", "WAYLAND_DISPLAY=" + os.environ["WAYLAND_DISPLAY"]]
        if os.environ.get("XDG_RUNTIME_DIR"):
            env.append("XDG_RUNTIME_DIR=" + os.environ["XDG_RUNTIME_DIR"])
        user = WaylandUser()
    else:
        env = ["DISPLAY=" + os.environ["DISPLAY"]]
        user = X11User()
    env.append("DARLING_M68K_MODEL=" + model)
    try:
        os.unlink(result)
    except FileNotFoundError:
        pass
    log = open(os.path.join(appdir, "run.log"), "w")
    guest = subprocess.Popen(["timeout", "-s", "KILL", "300", darling, "shell", "env"] + env + [drive.LAUNCH, "/Volumes/SystemRoot" + os.path.join(appdir, NAME)],
                             stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT, cwd=appdir)
    failures = 0
    try:
        for n in (1, 2):
            if not wait_step(result, n, guest):
                print("FAIL: dialog %d is never shown" % n)
                failures += 1
                break
            time.sleep(6)  # the dialog is up
            user.focus()
            if n == 1:
                user.type("abc")
                time.sleep(1)
                user.click(OK)
            else:
                user.click(CANCEL)
        wait_step(result, 3, guest, 60)
    finally:
        if mode == "wayland":
            user.close()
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
