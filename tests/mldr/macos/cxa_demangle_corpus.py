#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Extract the mangled inputs of LLVM's libcxxabi test_demangle.pass.cpp into a C include (verbatim string literals, deduplicated)."""
import re
import sys

src, out = sys.argv[1], sys.argv[2]
# Names the live macOS libc++abi (newer than the pinned LLVM) demangles differently from upstream's own expectations: the
# template parameter object string literal, and the upstream "xfail" that Apple's demangler now accepts.
HOST_SKEW = (
    '"_ZTAXtl1StlA32_cLc104ELc101ELc108ELc108ELc111ELc32ELc119ELc111ELc114ELc108ELc100EEEE"',
    '"_ZN5test11bIsEEDTcp3foocvT__EEES1_"',
)
lit = r'"(?:[^"\\]|\\.)*"'
pair = re.compile(r'^\s*\{(' + lit + r')(?:,\s*(?:"|\{|$)|\s*$)')
cont = re.compile(r'^\s*(' + lit + r')\s*(,?)\s*$')
single = re.compile(r'^\s*(' + lit + r'),?\s*(?://.*)?$')
names, seen, region = [], set(), None
lines = open(src, encoding="utf-8", errors="surrogateescape").read().split("\n")
idx = 0
while idx < len(lines):
    line = lines[idx]
    idx += 1
    if line.startswith("const char* cases[][2]"):
        region = "pair"
    elif line.startswith("const char* invalid_cases[]") or line.startswith("const char *xfail_cases[]"):
        region = "single"
    elif line.startswith("} fp_literal_cases[]"):
        region = "pair"
    elif line.startswith("}"):
        region = None
    m = (pair if region == "pair" else single).match(line) if region else None
    if not m:
        continue
    name = m.group(1)
    # a name split over adjacent string literals: join them
    if region == "pair" and not re.match(r'^\s*\{' + lit + r',', line):
        while idx < len(lines):
            c = cont.match(lines[idx])
            idx += 1
            if not c:
                break
            name = name[:-1] + c.group(1)[1:]
            if c.group(2):
                break
    if name not in seen:
        seen.add(name)
        names.append(name)
missing = [n for n in HOST_SKEW if n not in seen]
if missing:
    sys.exit("host-skew names not in the corpus: %s" % missing)
names = [n for n in names if n not in HOST_SKEW]
if len(names) < 1000:
    sys.exit("corpus extraction found only %d names in %s" % (len(names), src))
with open(out, "w", encoding="ascii") as f:
    f.write("static const char *const corpus[] = {\n")
    for n in names:
        f.write("\t%s,\n" % n)
    f.write("};\n")
print(len(names), len(HOST_SKEW))
