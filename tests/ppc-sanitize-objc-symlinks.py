# Copyright (C) 2026 Lubos Dolezel
# SPDX-License-Identifier: GPL-3.0-or-later
#
# sanitize-objc.py must reach files behind symlinked directories (framework-include is a tree of them)
# and must fail when it copies nothing. Usage: python3 ppc-sanitize-objc-symlinks.py <path to sanitize-objc.py>
import os, shutil, subprocess, sys, tempfile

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
    with open(out, encoding="utf-8") as fh:
        got = fh.read()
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
    if "PARTIAL" not in r.stderr or os.path.exists(stale):
        sys.exit("FAIL: dangling links not reported or stale copy not pruned (%r)" % r.stderr)
    # an all-dangling or empty source copies nothing and must delete nothing under dst
    src3, dst4 = os.path.join(tmp, "src3"), os.path.join(tmp, "dst4")
    os.makedirs(src3)
    os.symlink(os.path.join(tmp, "missing.h"), os.path.join(src3, "Gone.h"))
    os.makedirs(dst4)
    keep = os.path.join(dst4, "Keep.h")
    open(keep, "w").close()
    for source in (src3, empty):
        r = subprocess.run([sys.executable, "-I", script, source, dst4], capture_output=True, text=True)
        if r.returncode == 0 or not os.path.exists(keep):
            sys.exit("FAIL: nothing copied must exit non-zero and delete nothing (rc=%d)" % r.returncode)
    # reversed arguments: the tree with the code is dst
    r = subprocess.run([sys.executable, "-I", script, empty, src], capture_output=True, text=True)
    if r.returncode == 0 or not os.path.exists(os.path.join(headers, "A.h")):
        sys.exit("FAIL: reversed arguments destroyed the source tree")
    # a link to an ancestor, a pair of sibling links, and a link to / must not duplicate or escape
    src4, dst5 = os.path.join(tmp, "src4"), os.path.join(tmp, "dst5")
    os.makedirs(os.path.join(src4, "sub"))
    open(os.path.join(src4, "sub", "B.h"), "w").close()
    os.symlink(src4, os.path.join(src4, "sub", "loop"))
    os.makedirs(os.path.join(src4, "a"))
    os.makedirs(os.path.join(src4, "b"))
    os.symlink(os.path.join(src4, "b"), os.path.join(src4, "a", "toB"))
    os.symlink(os.path.join(src4, "a"), os.path.join(src4, "b", "toA"))
    os.symlink("/", os.path.join(src4, "root"))
    r = subprocess.run([sys.executable, "-I", script, src4, dst5], capture_output=True, text=True, timeout=60)
    copies = sorted(os.path.relpath(os.path.join(d, f), dst5) for d, _, fs in os.walk(dst5) for f in fs)
    if r.returncode != 0 or copies != ["sub/B.h"]:
        sys.exit("FAIL: symlink loops duplicated files: %r (rc=%d)" % (copies, r.returncode))
    # two links to one directory are both mirrored: that is not a loop
    src5, dst6 = os.path.join(tmp, "src5"), os.path.join(tmp, "dst6")
    os.makedirs(src5)
    os.symlink(headers, os.path.join(src5, "One"))
    os.symlink(headers, os.path.join(src5, "Two"))
    subprocess.run([sys.executable, "-I", script, src5, dst6], capture_output=True, text=True)
    if not (os.path.isfile(os.path.join(dst6, "One", "A.h")) and os.path.isfile(os.path.join(dst6, "Two", "A.h"))):
        sys.exit("FAIL: two links to one directory must both be mirrored")
    # an unreadable file is skipped, not fatal
    if os.getuid() != 0:
        src6, dst7 = os.path.join(tmp, "src6"), os.path.join(tmp, "dst7")
        os.makedirs(src6)
        shutil.copy(os.path.join(headers, "A.h"), os.path.join(src6, "Ok.h"))
        locked = os.path.join(src6, "Locked.h")
        open(locked, "w").close()
        os.chmod(locked, 0)
        os.makedirs(os.path.join(src6, "Locked"))
        os.chmod(os.path.join(src6, "Locked"), 0)
        r = subprocess.run([sys.executable, "-I", script, src6, dst7], capture_output=True, text=True)
        if r.returncode != 0 or "PARTIAL" not in r.stderr or "cannot read" not in r.stderr or not os.path.isfile(os.path.join(dst7, "Ok.h")):
            sys.exit("FAIL: unreadable file must be skipped and reported (rc=%d, %r)" % (r.returncode, r.stderr))
print("ok")
