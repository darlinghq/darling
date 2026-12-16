#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the SANE fixture (sane1): usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or
1. The expected values are those of Apple Numerics Manual (2nd ed.): single and double of the values (computed independently), the class
code 3 of an infinity, the environment word of Table 22-1 (inexact $1000, divide-by-zero flag $0800 and its halt $0008), and the formatted
string of chapter 3."""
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
if len(data) != 48:
    bad.append("the result record is %d bytes, not 48 (the application did not reach its end)" % len(data))
else:
    magic, sgl, integer, env1, dbl, cls, halts, exp2, string, env2, halt_res = struct.unpack(">4sIhH8sHH8s12sHH", data)
    if magic != b"SAN1":
        bad.append("bad magic %r" % magic)
    if sgl != 0x3EAAAAAB:
        bad.append("FX2S of 1/3 is 0x%08x, not 0x3EAAAAAB" % sgl)
    if integer != 2:
        bad.append("FX2I of 2.5 is %d, not 2 (to even)" % integer)
    if env1 != 0x1000:
        bad.append("the environment word after the two inexact conversions is 0x%04x, not 0x1000" % env1)
    if dbl != struct.pack(">d", 3.14):
        bad.append("FDEC2X and FX2D of 314e-2 is %s, not the double 3.14" % dbl.hex())
    if cls != 3:
        bad.append("FCLASSX of +Inf is %d, not 3" % cls)
    if exp2 != struct.pack(">d", 8.0):
        bad.append("FEXP2X of 3 is %s, not 8.0" % exp2.hex())
    if string[0] != 10 or string[1:11] != b" 3.1400e+0":
        bad.append("FDEC2STR of 314e-2 (floating, 5 digits) is %r, not ' 3.1400e+0'" % string)
    if halts != 1:
        bad.append("the halt handler ran %d times, not once" % halts)
    if halt_res != 0x7FFF:
        bad.append("the result of the halted 1 / 0 has the sign and exponent 0x%04x, not +Inf's 0x7FFF" % halt_res)
    if env2 != 0x0808:
        bad.append("the environment word after the halted division is 0x%04x, not 0x0808" % env2)
if bad:
    print("FAIL: sane1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: sane1")
