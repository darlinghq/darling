#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Prints "X Y WIDTH HEIGHT", the place on the host's screen of the window with the given title: usage windowrect.py x11|wayland TITLE.
X11 asks xdotool (the X server of $DISPLAY), Wayland asks the sway of $SWAYSOCK. Exits 1 and prints nothing when there is no such window."""
import json
import subprocess
import sys


def x11(title):
    ids = subprocess.run(["xdotool", "search", "--onlyvisible", "--name", "^%s$" % title], capture_output=True, text=True, timeout=30).stdout.split()
    if not ids:
        return None
    geo = subprocess.run(["xdotool", "getwindowgeometry", "--shell", ids[-1]], capture_output=True, text=True, timeout=30).stdout
    v = dict(line.split("=") for line in geo.split())
    return int(v["X"]), int(v["Y"]), int(v["WIDTH"]), int(v["HEIGHT"])


def wayland(title):
    tree = json.loads(subprocess.run(["swaymsg", "-t", "get_tree"], capture_output=True, text=True, timeout=30).stdout)
    found = []

    def walk(node):
        if node.get("name") == title and node.get("rect", {}).get("width", 0) > 0:
            found.append(node["rect"])
        for child in node.get("nodes", []) + node.get("floating_nodes", []):
            walk(child)
    walk(tree)
    r = found[-1] if found else None
    return (r["x"], r["y"], r["width"], r["height"]) if r else None


rect = (x11 if sys.argv[1] == "x11" else wayland)(sys.argv[2])
if rect is None:
    sys.exit(1)
print("%d %d %d %d" % rect)
