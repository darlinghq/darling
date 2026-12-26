#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Copy the gui sources (*.h, *.m, *.c) to DST, then in FILE replace each OLD (exactly one occurrence) by its NEW.
Usage (python3 -I): mutate.py SRC_DIR DST_DIR FILE OLD NEW [OLD NEW]"""
import os
import shutil
import sys

src, dst, name = sys.argv[1:4]
pairs = sys.argv[4:]
os.makedirs(dst, exist_ok=True)
for f in sorted(os.listdir(src)):
    if f.endswith((".h", ".m", ".c")):
            shutil.copy(os.path.join(src, f), os.path.join(dst, f))
path = os.path.join(dst, name)
text = open(path).read()
for old, new in zip(pairs[::2], pairs[1::2]):
    if text.count(old) != 1:
        sys.exit("mutation target occurs %d times in %s: %r" % (text.count(old), name, old))
    text = text.replace(old, new)
open(path, "w").write(text)
