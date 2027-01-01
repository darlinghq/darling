#!/usr/bin/python3 -I
# SPDX-License-Identifier: GPL-3.0-only
# check_exports.py LIBDIR SPEC...: each library that stubgen.py built from a spec into LIBDIR must export exactly what the spec and its names list (next to the spec,
# <spec>.names) say, no constant may be code (nm type T for a data kind or for a k-name), and a spec that claims names must not come out empty. Exit 1 on the first difference, with the names that differ.
import os, re, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import stubgen

libdir = sys.argv[1]
bad = 0
for sp in sys.argv[2:]:
    spec = stubgen.read_spec(sp)
    known = stubgen.read_names(os.path.splitext(sp)[0] + ".names")
    add = stubgen.extras(spec, known)
    import tempfile
    with tempfile.TemporaryDirectory() as w:
        _, want = stubgen.emit(spec, add, w)
    name = spec["name"]
    path = libdir + ("/%s.framework/Versions/A/%s" % (name, name) if ".framework/" in spec["install"] else "/%s.dylib" % name)
    if not os.path.exists(path):
        print("FAIL %s: %s was not built" % (name, path)); bad += 1; continue
    out = subprocess.run(["nm", "-gU", path], capture_output=True, text=True).stdout
    have = {l.split()[-1] for l in out.splitlines() if l.strip()}
    types = {l.split()[-1]: l.split()[-2] for l in out.splitlines() if len(l.split()) >= 3}
    # a constant must not come out as code (a program that reads it would take machine code for its pointer): a name of a data kind must not be of nm type T,
    # and a function named like a constant (k and a capital) is a missing rule in the spec
    kinds = {("_" + s): k for k, s, _ in list(spec["entries"]) + list(add)}
    wrong = sorted(n for n, ty in types.items() if ty in ("T", "t") and (kinds.get(n) in ("object", "string", "cptr", "data", "value") or re.match(r"__?k[A-Z]", n)))
    if wrong:
        print("FAIL %s: names that look or are declared as data but are code (add a rule or a data line): %s" % (name, wrong[:8])); bad += 1; continue
    want = set(want)
    if spec.get("claims") and not want and not spec.get("loadonly"):
        print("FAIL %s: claims names and exports nothing" % name); bad += 1; continue
    if have != want:
        print("FAIL %s: exports differ; missing %s; extra %s" % (name, sorted(want - have)[:8], sorted(have - want)[:8])); bad += 1; continue
    print("ok   %-24s %3d exports%s" % (name, len(have), "  (load only)" if spec.get("loadonly") else "  (umbrella)" if not have and spec.get("reexport") else ""))
sys.exit(1 if bad else 0)
