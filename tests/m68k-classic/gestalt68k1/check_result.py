#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the gestalt68k1 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1. The
expected results are those of Inside Macintosh: Operating System Utilities, Gestalt Manager: noErr (0), gestaltUndefSelectorErr (-5551) and
gestaltDupSelectorErr (-5552); a selector function is a Pascal function of the selector and the address of the response, and the trap gives its result in D0
and the response in A0."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 76:
    bad.append("the result record is %d bytes, not 76 (the application did not reach its end)" % len(data))
else:
    (magic, e_new, e_get, resp, seen, e_dup, e_repl, old, func1, resp2, e_undef_repl, e_undef_get, e_sysv, sysv_resp, e_dup_sysv) = struct.unpack(
        ">4shhLLhhLLLhhhxxLh", data[:46])
    e_vers, vers_resp = struct.unpack_from(">hxxL", data, 48)
    if magic != b"GST1":
        bad.append("bad magic %r" % magic)
    if e_new != 0:
        bad.append("NewGestalt gave %d, not noErr" % e_new)
    if e_get != 0 or resp != 0x00ABCDEF:
        bad.append("Gestalt of the new selector gave %d and response 0x%08x, not noErr and 0x00abcdef (what the function stored)" % (e_get, resp))
    if seen != 0x74737461:
        bad.append("the selector function got 0x%08x as its selector, not 'tsta'" % seen)
    if e_dup != -5552:
        bad.append("NewGestalt of a selector that is registered gave %d, not gestaltDupSelectorErr (-5552)" % e_dup)
    if e_repl != 0 or old != func1 or func1 == 0:
        bad.append("ReplaceGestalt gave %d and old function 0x%08x, not noErr and 0x%08x" % (e_repl, old, func1))
    if resp2 != 0x22222222:
        bad.append("Gestalt after ReplaceGestalt gave 0x%08x, not the new function's 0x22222222" % resp2)
    if e_undef_repl != -5551:
        bad.append("ReplaceGestalt of a selector nobody answers gave %d, not gestaltUndefSelectorErr (-5551)" % e_undef_repl)
    if e_undef_get != -5551:
        bad.append("Gestalt of a selector nobody answers gave %d, not gestaltUndefSelectorErr (-5551)" % e_undef_get)
    if e_dup_sysv != -5552:
        bad.append("NewGestalt of a selector the System answers gave %d, not gestaltDupSelectorErr (-5552)" % e_dup_sysv)
    if e_vers != 0 or vers_resp & 0xFFFF != 1:
        bad.append("Gestalt of vers gave %d and response 0x%08x, not noErr and a low-order word of 1 (the version of the Gestalt Manager)" % (e_vers, vers_resp))
    if e_sysv != 0 or sysv_resp != 0x999:
        bad.append("ReplaceGestalt of a selector the System answers gave %d and Gestalt then 0x%08x, not noErr and 0x00000999" % (e_sysv, sysv_resp))
if len(data) == 76:
    kept = struct.unpack_from(">LLL", data, 56)
    if kept != (0x11111111, 0x22222222, 0x33333333):
        bad.append("D1, D2 and A1 after Gestalt are %s, not what they were before" % ", ".join("0x%08x" % v for v in kept))
    e_func, func_resp = struct.unpack_from(">hxxL", data, 68)
    if e_func != -48 or func_resp != 0:
        bad.append("Gestalt of a selector whose function fails gave %d and response 0x%08x, not the function's -48 and 0" % (e_func, func_resp))
if bad:
    print("FAIL: gestalt68k1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: gestalt68k1")
