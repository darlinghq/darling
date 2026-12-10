#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""cfm_callbacks.inc is what coverage.py writes from the headers: regenerates it and compares.
Usage: check_callbacks_fresh.py cfm_callbacks.inc header-root...
Exit 77 (skipped) when a header root is missing, which a tree without the libc, libpthread and xnu submodules does not
have, or when a symbolic link under a root points nowhere, which is what a header directory of a submodule that is not
checked out looks like (the SDK headers are links into the submodules: libressl, corefoundation, sqlite and so on). The
checked-in file was made with every submodule checked out, so the test cannot check it without them; it never reads a
header outside the tree."""
import importlib.util
import os
import sys

sys.dont_write_bytecode = True
here = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("coverage_tool", os.path.join(here, "coverage.py"))
cov = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cov)

inc, roots = sys.argv[1], sys.argv[2:]
missing = [r for r in roots if not os.path.exists(r)]
if missing:
    print("SKIP: no header root %s: initialise the submodules (libc, libpthread, xnu)" % missing[0])
    sys.exit(77)


def dangling_link(roots):
    """The first symbolic link under a root whose target does not exist, or None."""
    for root in roots:
        for dirpath, dirs, files in os.walk(root, followlinks=True):
            dirs[:] = sorted(d for d in dirs if not (os.path.realpath(dirpath) + os.sep).startswith(
                os.path.realpath(os.path.join(dirpath, d)) + os.sep))
            for name in dirs + files:
                path = os.path.join(dirpath, name)
                if os.path.islink(path) and not os.path.exists(path):
                    return path
    return None


gap = dangling_link(r for r in roots if os.path.isdir(r))
if gap:
    print("SKIP: %s points nowhere: initialise all submodules (git submodule update --init --recursive)" % gap)
    sys.exit(77)
index = cov.HeaderIndex()
for root in roots:
    index.scan_tree(root, cov.owner_of_header)
want = cov.emit_callback_params(index)
have = open(inc).read()
if want != have:
    wl, hl = want.splitlines(), have.splitlines()
    gone = [l for l in hl if l not in wl][:3]
    new = [l for l in wl if l not in hl][:3]
    print("FAIL: %s is out of date; regenerate it with coverage.py --emit-callback-params.\n  only in the file: %s\n  only in the headers: %s" % (inc, gone, new))
    sys.exit(1)
print("ok: %s matches the headers" % inc)
