#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
"""ppc-merge-after-link.py <build directory>

A link writes a fat file without its ppc slice, so building that target alone has to merge the slice
again. For every merge of ppc-slices.manifest, build.ninja must run merge-slice on the fat file twice:
at the end of its link and in the merge step of its own.
"""
import collections
import pathlib
import re
import sys

build = pathlib.Path(sys.argv[1])
fats = [line.split("|")[0] for line in (build / "ppc-slices.manifest").read_text().splitlines() if line]
merges = collections.Counter()
with open(build / "build.ninja", errors="surrogateescape") as ninja:
    for line in ninja:
        if "merge-slice.cmake" in line:
            # a path with a space is quoted as a whole: "-DFAT=..."
            merges.update(a or b for a, b in re.findall(r'"-DFAT=([^"]+)"|-DFAT=([^\s"\']+)', line))

missing = [fat for fat in fats if merges[fat] < 2]
for fat in missing:
    print(f"ppc-merge-after-link: {fat} is merged {merges[fat]} time(s); its link does not end with the merge")
if not fats:
    sys.exit("ppc-merge-after-link: the manifest has no merge")
if missing:
    sys.exit(1)
print(f"ppc-merge-after-link: {len(fats)} links end with the merge")
