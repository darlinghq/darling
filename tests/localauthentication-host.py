#!/usr/bin/env python3
# Copyright (C) 2027 Lubos Dolezel
#
# LocalAuthentication with stand-ins for the host's fprintd and polkit on a private bus.
#
# usage: python3 tests/localauthentication-host.py [--quick] GUEST WINDOW
#
# GUEST and WINDOW are built from tests/src/localauthentication_host.m and localauthentication_window.m. Needs an
# installed Darling with the GUI component, an X11 or Wayland display, dbus-daemon, and python3 with dbus-python and
# PyGObject; on X11 with python-xlib too one button is clicked with the pointer. The prefixes are temporary ones, since
# launchd's jobs get the address of the system bus when a prefix starts. --quick leaves out the two cases that wait
# minutes for a limit. Exits with 77 (skipped) when something that it needs is missing.
#
# The names of the fingers are made up, and the calls are only counted in memory.

import argparse
from collections import Counter, deque
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time

try:
    import dbus
    from dbus.mainloop.glib import DBusGMainLoop
    import dbus.service
    from gi.repository import GLib
except ImportError:
    print("skipped: dbus-python and PyGObject are needed for the stand-ins")
    sys.exit(77)

FPRINT = "net.reactivated.Fprint"
MANAGER = FPRINT + ".Manager"
MANAGER_PATH = "/net/reactivated/Fprint/Manager"
DEVICE = FPRINT + ".Device"
DEVICE_PATH = "/net/reactivated/Fprint/Device/0"
POLKIT = "org.freedesktop.PolicyKit1"
AUTHORITY = POLKIT + ".Authority"
AUTHORITY_PATH = "/org/freedesktop/PolicyKit1/Authority"
ACTION = "org.darlinghq.darling.authenticate-user"
AGENT = "org.darlinghq.darling.local-authentication"
# Longer than the 250 ms that suffice for a service that runs
SLOW_MS = 700


def error(name):
    return dbus.exceptions.DBusException("Test service response", name=name)


class FingerprintManager(dbus.service.Object):
    def __init__(self, owner, device):
        super().__init__(owner, MANAGER_PATH)
        self.device = device
        self.mode = "ready"
        self.calls = Counter()

    @dbus.service.method(MANAGER, in_signature="", out_signature="o",
                         async_callbacks=("success", "failure"))
    def GetDefaultDevice(self, success, failure):
        self.calls["GetDefaultDevice"] += 1
        if self.mode == "missing":
            failure(error(FPRINT + ".Error.NoSuchDevice"))
        elif self.mode == "slow":
            GLib.timeout_add(SLOW_MS, lambda: (success(DEVICE_PATH), False)[1])
        elif self.mode != "silent":
            success(DEVICE_PATH)


class FingerprintDevice(dbus.service.Object):
    def __init__(self, owner):
        super().__init__(owner, DEVICE_PATH)
        self.calls = Counter()
        self.fingers = ["left-index-finger", "right-index-finger"]
        self.list_error = None
        self.claim_errors = deque()
        self.scripts = deque()
        self.slow = False
        self.name = "Test reader"
        self.sender = None
        self.generation = 0

    @dbus.service.method(DEVICE, in_signature="s", out_signature="as")
    def ListEnrolledFingers(self, username):
        assert username == ""
        self.calls["ListEnrolledFingers"] += 1
        if self.list_error:
            raise error(self.list_error)
        return self.fingers

    @dbus.service.method("org.freedesktop.DBus.Properties", in_signature="ss", out_signature="v")
    def Get(self, interface, name):
        assert interface == DEVICE and name == "name"
        return self.name

    def answer(self, success):
        if self.slow:
            GLib.timeout_add(SLOW_MS, lambda: (success(), False)[1])
        else:
            success()

    @dbus.service.method(DEVICE, in_signature="s", sender_keyword="sender", async_callbacks=("success", "failure"))
    def Claim(self, username, sender, success, failure):
        assert username == ""
        self.calls["Claim"] += 1
        if self.claim_errors or self.sender:
            failure(error(self.claim_errors.popleft() if self.claim_errors else FPRINT + ".Error.AlreadyInUse"))
            return
        self.sender = sender
        self.answer(success)

    @dbus.service.method(DEVICE, in_signature="s", sender_keyword="sender", async_callbacks=("success", "failure"))
    def VerifyStart(self, finger, sender, success, failure):
        assert sender == self.sender and finger == "any"
        self.calls["VerifyStart"] += 1
        self.generation += 1
        generation = self.generation
        self.answer(success)
        for delay, status, done in self.scripts.popleft() if self.scripts else ():
            def emit(status=status, done=done):
                if generation == self.generation:
                    self.VerifyStatus(status, done)
                return False
            GLib.timeout_add(delay + (SLOW_MS if self.slow else 0), emit)

    @dbus.service.signal(DEVICE, signature="sb")
    def VerifyStatus(self, status, done):
        pass

    @dbus.service.method(DEVICE, sender_keyword="sender", async_callbacks=("success", "failure"))
    def VerifyStop(self, sender, success, failure):
        assert sender == self.sender
        self.calls["VerifyStop"] += 1
        self.generation += 1
        self.answer(success)

    @dbus.service.method(DEVICE, sender_keyword="sender")
    def Release(self, sender):
        assert sender == self.sender
        self.calls["Release"] += 1
        self.sender = None


class PasswordAuthority(dbus.service.Object):
    def __init__(self, owner):
        super().__init__(owner, AUTHORITY_PATH)
        self.mode = "allow"
        self.calls = Counter()
        self.pending = {}

    @dbus.service.method(AUTHORITY, in_signature="(sa{sv})sa{ss}us",
                         out_signature="(bba{ss})", sender_keyword="sender",
                         async_callbacks=("success", "failure"))
    def CheckAuthorization(self, subject, action, details, flags, cancellation, sender, success, failure):
        assert subject[0] == "system-bus-name" and subject[1] == {"name": sender}
        assert action == ACTION and not details
        assert flags in (0, 1)
        self.calls["CheckInteractive" if flags else "Check"] += 1
        if self.mode == "missing":
            failure(error(POLKIT + ".Error.Failed"))
            return
        if flags == 0:
            assert not cancellation
            if self.mode != "silent":
                success((self.mode == "implicit", self.mode != "implicit", {}))
            return

        assert cancellation and cancellation not in self.pending
        if self.mode == "no-agent":
            # What polkit 126 answers when nobody can show its dialog
            success((False, True, {}))
        elif self.mode in ("wait", "slow"):
            self.pending[cancellation] = (sender, success, failure)
            if self.mode == "slow":
                def complete():
                    pending = self.pending.pop(cancellation, None)
                    if pending:
                        pending[1]((True, False, {}))
                    return False
                GLib.timeout_add(1500, complete)
        elif self.mode == "dismiss":
            success((False, False, {"polkit.dismissed": "true"}))
        else:
            success((self.mode == "allow", False, {}))

    @dbus.service.method(AUTHORITY, in_signature="s", sender_keyword="sender")
    def CancelCheckAuthorization(self, cancellation, sender):
        self.calls["Cancel"] += 1
        original, _, failure = self.pending.pop(cancellation)
        assert original == sender
        failure(error(POLKIT + ".Error.Cancelled"))


class Pointer:
    """Clicks in windows on X11, if python-xlib is there."""
    def __init__(self):
        self.connection = None
        if os.environ.get("DARLING_APPKIT_BACKEND") == "wayland" or not os.environ.get("DISPLAY"):
            return
        try:
            from Xlib import X, display
            from Xlib.ext import xtest
        except ImportError:
            return
        self.x = X
        self.xtest = xtest
        self.connection = display.Display()
        self.root = self.connection.screen().root

    def find(self, title):
        from Xlib.error import BadWindow
        children = list(self.root.query_tree().children)
        while children:
            window = children.pop()
            try:
                if window.get_wm_name() == title and window.get_attributes().map_state == self.x.IsViewable:
                    return window
                children.extend(window.query_tree().children)
            except BadWindow:
                continue
        return None

    def click(self, title, x, y):
        window = self.find(title)
        assert window, "no window " + title
        point = self.root.translate_coords(window, x, y)
        for event, arguments in ((self.x.MotionNotify, {"x": point.x, "y": point.y}),
                                 (self.x.ButtonPress, {"detail": 1}), (self.x.ButtonRelease, {"detail": 1})):
            self.xtest.fake_input(self.connection, event, **arguments)
            self.connection.sync()
            time.sleep(0.12)

    def close(self):
        if self.connection:
            self.connection.close()


class Suite:
    def __init__(self, work, binary, window, quick):
        self.work = work
        self.binary = "/Volumes/SystemRoot" + str(binary.resolve())
        self.title = "Authenticate for " + binary.name
        self.window = "/Volumes/SystemRoot" + str(window.resolve())
        self.quick = quick
        self.address = "unix:path=" + str(work / "bus")
        self.children = []
        self.prefixes = set()
        self.bus = None
        self.mock_connections = []
        self.context = GLib.MainContext.default()
        self.pointer = Pointer()

    def wait(self, predicate, timeout=15):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            while self.context.pending():
                self.context.iteration(False)
            if predicate():
                return
            time.sleep(0.015)
        raise AssertionError("timed out")

    def start_bus(self):
        conf = self.work / "bus.conf"
        conf.write_text(f"""<busconfig>
  <type>system</type><listen>{self.address}</listen><auth>EXTERNAL</auth>
  <servicedir>{self.work}</servicedir>
  <policy context="default">
    <allow send_destination="*"/><allow receive_sender="*"/><allow own="*"/>
  </policy>
</busconfig>""")
        self.bus = subprocess.Popen(["dbus-daemon", f"--config-file={conf}", "--nofork", "--nopidfile",
                                     "--print-address=1"], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE)
        self.wait((self.work / "bus").exists)
        address = self.bus.stdout.readline().decode().strip()
        assert ",guid=" in address, address
        # What an address may look like: a list, of which only the local socket is for the agent, with its guid
        self.guest_address = f"tcp:host=127.0.0.1,port=1;{address}"
        connection = dbus.bus.BusConnection(self.address)
        self.password_bus = connection
        self.mock_connections.append(connection)
        self.password = PasswordAuthority(dbus.service.BusName(POLKIT, bus=connection))

    def start_reader(self):
        self.reader_bus = dbus.bus.BusConnection(self.address)
        self.mock_connections.append(self.reader_bus)
        owner = dbus.service.BusName(FPRINT, bus=self.reader_bus)
        device = FingerprintDevice(owner)
        self.device = device
        self.manager = FingerprintManager(owner, device)
        self.reader_bus.add_signal_receiver(
            lambda unique, old, new: self.drop_claim(device, unique, new),
            signal_name="NameOwnerChanged", dbus_interface="org.freedesktop.DBus",
            bus_name="org.freedesktop.DBus")

    @staticmethod
    def drop_claim(device, unique, new):
        if unique == device.sender and not new:
            device.sender = None
            device.generation += 1
            device.calls["OwnerGone"] += 1

    def launch(self, argv, prefix="suite"):
        self.prefixes.add(prefix)
        env = dict(os.environ, DPREFIX=str(self.work / prefix),
                   HOME=str(self.work / "home"),
                   DBUS_SYSTEM_BUS_ADDRESS="unix:path=" + str(self.work / "absent") if prefix == "no-bus" else
                   self.guest_address)
        child = subprocess.Popen(["darling", "shell", *argv], env=env, stdin=subprocess.DEVNULL,
                                 stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.children.append(child)
        return child

    def guest(self, mode, policy=1, prefix="suite"):
        return self.launch([self.binary, mode, str(policy)], prefix)

    def output(self, child, timeout=15, allow_killed=False):
        self.wait(lambda: child.poll() is not None, timeout)
        out, err = child.communicate(timeout=5)
        assert child.returncode == 0 or allow_killed, (child.returncode, out, err)
        return out.decode()

    def probes(self, policy, prefix="suite"):
        """(code, biometryType, milliseconds, domain state) of two calls of one program"""
        output = self.output(self.guest("probe", policy, prefix), 40)
        results = re.findall(r"^PROBE (-?\d+) (\d+) (\d+) (.+)$", output, re.MULTILINE)
        assert len(results) == 2, output
        results = [(int(code), int(reader), int(ms), domain) for code, reader, ms, domain in results]
        print(f"  policy {policy}: {results[0][0]} after {results[0][2]} ms, {results[1][0]} after {results[1][2]} ms")
        # The bound of the framework, with some time for a busy host
        assert max(result[2] for result in results) < 3600, output
        return results

    def probe(self, policy, code, reader=None, prefix="suite"):
        first, second = self.probes(policy, prefix)
        assert first[:2] + first[3:] == second[:2] + second[3:], (first, second)
        assert first[0] == code, first
        if reader is not None:
            assert first[1] == reader, first
        return first[3]

    def agent(self, prefix="suite"):
        # launchctl in "darling shell" lists the jobs of another launchd than the user's.
        processes = self.output(self.launch(["/bin/ps", "axo", "pid,command"], prefix))
        found = re.search(r"^ *(\d+) /usr/libexec/darling-authentication-agent", processes, re.MULTILINE)
        return found and found.group(1)

    def shown(self):
        """What the agent's windows show, as (kind, text)."""
        pid = self.agent()
        if not pid:
            return []
        return [tuple(line.split(" ", 1)) for line in self.output(self.launch([self.window, pid])).splitlines()]

    def wait_shown(self, *expected, timeout=20):
        """Waits until the window shows exactly these buttons and this status."""
        status, *buttons = expected
        expected = [("WINDOW", self.title), ("TEXT", "Confirm the local authentication test."), ("TEXT", status)]
        expected += [("BUTTON", title) for title in buttons]
        deadline = time.monotonic() + timeout
        while sorted(shown := self.shown()) != sorted(expected):
            assert time.monotonic() < deadline, (shown, expected)

    def press(self, title):
        self.output(self.launch([self.window, self.agent(), title]))

    def replies(self, child, *codes, timeout=15):
        output = self.output(child, timeout)
        replies = [int(code) for code in re.findall(r"^REPLY (-?\d+)$", output, re.MULTILINE)]
        assert replies == list(codes), output

    def finger(self, mode, expected, *scripts, policy=1):
        stops = self.device.calls["VerifyStop"]
        releases = self.device.calls["Release"]
        self.device.scripts.extend(scripts)
        self.replies(self.guest(mode, policy), *expected)
        assert self.device.calls["VerifyStop"] > stops
        assert self.device.calls["Release"] > releases
        assert not self.device.scripts

    def check_starting(self, match):
        """fprintd is started on demand: one that is starting does not count as missing."""
        service = self.work / (FPRINT + ".service")
        delay = self.work / "delay"
        delay.write_text("1")
        service.write_text(f"[D-BUS Service]\nName={FPRINT}\n"
                           f"Exec={sys.executable} {Path(__file__).resolve()} --late-reader {self.address} {delay}\n")
        call = lambda method, signature, *arguments: self.password_bus.call_blocking(
            "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", method, signature, arguments)

        def end():
            os.kill(call("GetConnectionUnixProcessID", "s", FPRINT), 9)
            self.wait(lambda: not call("NameHasOwner", "s", FPRINT))

        self.probe(1, 0, 1)
        end()
        # Longer than the framework waits
        delay.write_text("6")
        first, second = self.probes(1)
        assert first[0] == second[0] == -6 and second[2] < 1000
        self.wait(lambda: call("NameHasOwner", "s", FPRINT))
        self.probe(1, 0, 1)
        end()
        self.replies(self.guest("eval"), 0, timeout=30)
        end()
        service.unlink()

    def run(self):
        match = [(150, "verify-match", True)]
        no_match = [(150, "verify-no-match", True)]
        waiting = "Use the fingerprint reader to continue."
        failed = "Fingerprint did not match. Try again."
        self.start_bus()

        print("Services that are starting")
        self.check_starting(match)
        self.start_reader()

        print("Enrollment, availability and domain state")
        self.manager.mode = "missing"
        assert self.probe(1, -6, 0) == "-"
        assert self.probe(2, 0, 0) == "-"
        self.manager.mode = "ready"
        self.device.fingers = []
        self.device.list_error = FPRINT + ".Error.NoEnrolledPrints"
        assert self.probe(1, -7, 1) == "-"
        self.device.list_error = None
        self.probe(1, -7, 1)
        self.device.list_error = FPRINT + ".Error.PermissionDenied"
        self.probe(1, -6, 0)
        self.device.list_error = None
        self.device.fingers = ["left-index-finger", "right-index-finger"]
        state = self.probe(1, 0, 1)
        assert re.fullmatch("[0-9a-f]{64}", state)
        assert self.probe(2, 0, 1) == state
        self.device.fingers.reverse()
        assert self.probe(1, 0, 1) == state
        # Programs store the state: it is the same after a restart of the agent.
        pid = self.agent()
        self.output(self.launch(["/bin/kill", "-KILL", pid]))
        self.wait(lambda: self.agent() != pid)
        assert self.probe(1, 0, 1) == state
        self.device.name = "Another reader"
        assert self.probe(1, 0, 1) not in ("-", state)
        self.device.name = "Test reader"
        self.device.fingers.pop()
        assert self.probe(1, 0, 1) not in ("-", state)
        self.probe(3, -11, 0)
        self.probe(4, -6, 0)
        self.replies(self.guest("eval", 3), -11)
        self.replies(self.guest("eval", 4), -6)
        self.replies(self.guest("noninteractive"), -1004)
        self.replies(self.guest("invalid"), -10)

        print("Fingerprint statuses, restart, retries, lockout and reuse")
        self.device.claim_errors.append(FPRINT + ".Error.AlreadyInUse")
        self.finger("release", (0,), match)
        self.device.claim_errors.append(FPRINT + ".Error.PermissionDenied")
        self.replies(self.guest("eval"), -6)
        self.finger("repeat", (0, 0), match, match)
        self.finger("reuse", (0, 0), match, match)
        self.finger("concurrent", (0, 0), match, match)
        retries = [(100, "verify-retry-scan", False), (170, "verify-swipe-too-short", False),
                   (250, "verify-finger-not-centered", False), (350, "verify-remove-and-retry", True)]
        self.finger("eval", (0,), retries, match)
        self.finger("eval", (-1,), [(100, "verify-unknown-error", True)])
        self.finger("eval", (-1,), [(100, "verify-unexpected-status", False)])
        self.finger("eval", (-4,), [(100, "verify-disconnected", True)])
        self.device.slow = True
        self.manager.mode = "slow"
        self.finger("eval", (0,), no_match, match)
        self.device.slow = False
        self.manager.mode = "ready"
        self.finger("eval", (-8,), *([no_match] * 5))
        self.probe(1, -8, 1)
        self.replies(self.guest("eval", 2), 0)
        self.probe(1, 0, 1)

        print("Password authorization outcomes and cancellation")
        self.manager.mode = "missing"
        for mode, code in (("allow", 0), ("deny", -1), ("dismiss", -2), ("missing", -5),
                           ("no-agent", -5), ("implicit", -5), ("slow", 0), ("silent", -5)):
            self.password.mode = mode
            self.replies(self.guest("eval", 2), code, timeout=30)
        self.password.mode = "wait"
        self.replies(self.guest("invalidate", 2), -9)
        self.wait(lambda: self.password.calls["Cancel"] == 1)
        child = self.guest("eval", 2)
        self.wait_shown("Complete authentication in the system password dialog.", "Cancel")
        self.press("Cancel")
        self.replies(child, -2)
        self.wait(lambda: self.password.calls["Cancel"] == 2)

        print("Window contents, cancellation, fallback, FIFO and dead peers")
        self.manager.mode = "ready"
        child = self.guest("titled")
        self.wait_shown(waiting, "Test cancel")
        self.device.VerifyStatus("verify-no-match", True)
        self.wait_shown(failed, "Test cancel", "Test fallback")
        self.press("Test fallback")
        self.replies(child, -3)
        child = self.guest("hidden")
        self.wait_shown(waiting, "Cancel")
        self.device.VerifyStatus("verify-no-match", True)
        self.wait_shown(failed, "Cancel")
        self.press("Cancel")
        self.replies(child, -2)
        self.password.mode = "allow"
        child = self.guest("eval", 2)
        self.wait_shown(waiting, "Cancel", "Use Password")
        self.press("Use Password")
        self.replies(child, 0)
        # Without polkit there is no password to offer.
        self.password.mode = "missing"
        child = self.guest("eval", 2)
        self.wait_shown(waiting, "Cancel")
        if self.pointer.connection:
            self.pointer.click(self.title, 365, 196)
        else:
            self.press("Cancel")
        self.replies(child, -2)
        self.password.mode = "allow"
        self.replies(self.guest("invalidate"), -9)
        # The program need not wait until the host has let go of the reader.
        self.device.slow = True
        child = self.guest("eval")
        self.wait_shown(waiting, "Cancel")
        releases = self.device.calls["Release"]
        self.press("Cancel")
        self.replies(child, -2)
        self.device.slow = False
        self.wait(lambda: self.device.calls["Release"] == releases + 1)

        started = self.device.calls["VerifyStart"]
        released = self.device.calls["Release"]
        first = self.guest("eval")
        self.wait(lambda: self.device.calls["VerifyStart"] == started + 1)
        self.device.scripts.append(match)
        second = self.guest("eval")
        self.wait(lambda: b"PID" in second.stdout.peek(1))
        self.wait_shown(waiting, "Cancel")  # one window
        assert self.device.calls["VerifyStart"] == started + 1
        # An availability check is answered while a prompt waits.
        self.probe(1, 0, 1)
        self.press("Cancel")
        self.replies(first, -2)
        self.replies(second, 0)
        assert self.device.calls["Release"] == released + 2

        started = self.device.calls["VerifyStart"]
        released = self.device.calls["Release"]
        child = self.guest("eval")
        self.wait(lambda: self.device.calls["VerifyStart"] == started + 1)
        pid = child.stdout.readline().decode().split()[1]
        self.output(self.launch(["/bin/kill", "-KILL", pid]))
        self.output(child, allow_killed=True)
        self.wait(lambda: self.device.calls["Release"] == released + 1)
        assert not self.shown()

        started = self.device.calls["VerifyStart"]
        child = self.guest("eval")
        self.wait(lambda: self.device.calls["VerifyStart"] == started + 1)
        gone = self.device.calls["OwnerGone"]
        self.output(self.launch(["/bin/kill", "-KILL", self.agent()]))
        self.replies(child, -4)
        self.wait(lambda: self.device.calls["OwnerGone"] == gone + 1)
        self.finger("eval", (0,), match)

        if not self.quick:
            child = self.guest("eval")
            releases = self.device.calls["Release"]
            self.replies(child, -4, timeout=75)
            self.wait(lambda: self.device.calls["Release"] == releases + 1)

        print("Reader and service changes, slow calls and missing bus")
        self.reader_bus.close()
        self.start_reader()
        self.manager.mode = "slow"
        self.probe(1, 0, 1)
        self.manager.mode = "ready"
        child = self.guest("eval")
        self.wait(lambda: self.device.calls["VerifyStart"] == 1)
        self.manager.mode = "missing"
        self.replies(child, -4)
        self.manager.mode = "ready"
        child = self.guest("eval")
        self.wait(lambda: self.device.calls["VerifyStart"] == 2)
        self.reader_bus.close()
        self.replies(child, -4)
        self.start_reader()
        self.finger("eval", (0,), match)
        self.manager.mode = "silent"
        first, second = self.probes(1)
        assert first[0] == second[0] == -6 and second[2] < 1000
        # A fingerprint service that hangs leaves the password.
        self.probe(2, 0)
        self.manager.mode = "ready"
        self.probe(1, 0, 1)

        self.reader_bus.close()
        self.password_bus.close()
        self.probe(1, -6, 0)
        self.probe(2, -5, 0)
        self.replies(self.guest("eval", 2), -5)
        self.probe(1, -6, 0, prefix="no-bus")
        self.replies(self.guest("eval", 2, prefix="no-bus"), -5)
        job = f"/System/Library/LaunchAgents/{AGENT}.plist"
        self.output(self.launch(["/bin/launchctl", "unload", "-S", "Aqua", job], prefix="no-bus"))
        self.probe(1, -6, 0, prefix="no-bus")
        self.replies(self.guest("eval", prefix="no-bus"), -6)

        if not self.quick:
            print("An agent that nothing uses ends, and starts again")
            assert self.agent()
            deadline = time.monotonic() + 170
            while self.agent():
                assert time.monotonic() < deadline
                time.sleep(5)
            self.probe(1, -6, 0)

    def close(self):
        for child in self.children:
            if child.poll() is None:
                child.kill()
                child.communicate(timeout=10)
        for prefix in self.prefixes:
            subprocess.run(["darling", "shutdown"], env=dict(os.environ, DPREFIX=str(self.work / prefix)),
                           stdin=subprocess.DEVNULL, timeout=35, check=True)
        for connection in self.mock_connections:
            if connection.get_is_connected():
                connection.close()
        if self.bus:
            self.bus.terminate()
            self.bus.wait(timeout=5)
        self.pointer.close()


def late_reader(address, delay):
    """fprintd as the bus starts it: it takes the seconds in the file to appear, then every finger matches."""
    time.sleep(float(Path(delay).read_text()))
    owner = dbus.service.BusName(FPRINT, bus=dbus.bus.BusConnection(address))
    device = FingerprintDevice(owner)
    device.scripts.extend([[(100, "verify-match", True)]] * 10)
    manager = FingerprintManager(owner, device)  # noqa: F841 - exported as long as it exists
    GLib.MainLoop().run()


def main():
    DBusGMainLoop(set_as_default=True)
    if sys.argv[1:2] == ["--late-reader"]:
        late_reader(*sys.argv[2:])
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--quick", action="store_true")
    parser.add_argument("guest", type=Path)
    parser.add_argument("window", type=Path)
    args = parser.parse_args()
    for tool in ("darling", "dbus-daemon"):
        if not shutil.which(tool):
            print(f"skipped: no {tool}")
            sys.exit(77)
    if not os.environ.get("DISPLAY") and not os.environ.get("WAYLAND_DISPLAY"):
        print("skipped: no display")
        sys.exit(77)
    with tempfile.TemporaryDirectory(prefix="la-", dir=os.environ.get("TMPDIR"), ignore_cleanup_errors=True) as work:
        suite = Suite(Path(work), args.guest, args.window, args.quick)
        (Path(work) / "home").mkdir()
        try:
            suite.run()
        finally:
            suite.close()
    print("LocalAuthentication host integration tests passed")


if __name__ == "__main__":
    main()
