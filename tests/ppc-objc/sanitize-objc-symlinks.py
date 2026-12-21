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
print("ok")
