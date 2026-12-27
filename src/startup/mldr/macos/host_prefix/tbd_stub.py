#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""tbd_stub.py IN.tbd OUT.tbd: copies a libSystem link stub and adds dyld_stub_binder to the export list when it is missing.

The x86_64 stub lists every export but that one; ld64 wants it to link a dylib. The install name is unchanged.
"""
import re, sys

text = open(sys.argv[1], encoding="utf-8").read()
if not re.search(r"symbols:\s*\[\s*dyld_stub_binder\b", text):
    text, n = re.subn(r"symbols:(\s*)\[", r"symbols:\1[ dyld_stub_binder,", text, count=1)
    if n != 1:
        sys.exit("tbd_stub: no symbols list in %s" % sys.argv[1])
open(sys.argv[2], "w", encoding="utf-8").write(text)
