#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the working directory fixture openwd1: usage check_result.py RESULT.
PBOpenWD makes a working directory for a directory that ioNamePtr (if given), ioVRefNum and ioWDDirID name together, the name being relative to the
directory of ioWDDirID (Inside Macintosh: Files, "PBOpenWD"). A file of that directory is then found by the working directory reference number, and
PBGetWDInfo says the directory's own ID.
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

bad = []
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) != 48:
    bad.append("the result record is %d bytes, not 48 (the application did not reach its end)" % len(data))
else:
    (magic, stage, vref, wdinfo_err, vol, base, dircreate_err, sub, create_err, openwd_err, wd, info_err, wddir, finfo_err, nofolder_err,
     filename_err, partial_err, partial_wd, partial_dir) = struct.unpack(">4sHhhhIhIhhhhIhhhhhI", data[:48])
    if magic != b"OWD1":
        bad.append("bad magic %r" % magic)
    if stage != 7:
        bad.append("the application stopped at step %d of 7" % stage)
    if wdinfo_err != 0 or base == 0:
        bad.append("PBGetWDInfo on the default directory's reference number %d gave %d (directory %d)" % (vref, wdinfo_err, base))
    if dircreate_err not in (0, -48) or sub == 0 or sub == base:
        bad.append("PBDirCreate gave %d, directory ID %d (the application's folder is %d)" % (dircreate_err, sub, base))
    if create_err != 0:
        bad.append("PBHCreate of the file in the new folder gave %d" % create_err)
    if openwd_err != 0:
        bad.append("PBOpenWD(name OWD1SUB, ioWDDirID the application's folder) gave %d, not 0" % openwd_err)
    if info_err != 0:
        bad.append("PBGetWDInfo on the working directory gave %d" % info_err)
    elif wddir != sub:
        bad.append("the working directory names directory %d, not the folder OWD1SUB (%d): the name was not used" % (wddir, sub))
    if finfo_err != 0:
        bad.append("PBGetFInfo of OWD1FILE by the working directory reference number %d gave %d, not 0" % (wd, finfo_err))
    if nofolder_err == 0:
        bad.append("PBOpenWD with the name of a folder that is not there gave 0")
    if filename_err == 0:
        bad.append("PBOpenWD with the name of a file gave 0")
    if partial_err != 0 or partial_dir != sub:
        bad.append("PBOpenWD with ':OWD1SUB' gave %d, directory %d (not %d)" % (partial_err, partial_dir, sub))
if bad:
    print("FAIL: openwd1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: openwd1")
