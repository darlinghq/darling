# SPDX-License-Identifier: GPL-3.0-only
# Prints the exported symbols of a libSystem .tbd, one per line: the single source of the dylib's export list.
import re, sys
t = open(sys.argv[1]).read()
m = re.search(r"symbols:\s*\[(.*?)\]", t, re.S)
print("\n".join(s.strip() for s in m.group(1).replace("\n", " ").split(",") if s.strip()))
