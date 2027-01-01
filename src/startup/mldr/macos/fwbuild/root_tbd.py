#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# root_tbd.py ROOT ARCH OUT: OUT/libSystem.tbd for fwbuild.py's --libsystem, from a Darling root (a directory with usr/lib/libSystem.B.dylib):
# the exports of libSystem.B and of every library that it re-exports, for ARCH. Only names are read (nm, otool -l); ROOT is not written.
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from util import Fail, run, set_guest, write_tbd  # noqa: E402

LIBSYSTEM = "/usr/lib/libSystem.B.dylib"


def exports(root, arch):
    """The names libSystem.B offers, and the install names of the libraries they come from."""
    names, seen, todo = set(), set(), [LIBSYSTEM]
    while todo:
        lib = todo.pop()
        if lib in seen:
            continue
        seen.add(lib)
        path = root + lib
        if not os.path.exists(path):
            raise Fail("%s: %s is not there, and its names would be missing" % (root, lib))
        if arch not in run(["lipo", "-archs", path], "lipo").split():
            raise Fail("%s has no %s code" % (path, arch))
        names |= {l.split()[-1] for l in run(["nm", "-arch", arch, "-gUj", path], "nm").splitlines() if l.strip() and not l.rstrip().endswith(":")}
        todo += re.findall(r"cmd LC_REEXPORT_DYLIB\n.*\n\s+name (\S+)", run(["otool", "-arch", arch, "-l", path], "otool"))
    return {n for n in names if re.fullmatch(r"[\w$.]+", n)}, seen


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit("usage: root_tbd.py ROOT ARCH OUT")
    try:
        set_guest(sys.argv[2])
        names, libs = exports(sys.argv[1].rstrip("/"), sys.argv[2])
        os.makedirs(sys.argv[3], exist_ok=True)
        write_tbd(os.path.join(sys.argv[3], "libSystem.tbd"), LIBSYSTEM, names)
        print("libSystem.tbd %s: %d names of %d libraries" % (sys.argv[2], len(names), len(libs)))
    except Fail as e:
        sys.exit("FAIL: %s" % e)
