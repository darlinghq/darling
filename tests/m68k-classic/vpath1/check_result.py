#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the volume path fixture (vpath1): usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    d = open(path, "rb").read()
except OSError:
    d = b""
if len(d) != 20 or d[:4] != b"VPT1":
    bad.append("no result record (the application did not reach its end)")
else:
    root_err, root_id, root_par, file_err, def_err, none_err = struct.unpack(">hIIhhh", d[4:20])
    if root_err != 0 or root_id <= 2 or root_par != 2:
        bad.append('GetCatInfo of ":usr:" from the root: error %d, directory ID %d, parent ID %d (0, above 2 and 2 expected)' % (root_err, root_id, root_par))
    if file_err != 0:
        bad.append('GetCatInfo of ":usr:bin:true" from the root: error %d (0 expected)' % file_err)
    if def_err != 0:
        bad.append('GetCatInfo of ":vpath1" in the default directory: error %d (0 expected)' % def_err)
    if none_err != -43:
        bad.append('GetCatInfo of ":usr:vpath1none": error %d (-43 expected)' % none_err)
if bad:
    print("FAIL: vpath1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: vpath1")
