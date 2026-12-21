# Copyright (C) 2026 Lubos Dolezel
# SPDX-License-Identifier: GPL-3.0-or-later
#
# sanitize-objc.py must reach files behind symlinked directories (framework-include is a tree of them)
# and must fail when it copies nothing. Usage: python3 sanitize-objc-symlinks.py <path to sanitize-objc.py>
import os, subprocess, sys, tempfile

script = os.path.abspath(sys.argv[1])
with tempfile.TemporaryDirectory() as tmp:
    headers = os.path.join(tmp, "real", "Headers")
    os.makedirs(headers)
    with open(os.path.join(headers, "A.h"), "w") as f:
        f.write("@class NSArray<ObjectType>;\n")
    src, dst = os.path.join(tmp, "src"), os.path.join(tmp, "dst")
    os.makedirs(src)
    os.symlink(headers, os.path.join(src, "Fw"))
    r = subprocess.run([sys.executable, "-I", script, src, dst], capture_output=True, text=True)
    out = os.path.join(dst, "Fw", "A.h")
    if r.returncode != 0 or not os.path.isfile(out):
        sys.exit("FAIL: header behind a symlinked directory was not mirrored (rc=%d, %s)" % (r.returncode, r.stderr))
    got = open(out).read()
    if got != "@class NSArray;\n":
        sys.exit("FAIL: header not sanitized: %r" % got)
    empty = os.path.join(tmp, "empty")
    os.makedirs(empty)
    r = subprocess.run([sys.executable, "-I", script, empty, os.path.join(tmp, "dst2")], capture_output=True, text=True)
    if r.returncode == 0 or empty not in r.stderr:
        sys.exit("FAIL: copying nothing must exit non-zero naming the source (rc=%d, %r)" % (r.returncode, r.stderr))

    # dangling file and directory links (unpopulated submodules): skipped, the rest mirrored, stale copies pruned
    src2, dst2 = os.path.join(tmp, "src2"), os.path.join(tmp, "dst3")
    os.makedirs(src2)
    os.symlink(headers, os.path.join(src2, "Fw"))
    os.symlink(os.path.join(tmp, "missing.h"), os.path.join(src2, "Gone.h"))
    os.symlink(os.path.join(tmp, "missing-dir"), os.path.join(src2, "GoneDir"))
    os.makedirs(os.path.join(dst2, "Old"))
    stale = os.path.join(dst2, "Old", "Stale.h")
    open(stale, "w").close()
    r = subprocess.run([sys.executable, "-I", script, src2, dst2], capture_output=True, text=True)
    if r.returncode != 0 or not os.path.isfile(os.path.join(dst2, "Fw", "A.h")):
        sys.exit("FAIL: dangling links broke the mirror (rc=%d, %s)" % (r.returncode, r.stderr))
    if "dangling" not in r.stderr or os.path.exists(stale):
        sys.exit("FAIL: dangling links not reported or stale copy not pruned (%r)" % r.stderr)
    # only dangling links: nothing copied, still pruned, exit non-zero
    src3, dst4 = os.path.join(tmp, "src3"), os.path.join(tmp, "dst4")
    os.makedirs(src3)
    os.symlink(os.path.join(tmp, "missing.h"), os.path.join(src3, "Gone.h"))
    os.makedirs(dst4)
    stale = os.path.join(dst4, "Stale.h")
    open(stale, "w").close()
    r = subprocess.run([sys.executable, "-I", script, src3, dst4], capture_output=True, text=True)
    if r.returncode == 0 or os.path.exists(stale):
        sys.exit("FAIL: all-dangling tree must exit non-zero and still prune (rc=%d)" % r.returncode)
    # a link to an ancestor must not duplicate the tree
    src4, dst5 = os.path.join(tmp, "src4"), os.path.join(tmp, "dst5")
    os.makedirs(os.path.join(src4, "sub"))
    open(os.path.join(src4, "sub", "B.h"), "w").close()
    os.symlink(src4, os.path.join(src4, "sub", "loop"))
    r = subprocess.run([sys.executable, "-I", script, src4, dst5], capture_output=True, text=True)
    copies = [os.path.join(d, f) for d, _, fs in os.walk(dst5) for f in fs]
    if r.returncode != 0 or len(copies) != 1:
        sys.exit("FAIL: symlink loop duplicated files: %r (rc=%d)" % (copies, r.returncode))
print("ok")
