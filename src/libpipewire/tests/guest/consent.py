#!/usr/bin/env python3
# Copyright (C) 2026 Darling Developers
#
# Accepts the KDE portal's screen-sharing dialog in the private session started
# by session.sh. A fake key often cannot focus that dialog, so the buttons are
# activated through AT-SPI instead.
#   consent.py <session dir> [seconds]
import os
import sys
import time

import gi

gi.require_version("Atspi", "2.0")
from gi.repository import Atspi

session_dir = os.path.realpath(sys.argv[1])
deadline = time.time() + (float(sys.argv[2]) if len(sys.argv) > 2 else 60)
os.environ["AT_SPI_BUS_ADDRESS"] = "unix:path=" + session_dir + "/at-spi/bus"


def find_buttons(obj, name, found, depth=0):
    if depth > 25:
        return
    try:
        if obj.get_role_name() == "button" and obj.get_name() == name:
            found.append(obj)
        count = obj.get_child_count()
    except Exception:
        return
    for i in range(min(count, 200)):
        try:
            child = obj.get_child_at_index(i)
        except Exception:
            continue
        if child:
            find_buttons(child, name, found, depth + 1)


Atspi.init()
# "New Virtual Output" would create an empty extra screen; the test pattern is
# on the existing virtual output, so prefer that one.
while time.time() < deadline:
    desktop = Atspi.get_desktop(0)
    apps = []
    for i in range(desktop.get_child_count()):
        app = desktop.get_child_at_index(i)
        try:
            if "portal" in app.get_name().lower():
                apps.append(app)
        except Exception:
            continue
    found = []
    for name in ("Virtual-0", "New Virtual Output"):
        for app in apps:
            find_buttons(app, name, found)
        if found:
            break
    if found:
        action = found[0].get_action_iface()
        if action and action.do_action(0):
            print("accepted", found[0].get_name(), flush=True)
            time.sleep(1)
    else:
        time.sleep(0.25)
