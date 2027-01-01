#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Runs an alert fixture in the guest, looks at the alert on the screen and answers it.

  check_alert.py MODE APPDIR APP (stdout|FILE) [MODEL]

MODE is x11 (the X server in $DISPLAY with a window manager and xdotool) or wayland ($WAYLAND_DISPLAY, $XDG_RUNTIME_DIR and $KEYS_INJECTOR, or wtype, as for
tests/m68k-classic/sf1/drive.py). APPDIR holds the fixture APP (alert1 for the 68k one, alert.pef for the PowerPC one, with its resource file beside it),
which shows StopAlert(128) of alert1.r: a 300 by 120 alert with a default button OK (70 by 20 at 226,86 of its content) and a static text at
(20,14,280,74). Once the alert is up (the default button's outline is on the screen) the pixels are checked: the window is white, the static text has
dark pixels in its rectangle, the button has its outline (3 pixels, black) and its label (dark pixels inside); then Return is pressed, which hits
the default item, and the item the application reports (the word it writes to its standard output, or the 'ALR1.result' file) must be 1.
The alert is looked for at scale 1 and at scale 2, for an application on the classic screen (a 512x342 screen shown at twice its size,
tests/m68k-classic/cscreen1), where every pixel of the alert is 2 by 2 pixels of the host.
Prints PASS or FAIL lines; exits 0 or 1. The screenshot is kept as APPDIR/alert.png."""
import json
import os
import subprocess
import sys
import time

from PIL import Image

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "sf1"))
import drive  # noqa: E402  the user of the dialogs, shared with the Standard File fixtures

BUTTON = (226, 86, 296, 106)       # left, top, right, bottom in the alert's content
TEXT = (20, 14, 280, 74)
CONTENT = (300, 120)
RING = 4                           # the default button's outline: 3 pixels wide, its outer edge 4 pixels outside the button
CORNER = 8                         # the radius of its round corners: half the height of the frame (28) and 2, halved
SCALES = (1, 2)                    # host pixels per pixel of the alert: 1 for a window of the window system, 2 on the classic screen


def screenshot(mode, path):
    cmd = ["import", "-window", "root", path] if mode == "x11" else ["grim", path]
    subprocess.run(cmd, check=True, timeout=60, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return Image.open(path).convert("RGB")


def dark(p):
    return p[0] < 110 and p[1] < 110 and p[2] < 110


def white(p):
    return p[0] > 235 and p[1] > 235 and p[2] > 235


def ring_at(px, x0, y0, scale):
    """Fraction of the straight sides of the default button's outline that is dark; x0, y0 is the top left of the rectangle around it"""
    w = (BUTTON[2] - BUTTON[0] + 2 * RING) * scale
    h = (BUTTON[3] - BUTTON[1] + 2 * RING) * scale
    n = d = 0
    for t in range(3 * scale):
        for x in range(x0 + CORNER * scale, x0 + w - CORNER * scale):
            for y in (y0 + t, y0 + h - 1 - t):
                n += 1
                d += dark(px[x, y])
        for y in range(y0 + CORNER * scale, y0 + h - CORNER * scale):
            for x in (x0 + t, x0 + w - 1 - t):
                n += 1
                d += dark(px[x, y])
    return d / n


def find_alert(img):
    """The screen position of the alert's content (its top left corner) and the scale, found by the outline of the default button, or
    None"""
    px = img.load()
    for scale in SCALES:
        w = (BUTTON[2] - BUTTON[0] + 2 * RING) * scale
        h = (BUTTON[3] - BUTTON[1] + 2 * RING) * scale
        for y in range(2 * scale, img.height - h - 2 * scale):
            for x in range(2 * scale, img.width - w):
                xm, ym = x + w // 2, y + h // 2
                corners = ((x, y), (x + w - 1, y), (x, y + h - 1), (x + w - 1, y + h - 1))
                sides = ((x, ym), (xm, y), (xm, y + h - 1), (x + w - 1, ym))
                if all(dark(px[p]) for p in sides) and all(white(px[p]) for p in corners):
                    # the outline is a ring of dark pixels with the window's white outside it (not on the right: the button is at the
                    # window's edge), so that a dark desktop is not taken for one. These few pixels are looked at first: counting the
                    # whole ring at every place of a dark desktop takes minutes.
                    near = ((x - 2 * scale, ym), (xm, y - 2 * scale), (xm, y + h + 2 * scale - 1), (x + 3 * scale, ym), (xm, y + 3 * scale))
                    if all(white(px[p]) for p in near) and ring_at(px, x, y, scale) > 0.97:
                        return x + (RING - BUTTON[0]) * scale, y + (RING - BUTTON[1]) * scale, scale
    return None


def check_pixels(img, origin):
    """The counts are of the alert's own pixels: at scale 2 the top left host pixel of each"""
    px = img.load()
    ox, oy, scale = origin
    failures = []

    def count(rect, test):
        return sum(1 for y in range(rect[1], rect[3]) for x in range(rect[0], rect[2]) if test(px[ox + x * scale, oy + y * scale]))

    area = CONTENT[0] * CONTENT[1]
    whites = count((0, 0) + CONTENT, white)
    if whites < 0.6 * area:
        failures.append("the alert's window is not white: %d%% of its pixels are" % (100 * whites // area))
    inside = (TEXT[2] - TEXT[0]) * (TEXT[3] - TEXT[1])
    text_dark = count(TEXT, dark)
    if not 80 <= text_dark <= 0.4 * inside:
        failures.append("the static text has %d dark pixels in its rectangle (a line or two of text has about 300 to 1500)" % text_dark)
    label_dark = count((BUTTON[0] + 4, BUTTON[1] + 4, BUTTON[2] - 4, BUTTON[3] - 4), dark)
    if label_dark < 20:
        failures.append("the button's label has %d dark pixels inside the button" % label_dark)
    return failures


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


def press_return(mode, user):
    """Return to the application: xdotool on X11; on Wayland the injector of drive.py if $KEYS_INJECTOR names one, else wtype (virtual keyboard)
    after the window is focused"""
    if mode == "wayland" and not os.environ.get("KEYS_INJECTOR"):
        focus_window()
        subprocess.run(["wtype", "-s", "200", "-P", "Return", "-s", "300", "-p", "Return"], check=True, timeout=30)
    else:
        user.key("Return")


def main():
    mode, appdir, app, how = sys.argv[1], os.path.abspath(sys.argv[2]), sys.argv[3], sys.argv[4]
    model = sys.argv[5] if len(sys.argv) > 5 else None
    darling = os.environ.get("DARLING", "darling")
    os.environ.setdefault("KEYS_INJECTOR", "")  # the Return key is pressed by press_return() when there is none
    env, user = drive.environment(mode)
    if model:
        env.append("DARLING_M68K_MODEL=" + model)
    result = os.path.join(appdir, "ALR1.result")
    if os.path.exists(result):
        os.unlink(result)
    out = os.path.join(appdir, "stdout.bin")
    guest = subprocess.Popen(["timeout", "-s", "KILL", "300", darling, "shell", "env"] + env + [drive.LAUNCH, "/Volumes/SystemRoot" + os.path.join(appdir, app)],
                             stdin=subprocess.DEVNULL, stdout=open(out, "wb"), stderr=subprocess.STDOUT, cwd=appdir)
    shot = os.path.join(appdir, "alert.png")
    failures = []
    try:
        origin, end = None, time.time() + 120
        while time.time() < end and guest.poll() is None:
            time.sleep(1.5)
            origin = find_alert(screenshot(mode, shot))
            if origin is not None:
                break
        if origin is None:
            failures.append("the alert is never shown with its default button outlined (screenshot %s)" % shot)
            img = None
        else:
            time.sleep(2)  # let the drawing finish
            img = screenshot(mode, shot)
            failures += check_pixels(img, origin)
            press_return(mode, user)
        try:
            guest.wait(timeout=60)
        except subprocess.TimeoutExpired:
            failures.append("the application does not end after Return: the default button did not take the key")
            guest.kill()
            guest.wait()
    finally:
        subprocess.run([darling, "shutdown"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=60)
    item = None
    if how == "stdout":
        data = open(out, "rb").read()
        item = int.from_bytes(data[-2:], "big") if len(data) >= 4 else None
    elif os.path.exists(result):
        data = open(result, "rb").read()
        item = int.from_bytes(data[4:6], "big") if len(data) >= 6 else None
    if origin is not None and item != 1:
        failures.append("the application got item %r, not 1 (OK)" % item)
    if origin is not None and guest.returncode != 0:
        failures.append("the application exited with status %d" % guest.returncode)
    for f in failures:
        print("FAIL: " + f)
    print("%s: alert on %s (%s)" % ("FAIL" if failures else "PASS", mode, app))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
