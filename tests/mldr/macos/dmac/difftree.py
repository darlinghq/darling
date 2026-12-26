#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Lists the file tree under DIR, one line per entry sorted by path: path, type, permission bits, then for a file
its size and sha256, for a symlink its target. Directory sizes and all times are left out: they differ between
two runs that did the same thing. Usage: difftree.py DIR (python3 -I)"""
import hashlib, os, stat, sys

root = sys.argv[1]
rows = []
def walk_error(e):
    raise e  # an unreadable directory: fail, never list it as empty
for d, dirs, files in os.walk(root, onerror=walk_error):
    for n in dirs + files:
        p = os.path.join(d, n)
        st = os.lstat(p)
        rel = os.path.relpath(p, root)
        perm = "%04o" % stat.S_IMODE(st.st_mode)
        if stat.S_ISLNK(st.st_mode):
            rows.append("%s\tlink\t%s\t%s" % (rel, perm, os.readlink(p)))
        elif stat.S_ISDIR(st.st_mode):
            rows.append("%s\tdir\t%s" % (rel, perm))
        elif stat.S_ISREG(st.st_mode):
            h = hashlib.sha256()
            try:
                with open(p, "rb") as f:
                    for b in iter(lambda: f.read(1 << 20), b""):
                        h.update(b)
                digest = h.hexdigest()
            except PermissionError:
                digest = "unreadable"  # still listed with its size and mode, so the trees can still differ
            rows.append("%s\tfile\t%s\t%d\t%s" % (rel, perm, st.st_size, digest))
        else:
            rows.append("%s\tother %o\t%s" % (rel, stat.S_IFMT(st.st_mode), perm))
for r in sorted(rows):
    print(r)
