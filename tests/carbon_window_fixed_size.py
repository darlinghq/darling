#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# Runs the guest program carbon_window_fixed_size and asks the window system whether its two windows, which have no size box (a plain
# box of 300x200 and a document window without the grow box of 320x240), are of a fixed size:
#   sway  the windows float (sway floats a toplevel whose minimum and maximum sizes are equal) at their own size, not tiled to the
#         size of the output; SWAYSOCK and WAYLAND_DISPLAY name the compositor
#   x11   their WM_NORMAL_HINTS have a minimum size equal to the maximum size; DISPLAY names the X server (xprop, xdotool)
#
#   carbon_window_fixed_size.py sway|x11 PROGRAM     PROGRAM is the guest program (a host path); DARLING names the launcher
import json
import os
import re
import subprocess
import sys
import time

mode, program = sys.argv[1], os.path.realpath(sys.argv[2])
darling = os.environ.get("DARLING", "darling")
failures = 0


def check(ok, what, detail=""):
    global failures
    print(("PASS: " if ok else "FAIL: ") + what + ((" (" + detail + ")") if detail else ""))
    failures += 0 if ok else 1


guest = subprocess.Popen([darling, "shell", "/Volumes/SystemRoot" + program], stdout=subprocess.PIPE, text=True)
ready = False
end = time.time() + 120
while time.time() < end and not ready:
    line = guest.stdout.readline()
    if not line:
        break
    ready = line.strip() == "READY"
check(ready, "the program showed its windows")
time.sleep(3)
want = {"Plain": (300, 200), "Fixed": (320, 240)}
if ready and mode == "sway":
    tree = json.loads(subprocess.run(["swaymsg", "-t", "get_tree"], stdout=subprocess.PIPE, text=True).stdout)
    found = {}

    def walk(node, floating):
        if node.get("name") in want and node.get("type") in ("con", "floating_con"):
            found[node["name"]] = (floating, node["window_rect"]["width"], node["window_rect"]["height"])
        for child in node.get("nodes", []):
            walk(child, floating)
        for child in node.get("floating_nodes", []):
            walk(child, True)
    walk(tree, False)
    for name, (w, h) in want.items():
        got = found.get(name)
        check(got is not None and got[0], "the %s window floats" % name, repr(got))
        check(got is not None and (got[1], got[2]) == (w, h), "the %s window keeps its size %dx%d" % (name, w, h), repr(got))
elif ready and mode == "x11":
    for name, (w, h) in want.items():
        ids = subprocess.run(["xdotool", "search", "--name", "^%s$" % name], stdout=subprocess.PIPE, text=True).stdout.split()
        hints = subprocess.run(["xprop", "-id", ids[0], "WM_NORMAL_HINTS"], stdout=subprocess.PIPE, text=True).stdout if ids else ""
        lo = re.search(r"minimum size: (\d+) by (\d+)", hints)
        hi = re.search(r"maximum size: (\d+) by (\d+)", hints)
        check(lo is not None and hi is not None and lo.groups() == hi.groups(), "the %s window has a fixed size" % name, hints.strip())
guest.terminate()
try:
    guest.wait(10)
except subprocess.TimeoutExpired:
    guest.kill()
print("%s: %d failures" % ("PASS" if failures == 0 else "FAIL", failures))
sys.exit(1 if failures else 0)
