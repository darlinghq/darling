#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
#
# What finder.sh asks of a private KWin, over D-Bus (KWin has no swaymsg or grim):
#
#   finder-kwin.py windows CLASS TITLE   the ids of CLASS's windows with that title (any, if empty), one per line
#   finder-kwin.py geometry ID           the client area: "x y width height"
#   finder-kwin.py focus ID              activates the window
#   finder-kwin.py move ID X Y           moves the window so that its client area starts at X, Y
#   finder-kwin.py screen FILE [ID]      writes the screen, or the window's client area, as a PPM image
#
# KWin has to run with KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1 on the session bus of DBUS_SESSION_BUS_ADDRESS.
import os
import re
import subprocess
import sys
import tempfile
import threading
import time
import unicodedata
import urllib.parse

import dbus

# KWin scripts have no way to print: each line is a D-Bus call, watched with dbus-monitor
SCRIPT = """
function out(text) {
    callDBus("org.darlinghq.test", "/", "org.darlinghq.test", "line", String(text));
}
var windows = workspace.windowList();
for (var i = 0; i < windows.length; i++) {
    var w = windows[i];
    %s
}
out("END");
"""

LIST = """
    var f = w.frameGeometry, c = w.clientGeometry;
    if (w.normalWindow || w.dialog)
        out("WIN " + w.internalId + " " + encodeURIComponent(w.resourceClass) + " " + Math.round(f.x) + " " +
            Math.round(f.y) + " " + Math.round(c.x) + " " + Math.round(c.y) + " " + Math.round(c.width) + " " +
            Math.round(c.height) + " " + encodeURIComponent(w.caption));
"""

bus = dbus.SessionBus()


def kwin_interface(path, name):
    # without introspection: loadScript is overloaded, and the introspected signature is the one of the shorter form
    return dbus.Interface(bus.get_object("org.kde.KWin", path, introspect=False), name)


def run(body):
    monitor = subprocess.Popen(["dbus-monitor", "--session", "interface=org.darlinghq.test"],
                               stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
    # the monitor reports nothing until it is in place
    time.sleep(0.3)
    with tempfile.NamedTemporaryFile("w", suffix=".js", delete=False) as f:
        f.write(SCRIPT % body)
    name = "darling-finder-%d" % os.getpid()
    scripting = kwin_interface("/Scripting", "org.kde.kwin.Scripting")
    number = scripting.loadScript(f.name, name)
    watchdog = threading.Timer(10, monitor.kill)
    watchdog.start()
    lines = []
    try:
        kwin_interface("/Scripting/Script%d" % number, "org.kde.kwin.Script").run()
        for line in monitor.stdout:
            m = re.search(r'string "((?:WIN|END)[^"]*)"', line)
            if m:
                if m.group(1) == "END":
                    break
                lines.append(m.group(1))
    finally:
        watchdog.cancel()
        monitor.kill()
        monitor.wait()
        scripting.unloadScript(name)
        os.unlink(f.name)
    return lines


def windows():
    found = []
    for line in run(LIST):
        fields = line.split(" ")
        found.append({"id": fields[1], "class": urllib.parse.unquote(fields[2]),
                      "frame": [int(v) for v in fields[3:5]], "client": [int(v) for v in fields[5:9]],
                      "title": urllib.parse.unquote(fields[9])})
    return found


def window(ident):
    for w in windows():
        if w["id"] == ident:
            return w
    sys.exit("finder-kwin.py: no window " + ident)


def screen(path, area):
    kwin = kwin_interface("/org/kde/KWin/ScreenShot2", "org.kde.KWin.ScreenShot2")
    reading, writing = os.pipe()
    data = []
    reader = threading.Thread(target=lambda: data.append(os.fdopen(reading, "rb").read()))
    reader.start()
    options = dbus.Dictionary({}, signature="sv")
    pipe = dbus.types.UnixFd(writing)
    os.close(writing)
    if area is None:
        results = kwin.CaptureWorkspace(options, pipe)
    else:
        results = kwin.CaptureArea(dbus.Int32(area[0]), dbus.Int32(area[1]), dbus.UInt32(area[2]), dbus.UInt32(area[3]), options,
                                   pipe)
    del pipe
    reader.join(30)
    width, height, stride = int(results["width"]), int(results["height"]), int(results["stride"])
    pixels = bytearray()
    # the RGBA8888 formats of QImage (16 to 18) are R, G, B, A in memory, the 32-bit ones (4 to 6) B, G, R, A on a
    # little-endian machine
    red = 0 if int(results["format"]) >= 16 else 2
    for y in range(height):
        row = data[0][y * stride:y * stride + width * 4]
        rgb = bytearray(width * 3)
        rgb[0::3], rgb[1::3], rgb[2::3] = row[red::4], row[1::4], row[2 - red::4]
        pixels += rgb
    with open(path, "wb") as f:
        f.write(b"P6\n%d %d\n255\n" % (width, height) + pixels)


def main():
    command, args = sys.argv[1], sys.argv[2:]
    if command == "windows":
        title = unicodedata.normalize("NFC", args[1])
        for w in windows():
            if w["class"] == args[0] and (not title or unicodedata.normalize("NFC", w["title"]) == title):
                print(w["id"])
    elif command == "geometry":
        print(*window(args[0])["client"])
    elif command == "focus":
        run('if (String(w.internalId) == "%s") workspace.activeWindow = w;' % args[0])
    elif command == "move":
        w = window(args[0])
        x = int(args[1]) - (w["client"][0] - w["frame"][0])
        y = int(args[2]) - (w["client"][1] - w["frame"][1])
        run('if (String(w.internalId) == "%s") { var g = w.frameGeometry; '
            "w.frameGeometry = {x: %d, y: %d, width: g.width, height: g.height}; }" % (args[0], x, y))
    elif command == "screen":
        screen(args[0], window(args[1])["client"] if len(args) > 1 else None)
    else:
        sys.exit("finder-kwin.py: unknown command " + command)


if __name__ == "__main__":
    main()
