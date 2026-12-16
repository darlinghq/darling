#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the nm1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG, or check_result.py --self-test.
Prints PASS or FAIL lines and exits 0 or 1. The record is 32 bytes, big-endian: see nm1.inc (R_*)."""
import struct
import sys

FORMAT = ">4shhhhhhhhhhh6x"  # magic, inst1, inst2, flag, ticks, count, param, remove, qerr, typ1, typ2, inst3
NAMES = ("magic", "inst1", "inst2", "flag", "ticks", "count", "param", "remove", "qerr", "typ1", "typ2", "inst3")


def check(rc, data, log_lines):
    bad = []
    if rc != 0:
        bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
        bad += [line.strip() for line in log_lines if "LaunchCFMApp" in line]
    if len(data) != 32:
        bad.append("the result record is %d bytes, not 32 (the application did not reach its end)" % len(data))
        return bad
    r = dict(zip(NAMES, struct.unpack(FORMAT, data)))
    if r["magic"] != b"NM1 ":
        bad.append("bad magic %r" % r["magic"])
    if r["inst1"] != 0 or r["inst2"] != 0 or r["inst3"] != 0:
        bad.append("NMInstall gave %d, %d and %d, not noErr (also for a request that is installed twice)" % (r["inst1"], r["inst2"], r["inst3"]))
    if r["flag"] != 1 or not 0 <= r["ticks"] < 100:
        bad.append("the response routine had run %d times after %d ticks (once, within 100 expected)" % (r["flag"], r["ticks"]))
    if r["count"] != 1:
        bad.append("a request installed twice was answered %d times, not once" % r["count"])
    if r["param"] != 1:
        bad.append("the routine's parameter was not the request's address")
    if r["remove"] != 0:
        bad.append("NMRemove of a queued request gave %d, not noErr" % r["remove"])
    if r["qerr"] != -1:
        bad.append("NMRemove of the request that nmResp -1 removed gave %d, not qErr (-1)" % r["qerr"])
    if r["typ1"] != -299 or r["typ2"] != -299:
        bad.append("a request of type 0 gave %d and %d, not nmTypErr (-299) from both" % (r["typ1"], r["typ2"]))
    return bad


GOOD = struct.pack(FORMAT, b"NM1 ", 0, 0, 1, 3, 1, 1, 0, -1, -299, -299, 0)


def self_test():
    def with_(field, value):
        fields = list(struct.unpack(FORMAT, GOOD))
        fields[NAMES.index(field)] = value
        return struct.pack(FORMAT, *fields)
    cases = [
        ("a good run", 0, GOOD, True),
        ("launcher status 1", 1, GOOD, False),
        ("a short record", 0, GOOD[:30], False),
        ("bad magic", 0, with_("magic", b"NM2 "), False),
        ("NMInstall failed", 0, with_("inst1", -299), False),
        ("the second install failed", 0, with_("inst2", -1), False),
        ("the routine never ran", 0, with_("flag", 0), False),
        ("the routine took 100 ticks", 0, with_("ticks", 100), False),
        ("two responses", 0, with_("count", 2), False),
        ("the parameter was not the request", 0, with_("param", 0), False),
        ("NMRemove failed", 0, with_("remove", -1), False),
        ("the install of request 2 failed", 0, with_("inst3", -1), False),
        ("no qErr after -1", 0, with_("qerr", 0), False),
        ("nmTypErr from install only", 0, with_("typ2", 0), False),
        ("nmTypErr is -298", 0, with_("typ1", -298), False),
    ]
    failed = 0
    for name, rc, data, ok in cases:
        if (not check(rc, data, [])) != ok:
            print("self-test FAIL: " + name)
            failed += 1
    if failed == 0:
        print("PASS: nm1 check_result self-test (%d cases)" % len(cases))
    return 1 if failed else 0


if len(sys.argv) == 2 and sys.argv[1] == "--self-test":
    sys.exit(self_test())
if len(sys.argv) != 4:
    sys.exit("usage: check_result.py RESULT EXIT_STATUS RUN_LOG | --self-test")
try:
    result = open(sys.argv[1], "rb").read()
except OSError:
    result = b""
try:
    lines = open(sys.argv[3], errors="replace").read().splitlines()
except OSError:
    lines = []
problems = check(int(sys.argv[2]), result, lines)
if problems:
    print("FAIL: nm1")
    for p in problems:
        print("  " + p)
    sys.exit(1)
print("PASS: nm1")
