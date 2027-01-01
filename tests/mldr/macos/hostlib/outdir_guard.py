# SPDX-License-Identifier: GPL-3.0-only
"""outdir_guard.py OUTDIR DIR...: exit 1 if OUTDIR is one of the folders DIR or lies inside one (also a folder that does not
exist yet), else 0. The folders are compared with os.path.samefile, so a link, a relative path, and another spelling in upper or
lower case of the same folder are all found (realpath keeps the spelling as typed, a text comparison of it would not)."""
import os, sys

out, dirs = sys.argv[1], [d for d in sys.argv[2:] if os.path.isdir(d)]

def chain(p):
    while True:
        yield p
        q = os.path.dirname(p)
        if q == p:
            return
        p = q

for start in {os.path.abspath(out), os.path.realpath(out)}:
    for a in chain(start):
        if os.path.exists(a) and any(os.path.samefile(a, d) for d in dirs):
            sys.exit(1)
