#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the tm1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG, or check_result.py --self-test.
Prints PASS or FAIL lines and exits 0 or 1. The record is 36 bytes, big-endian: see tm1.inc (R_*)."""
import struct
import sys

FORMAT = ">4sHHLLlHHHHHHH2x"  # magic, runs, qtype1, a1, task, count2, runs2, qtype3, masked, unmasked, viol, vruns, ticks4


def check(rc, data, log_lines):
    bad = []
    if rc != 0:
        bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
        bad += [line.strip() for line in log_lines if "LaunchCFMApp" in line]
    if len(data) != 36:
        bad.append("the result record is %d bytes, not 36 (the application did not reach its end)" % len(data))
        return bad
    magic, runs, qtype1, a1, task, count2, runs2, qtype3, masked, unmasked, viol, vruns, ticks4 = struct.unpack(FORMAT, data)
    if magic != b"TM1 ":
        bad.append("bad magic %r" % magic)
    if runs != 6:
        bad.append("task 1 ran %d times, not 6 (it primes itself 5 times)" % runs)
    if qtype1 & 0x8000:
        bad.append("bit 15 of task 1's qType is set after its last run (0x%04x)" % qtype1)
    if a1 != task or task == 0:
        bad.append("task 1 saw A1 = 0x%08x, not its own address 0x%08x" % (a1, task))
    if count2 >= 0:
        bad.append("tmCount of the removed task is %d, not the negative remaining time" % count2)
    if runs2 != 0:
        bad.append("the removed task ran %d times" % runs2)
    if qtype3 & 0x8000:
        bad.append("bit 15 of the qType of a task with no routine is still set (0x%04x)" % qtype3)
    if ticks4 < 2:
        bad.append("only %d ticks passed behind the mask, so task 4's 5 ms may not have expired" % ticks4)
    if masked != 0:
        bad.append("task 4 ran %d times with interrupts masked" % masked)
    if unmasked != 1:
        bad.append("task 4 ran %d times after the mask was cleared, not 1" % unmasked)
    if viol != 0:
        bad.append("the VBL task ran %d times inside task 1's PrimeTime" % viol)
    if vruns == 0:
        bad.append("the VBL task never ran beside task 1")
    return bad


GOOD = struct.pack(FORMAT, b"TM1 ", 6, 0x0000, 0x1234, 0x1234, -4500, 0, 0x0000, 0, 1, 0, 9, 3)


def self_test():
    def with_(field, value):
        fields = list(struct.unpack(FORMAT, GOOD))
        fields[field] = value
        return struct.pack(FORMAT, *fields)
    cases = [
        ("a good run", 0, GOOD, True),
        ("launcher status 1", 1, GOOD, False),
        ("a short record", 0, GOOD[:34], False),
        ("bad magic", 0, with_(0, b"TM2 "), False),
        ("5 runs", 0, with_(1, 5), False),
        ("bit 15 set after the last run", 0, with_(2, 0x8000), False),
        ("A1 is not the task", 0, with_(3, 0x5678), False),
        ("tmCount of the removed task is positive", 0, with_(5, 20), False),
        ("the removed task ran", 0, with_(6, 1), False),
        ("bit 15 set on a task with no routine", 0, with_(7, 0x8000), False),
        ("task 4 ran masked", 0, with_(8, 1), False),
        ("task 4 never ran", 0, with_(9, 0), False),
        ("the VBL task ran inside PrimeTime", 0, with_(10, 1), False),
        ("the VBL task never ran", 0, with_(11, 0), False),
        ("under 2 ticks behind the mask", 0, with_(12, 1), False),
    ]
    failed = 0
    for name, rc, data, ok in cases:
        if (not check(rc, data, [])) != ok:
            print("self-test FAIL: " + name)
            failed += 1
    if failed == 0:
        print("PASS: tm1 check_result self-test (%d cases)" % len(cases))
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
    print("FAIL: tm1")
    for p in problems:
        print("  " + p)
    sys.exit(1)
print("PASS: tm1")
