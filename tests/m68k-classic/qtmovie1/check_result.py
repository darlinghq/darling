#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the Movie Toolbox fixture (qtmovie1): usage check_result.py RESULT EXIT_STATUS.
Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 36:
    bad.append("the result record is %d bytes, not 36 (the application did not reach its end)" % len(data))
else:
    fields = struct.unpack(">4sHhLhhhhllHhl", data)
    want = (b"QTM1", 9, 0, 0x07738000, 0, 0, 0, 0, 600, 300, 1, 0, 300)
    names = ("magic", "last step", "Gestalt('qtim') result", "QuickTime version", "EnterMovies", "FSMakeFSSpec", "OpenMovieFile",
             "NewMovieFromFile", "time scale", "duration", "IsMovieDone", "CloseMovieFile", "movie time at the end")
    bad += ["%s is %r, not %r" % (n, got, exp) for n, got, exp in zip(names, fields, want) if got != exp]
if bad:
    print("FAIL: qtmovie1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: qtmovie1")
