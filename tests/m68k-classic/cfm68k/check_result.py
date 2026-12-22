#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks a run of the CFM-68K fixture through the launcher: usage check_result.py EXIT_STATUS RUN_LOG, or check_result.py --self-test.
Prints PASS or FAIL lines and exits 0 or 1.

main returns 0x7FFFF (nineteen checks, one bit each), so the status is 255 (its low 8 bits) and the launcher says "main returned 0x0007ffff". The
trap trace (DARLING_M68K_TRACE=traps) is a line per trap such as "0xA0BD  classic  count=1  FlushCodeCache"; it must name the traps that the
fixture's main calls."""
import re
import sys
import tempfile

WANT_STATUS = 255
WANT_LINE = re.compile(r"main returned 0x0*7ffff\b", re.IGNORECASE)
WANT_TRAPS = ("BitXor", "Gestalt", "LoadSeg", "NewWindow")


def check(rc, text):
    bad = []
    if rc != WANT_STATUS:
        bad.append("the launcher exited with status %d, not %d (the low 8 bits of main's 0x7FFFF)" % (rc, WANT_STATUS))
    if not WANT_LINE.search(text):
        bad.append('the launcher did not say "main returned 0x0007FFFF"')
    named = set()
    for line in text.splitlines():
        fields = line.split()
        if len(fields) >= 3 and fields[0].lower().startswith("0xa") and "unknown" not in fields[1:3]:
            named.add(fields[-1])
    for trap in WANT_TRAPS:
        if trap not in named:
            bad.append("the trace has no line that names %s" % trap)
    return bad


def report(bad):
    if bad:
        print("FAIL: cfm68k")
        for b in bad:
            print("  " + b)
        return 1
    print("PASS: cfm68k")
    return 0


def self_test():
    good = ("0xA859  darling  count=3  BitXor\n0xA1AD  darling  count=2  Gestalt\n0xA9F0  classic  count=1  LoadSeg\n"
            "0xA913  darling  count=1  NewWindow\nLaunchCFMApp: app: main returned 0x0007ffff\n")
    cases = [
        ("a good run", 255, good, True),
        ("upper case digits", 255, good.replace("7ffff", "7FFFF"), True),
        ("status 0", 0, good, False),
        ("no 'main returned' line", 255, good.replace("main returned 0x0007ffff", "done"), False),
        ("another value", 255, good.replace("0x0007ffff", "0x00000fff"), False),
        ("a trap missing", 255, good.replace("Gestalt", "SysEnvirons"), False),
        ("NewWindow missing", 255, good.replace("NewWindow", "SysBeep"), False),
        ("a trap unknown", 255, good.replace("0xA9F0  classic  count=1  LoadSeg", "0xA9F0  unknown  count=1  ?"), False),
    ]
    failed = 0
    for name, rc, text, ok in cases:
        if (not check(rc, text)) != ok:
            print("self-test FAIL: " + name)
            failed += 1
    if failed == 0:
        print("PASS: check_result self-test (%d cases)" % len(cases))
    return 1 if failed else 0


if len(sys.argv) == 2 and sys.argv[1] == "--self-test":
    sys.exit(self_test())
if len(sys.argv) != 3:
    sys.exit("usage: check_result.py EXIT_STATUS RUN_LOG | --self-test")
try:
    log = open(sys.argv[2], errors="replace").read()
except OSError:
    log = ""
sys.exit(report(check(int(sys.argv[1]), log)))
