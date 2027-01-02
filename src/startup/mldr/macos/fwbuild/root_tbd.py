#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# root_tbd.py ROOT ARCH OUT: OUT/libSystem.tbd for fwbuild.py's --libsystem, from a Darling root (a directory with usr/lib/libSystem.B.dylib):
# the exports of libSystem.B and of every library that it re-exports, for ARCH. Only names are read (nm, otool -l); ROOT is not written.
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from util import Fail, run, set_guest, write_tbd  # noqa: E402

LIBSYSTEM = "/usr/lib/libSystem.B.dylib"


def resolve_in_root(real_root, lib):
    """Resolve an absolute install name inside real_root without following symlinks outside real_root."""
    if not lib.startswith("/") or lib.startswith("//") or ".." in lib.split("/"):
        raise Fail("unsupported re-export path %s" % lib)
    cur = lib
    for _ in range(40):
        parts = [p for p in cur.split("/") if p]
        path = real_root
        restarted = False
        for idx, part in enumerate(parts):
            cand = os.path.join(path, part)
            if os.path.islink(cand):
                target = os.readlink(cand)
                rest = parts[idx + 1 :]
                if target.startswith("//"):
                    raise Fail("unsupported symlink target %s -> %s" % (lib, target))
                if target.startswith("/"):
                    stack = []
                    walk = [p for p in target.split("/") if p] + rest
                else:
                    rel = os.path.relpath(path, real_root)
                    stack = [] if rel == "." else rel.split("/")
                    walk = [p for p in target.split("/") if p] + rest
                for comp in walk:
                    if comp == ".":
                        continue
                    if comp == "..":
                        if not stack:
                            raise Fail("symlink escapes root: %s -> %s" % (lib, target))
                        stack.pop()
                    else:
                        stack.append(comp)
                cur = "/" + "/".join(stack)
                restarted = True
                break
            path = cand
        if restarted:
            continue
        real_path = os.path.realpath(path)
        if os.path.commonpath([real_root, real_path]) != real_root:
            raise Fail("symlink escapes root: %s" % lib)
        return real_path
    raise Fail("too many symlinks resolving %s" % lib)


def nm_stdout(path, arch, *flags):
    r = subprocess.run(["nm", "-arch", arch, *flags, path], stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True)
    if r.returncode:
        raise Fail("nm failed on %s:\n%s" % (path, r.stderr.rstrip() or r.stdout.rstrip()))
    return r.stdout.splitlines()


def exports(root, arch):
    """The names libSystem.B offers, and the install names of the libraries they come from."""
    real_root = os.path.realpath(root)
    names, seen, todo = set(), set(), [LIBSYSTEM]
    while todo:
        lib = todo.pop()
        if lib in seen:
            continue
        seen.add(lib)
        path = resolve_in_root(real_root, lib)
        if not os.path.exists(path):
            raise Fail("%s: %s is not there, and its names would be missing" % (root, lib))
        if arch not in run(["lipo", "-archs", path], "lipo").split():
            raise Fail("%s has no %s code" % (path, arch))
        names |= {l.split()[-1] for l in nm_stdout(path, arch, "-gUj") if l.strip() and not l.rstrip().endswith(":")}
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
