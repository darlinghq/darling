#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""cfm_callbacks.inc is what coverage.py writes from the headers: regenerates it and compares.
Usage: check_callbacks_fresh.py cfm_callbacks.inc header-root...
Exit 77 (skipped) when a header root is missing, which a tree without the libc, libpthread and xnu submodules does not
have; the checked-in file was made with all of them, so the test cannot check it without them."""
import importlib.util
import os
import sys

sys.dont_write_bytecode = True
here = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("coverage_tool", os.path.join(here, "coverage.py"))
cov = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cov)

inc, roots = sys.argv[1], sys.argv[2:]
missing = [r for r in roots if not os.path.exists(r)]
if missing:
    print("SKIP: no header root %s: initialise the submodules (libc, libpthread, xnu)" % missing[0])
    sys.exit(77)
index = cov.HeaderIndex()
for root in roots:
    index.scan_tree(root, cov.owner_of_header)
want = cov.emit_callback_params(index)
have = open(inc).read()
if want != have:
    wl, hl = want.splitlines(), have.splitlines()
    gone = [l for l in hl if l not in wl][:3]
    new = [l for l in wl if l not in hl][:3]
    print("FAIL: %s is out of date; regenerate it with coverage.py --emit-callback-params.\n  only in the file: %s\n  only in the headers: %s" % (inc, gone, new))
    sys.exit(1)
print("ok: %s matches the headers" % inc)
