#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Runs the PEF Standard File fixture (stdfile.pef) and plays the user of its dialogs; see check_stdfile_pef.sh. Checks the four replies it writes
after the line RESULT: a StandardFileReply for dialog 1 (the name the user typed, sfGood, a file specification), another for dialog 2 (the file the
user chose on X11, a cancel on Wayland), an SFReply for dialog 3 (cancelled: good is 0, the rest zero) and one for dialog 4 (the proposed name, and a
working directory reference number in vRefNum)."""
import os
import struct
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "m68k-classic", "sf1"))
import drive  # noqa: E402  the user of the dialogs, shared with the 68K fixture

LAUNCH = drive.LAUNCH


def main():
    mode, appdir = sys.argv[1], os.path.abspath(sys.argv[2])
    darling = os.environ.get("DARLING", "darling")
    env, user = drive.environment(mode)
    drive.make_files(appdir)
    log = os.path.join(appdir, "stdout.bin")
    guest = subprocess.Popen(["timeout", "-s", "KILL", "400", darling, "shell", "env"] + env + [LAUNCH, "/Volumes/SystemRoot" + os.path.join(appdir, "stdfile.pef")],
                             stdin=subprocess.DEVNULL, stdout=open(log, "wb"), stderr=subprocess.STDOUT, cwd=appdir)
    actions = {1: lambda: (user.key("ctrl+a"), user.type("sf1out"), user.key("Return")),
               2: (lambda: user.key("Escape")) if mode == "wayland" else (lambda: (user.click(drive.ROW_X, drive.ROW_Y), time.sleep(1), user.key("Return"))),
               3: lambda: user.key("Escape"), 4: lambda: user.key("Return")}
    failures = []
    try:
        for n in (1, 2, 3, 4):
            end = time.time() + 150
            while time.time() < end and ("DIALOG_READY %d" % n).encode() not in open(log, "rb").read() and guest.poll() is None:
                time.sleep(0.5)
            if ("DIALOG_READY %d" % n).encode() not in open(log, "rb").read():
                failures.append("dialog %d is never shown" % n)
                break
            time.sleep(6)
            actions[n]()
        try:
            guest.wait(timeout=60)
        except subprocess.TimeoutExpired:
            guest.kill()
            guest.wait()
    finally:
        subprocess.run([darling, "shutdown"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=60)
    data = open(log, "rb").read()
    at = data.find(b"RESULT\n")
    if guest.returncode != 0:
        failures.append("the application exited with status %d" % guest.returncode)
    if at < 0 or len(data) < at + 7 + 328:
        failures.append("the application did not write its replies")
    else:
        r = data[at + 7:at + 7 + 328]
        u16 = lambda off: struct.unpack(">H", r[off:off + 2])[0]
        s16 = lambda off: struct.unpack(">h", r[off:off + 2])[0]
        pstr = lambda off: r[off + 1:off + 1 + r[off]]
        if r[0] != 1 or r[6 + 6:6 + 6 + 7] != b"\x06sf1out":
            failures.append("StandardPutFile: sfGood %d, name %r (the user typed sf1out)" % (r[0], r[12:19]))
        if s16(6) == 0 or struct.unpack(">I", r[8:12])[0] == 0:
            failures.append("StandardPutFile: the file specification has volume %d, parent %d" % (s16(6), struct.unpack(">I", r[8:12])[0]))
        if mode == "wayland":
            if r[88] != 0 or r[89:176] != bytes(87):
                failures.append("StandardGetFile: the record is not zero after the user cancelled")
        else:
            if r[88] != 1 or r[88 + 2:88 + 6] != b"TEXT" or pstr(88 + 12) != b"alpha.txt":
                failures.append("StandardGetFile: sfGood %d, type %r, name %r (the user chose alpha.txt of type TEXT)" % (r[88], r[90:94], pstr(88 + 12)))
        if r[176] != 0 or r[177:250] != bytes(73):
            failures.append("SFGetFile: good is %d or the record is not zero after the user cancelled" % r[176])
        if r[252] != 1 or pstr(252 + 10) != b"second" or r[252 + 8:252 + 10] != b"\0\0":
            failures.append("SFPutFile: good %d, name %r, version %r (the user accepted the name second)" % (r[252], pstr(252 + 10), r[260:262]))
        if not -32767 <= s16(252 + 6) <= -32728:
            failures.append("SFPutFile: vRefNum %d is not a working directory reference number of the classic layer's table" % s16(252 + 6))
    for f in failures:
        print("FAIL: " + f)
    print("FAIL: stdfile.pef" if failures else "PASS: stdfile.pef")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
