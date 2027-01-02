#!/usr/bin/env python3
# Copyright (C) 2027 Lubos Dolezel
# Runs a test of cocotron in a compositor of its own, which has one output of 1920x1080 points:
# window-pointer-compositor.py kwin|sway|kwin-trace|sway-trace PROGRAM COMMAND... (COMMAND runs the guest program).
# window-pointer-compositor.py warp COMMAND... PROGRAM
# The first two press the windows with the pointer:
#   kwin  tests/appkit-window-transparent-part-mouse.sh, with KWin's fake input (KWIN_FAKE_INPUT_XML names its protocol)
#   sway  tests/appkit-wayland-window-under-pointer.sh, with a virtual pointer (WLR_PROTOCOLS or pkg-config's wlr-protocols)
#   *-trace  no input: tests/appkit-wayland-layer-commit-thread-check.py looks at the protocol trace of the program
#   warp  a program that moves the pointer with CGWarpMouseCursorPosition(). For the Wayland backend it runs in a sway
#         with a virtual pointer resting in the middle of the output (a headless sway has no pointer to warp); on X11 it
#         runs on $DISPLAY as it is
# Exits with 77 (skipped) when something that it needs is missing.
import os
import shutil
import subprocess
import sys

TESTS = os.path.join(os.path.dirname(os.path.realpath(__file__)), "../src/external/cocotron/tests")
sys.path.insert(0, os.path.join(TESTS, "wayland-placed-windows"))
from desktop import Desktop, build, require_no_lockscreen


def skip(why):
    print("skipped:", why)
    sys.exit(77)


kind, program, command = sys.argv[1], sys.argv[2], sys.argv[3:]
if kind == "warp":
    command, program = sys.argv[2:-1], sys.argv[-1]
    if os.environ.get("DARLING_APPKIT_BACKEND") != "wayland" and os.environ.get("DISPLAY"):
        os.execvp(command[0], command + [program])
    if not os.environ.get("WAYLAND_DISPLAY"):
        skip("no display")
kind, _, trace = kind.partition("-")
for tool in (() if trace else ("cc", "pkg-config", "wayland-scanner")) + ("kwin_wayland" if kind == "kwin" else "sway",):
    if not shutil.which(tool):
        skip("no " + tool)
if trace:
    xml = None
elif kind == "kwin":
    xml = os.environ.get("KWIN_FAKE_INPUT_XML", "")
else:
    top = os.environ.get("WLR_PROTOCOLS") or subprocess.run(
        ["pkg-config", "--variable=pkgdatadir", "wlr-protocols"], stdout=subprocess.PIPE, text=True).stdout.strip()
    xml = os.path.join(top, "unstable/wlr-virtual-pointer-unstable-v1.xml")
if xml is not None and not os.path.isfile(xml):
    skip("no description of the protocol for the input")

desktop = Desktop()
desktop.input = subprocess.Popen(["true"])  # its close() ends one; the drivers start and end theirs themselves
try:
    env = desktop.env
    os.makedirs(env["XDG_CONFIG_HOME"], exist_ok=True)
    env.pop("DISPLAY", None)
    env["DARLING_APPKIT_BACKEND"] = "wayland"
    if kind == "kwin":
        env["KWIN_WAYLAND_NO_PERMISSION_CHECKS"] = "1"
        desktop.start(["kwin_wayland", "--virtual", "--no-lockscreen", "--width", "1920", "--height", "1080"])
        require_no_lockscreen(desktop.compositor)
        if xml is not None:
            env["FAKE_INPUT"] = build(desktop.work, "fake-input", os.path.join(TESTS, "kwin-fake-input.c"), xml,
                                      "fake-input-client-protocol.h")
    else:
        config = os.path.join(desktop.work, "sway-config")
        with open(config, "w") as file:
            file.write("output HEADLESS-1 resolution 1920x1080\ndefault_border none\ndefault_floating_border none\n"
                       'for_window [shell=".*"] floating enable\nxwayland disable\n')
        env.update(WLR_BACKENDS="headless", WLR_LIBINPUT_NO_DEVICES="1", SWAYSOCK=os.path.join(desktop.runtime, "s"))
        desktop.start(["sway", "--unsupported-gpu", "-c", config])
        if xml is not None:
            env["VIRTUAL_POINTER"] = build(desktop.work, "virtual-pointer", os.path.join(TESTS, "wayland-virtual-pointer.c"),
                                           xml, "wlr-virtual-pointer-unstable-v1-client-protocol.h")
    env["WAYLAND_DISPLAY"] = os.path.join(desktop.runtime, env["WAYLAND_DISPLAY"])
    if trace:
        path = os.path.join(desktop.work, "trace")
        with open(path, "w") as file:
            status = subprocess.run(command + [program], env=dict(env, WAYLAND_DEBUG="1"), stdin=subprocess.DEVNULL,
                                    stderr=file).returncode
        checked = subprocess.run([sys.executable, os.path.join(TESTS, "appkit-wayland-layer-commit-thread-check.py"), path])
        status = status or checked.returncode
    elif kind == "warp":
        desktop.input = subprocess.Popen([env["VIRTUAL_POINTER"]], env=env, stdin=subprocess.PIPE,
                                         stdout=subprocess.PIPE, text=True)
        for line, answer in ((None, "READY"), ("move 960 540", "MOVED")):
            if line:
                print(line, file=desktop.input.stdin, flush=True)
            if desktop.input.stdout.readline().strip() != answer:
                sys.exit("FAIL: no virtual pointer")
        status = subprocess.run(command + [program], env=env, stdin=subprocess.DEVNULL).returncode
    elif kind == "kwin":
        arguments = ["appkit-window-transparent-part-mouse.sh"] + command + [program]
    else:
        arguments = ["appkit-wayland-window-under-pointer.sh", program, " ".join(command), os.path.join(desktop.work, "out")]
    if not trace and kind != "warp":
        status = subprocess.run(["bash", os.path.join(TESTS, arguments[0])] + arguments[1:], env=env).returncode
finally:
    desktop.close()
sys.exit(status)
