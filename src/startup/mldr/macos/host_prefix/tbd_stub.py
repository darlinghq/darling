#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""tbd_stub.py IN.tbd OUT.tbd: copies a libSystem link stub and adds dyld_stub_binder to the export list when it is missing.

The x86_64 stub lists every export but that one; ld64 wants it to link a dylib. The install name is unchanged.
"""
import re, sys

text = open(sys.argv[1], encoding="utf-8").read()
m = re.search(r"symbols:(\s*)\[([^\]]*)\]", text)
if not m:
    sys.exit("tbd_stub: no symbols list in %s" % sys.argv[1])
if not re.search(r"\bdyld_stub_binder\b", m.group(2)):
    sep = "," if m.group(2).strip() else ""
    text = text[:m.start()] + "symbols:%s[ dyld_stub_binder%s%s]" % (m.group(1), sep, m.group(2)) + text[m.end():]
open(sys.argv[2], "w", encoding="utf-8").write(text)
