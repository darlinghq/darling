#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
#
# Needs an installed Darling and a prefix that may be shut down (default ~/.darling, or the one named by DPREFIX).
# `darling shutdown` lets launchd end its jobs: a job that takes a second to save its work on SIGTERM finishes, a job
# that ignores SIGTERM is killed, Ctrl-C does not interrupt it, and the container can be started again.
import os
import plistlib
import signal
import subprocess
import sys
import time

prefix = os.environ.get("DPREFIX", os.path.expanduser("~/.darling"))
folder = "/private/var/tmp/graceful-shutdown"
JOBS = {
    "saves": "trap 'sleep 1; echo saved > %s/log; exit 0' TERM; touch %s/saves; while :; do sleep 0.1; done" % (folder, folder),
    "ignores": "trap '' TERM; touch %s/ignores; while :; do sleep 0.1; done" % folder,
}


def shell(*command):
    return subprocess.run(["darling", "shell"] + list(command), stdin=subprocess.DEVNULL, timeout=300).returncode


def host(name):
    return prefix + folder + "/" + name


def start(names):
    """Starts the jobs in a new container and waits until they run."""
    if shell("/bin/rm", "-rf", folder) or shell("/bin/mkdir", "-p", folder):
        sys.exit("FAIL: container did not start")
    for name in names:
        with open(host(name + ".plist"), "wb") as f:
            plistlib.dump({"Label": "org.darlinghq.test." + name, "RunAtLoad": True,
                           "ProgramArguments": ["/bin/sh", "-c", JOBS[name]]}, f)
        shell("/bin/launchctl", "load", "%s/%s.plist" % (folder, name))
    for _ in range(100):
        if all(os.path.exists(host(name)) for name in names):
            return
        time.sleep(0.1)
    sys.exit("FAIL: the jobs did not start")


def shutdown():
    begin = time.monotonic()
    process = subprocess.Popen(["darling", "shutdown"], stdin=subprocess.DEVNULL)
    time.sleep(1)
    process.send_signal(signal.SIGINT)  # must not leave the container half stopped
    process.wait(timeout=60)
    took = time.monotonic() - begin
    print("shutdown: exit status %d after %.1f s" % (process.returncode, took))
    if process.returncode or took > 12:
        sys.exit("FAIL: shutdown")


signal.signal(signal.SIGINT, signal.default_int_handler)  # not ignored, or the launcher would inherit that
subprocess.run(["darling", "shutdown"], stderr=subprocess.DEVNULL)
start(["saves"])
shutdown()
if not os.path.exists(host("log")):
    sys.exit("FAIL: the job was killed before it saved its work")
start(["saves", "ignores"])
shutdown()
if not os.path.exists(host("log")):
    sys.exit("FAIL: the job was killed before it saved its work, next to one that ignores SIGTERM")
if shell("/usr/bin/true"):
    sys.exit("FAIL: no start after the shutdown")
shell("/bin/rm", "-rf", folder)
subprocess.run(["darling", "shutdown"])
print("PASSED")
