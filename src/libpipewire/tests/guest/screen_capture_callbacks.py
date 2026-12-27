#!/usr/bin/env python3
# Copyright (C) 2026 Darling contributors
#
# Runs screen_capture_callbacks (see its .c file) against a session started by `session.sh start <dir> native` and a
# stand-in for the ScreenCast portal, which grants every request and gives the session's video test source as the screen.
#
#   screen_capture_callbacks.py <session dir> <guest program> [processes] [streams per process]
#
# DARLING names the launcher (default: darling). Needs pw-dump and python3-gi.
import json
import os
import socket
import subprocess
import sys

from gi.repository import Gio, GLib

PORTAL = """<node><interface name="org.freedesktop.portal.ScreenCast">
<method name="CreateSession"><arg type="a{sv}" direction="in"/><arg type="o" direction="out"/></method>
<method name="SelectSources"><arg type="o" direction="in"/><arg type="a{sv}" direction="in"/><arg type="o" direction="out"/></method>
<method name="Start"><arg type="o" direction="in"/><arg type="s" direction="in"/><arg type="a{sv}" direction="in"/>
<arg type="o" direction="out"/></method>
<method name="OpenPipeWireRemote"><arg type="o" direction="in"/><arg type="a{sv}" direction="in"/><arg type="h" direction="out"/></method>
<property name="AvailableSourceTypes" type="u" access="read"/><property name="AvailableCursorModes" type="u" access="read"/>
<property name="version" type="u" access="read"/></interface></node>"""

directory = os.path.realpath(sys.argv[1])
program = os.path.realpath(sys.argv[2])
processes = int(sys.argv[3]) if len(sys.argv) > 3 else 8
streams = sys.argv[4] if len(sys.argv) > 4 else "60"
address = "unix:path=" + directory + "/bus"
nodes = json.loads(subprocess.check_output(["pw-dump"], env=dict(os.environ, XDG_RUNTIME_DIR=directory)))
screen = next(node["id"] for node in nodes
              if node.get("info", {}).get("props", {}).get("node.name") == "pwt-camera")
loop = GLib.MainLoop()
failed = []


def call(bus, sender, path, interface, method, parameters, invocation):
    options, results = parameters.unpack()[-1], {}
    if method == "OpenPipeWireRemote":
        remote = socket.socket(socket.AF_UNIX)
        remote.connect(directory + "/pipewire-0")
        fds = Gio.UnixFDList()
        invocation.return_value_with_unix_fd_list(GLib.Variant("(h)", (fds.append(remote.fileno()),)), fds)
        return
    base = "/org/freedesktop/portal/desktop/%s/" + sender[1:].replace(".", "_") + "/"
    request = base % "request" + options["handle_token"]
    if method == "CreateSession":
        results["session_handle"] = GLib.Variant("s", base % "session" + options["session_handle_token"])
    elif method == "Start":
        results["streams"] = GLib.Variant("a(ua{sv})", [(screen, {"source_type": GLib.Variant("u", 1)})])
    invocation.return_value(GLib.Variant("(o)", (request,)))
    bus.emit_signal(sender, request, "org.freedesktop.portal.Request", "Response", GLib.Variant("(ua{sv})", (0, results)))


def start(*_):
    guest = ["timeout", "-s", "KILL", "20", os.environ.get("DARLING", "darling"), "shell", "env", "XDG_RUNTIME_DIR=" + directory,
             "DBUS_SESSION_BUS_ADDRESS=" + address, "/Volumes/SystemRoot" + program, streams]
    child = Gio.Subprocess.new(guest, Gio.SubprocessFlags.NONE)
    child.wait_async(None, ended)


def ended(child, result):
    child.wait_finish(result)
    # get_status() is the wait status: 0 only for an exit with 0
    failed.append(child.get_status() != 0)
    if len(failed) < processes:
        start()
    else:
        loop.quit()


connection = Gio.DBusConnection.new_for_address_sync(
    address, Gio.DBusConnectionFlags.AUTHENTICATION_CLIENT | Gio.DBusConnectionFlags.MESSAGE_BUS_CONNECTION, None, None)
connection.register_object("/org/freedesktop/portal/desktop", Gio.DBusNodeInfo.new_for_xml(PORTAL).interfaces[0], call,
                           lambda bus, sender, path, interface, name: GLib.Variant(
                               "u", {"AvailableSourceTypes": 1, "AvailableCursorModes": 1, "version": 5}[name]), None)
Gio.bus_own_name_on_connection(connection, "org.freedesktop.portal.Desktop", Gio.BusNameOwnerFlags.DO_NOT_QUEUE, start,
                               lambda *_: sys.exit("FAIL: the session has a portal already"))
loop.run()
print("%s: %d of %d processes failed" % ("FAIL" if any(failed) else "PASS", sum(failed), processes))
sys.exit(any(failed))
