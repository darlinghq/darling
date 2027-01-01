#!/usr/bin/python3 -I
# SPDX-License-Identifier: GPL-3.0-only
# usage: mk_tbd.py INSTALL_NAME OUT.tbd SYMBOL...   A link-only .tbd (v4, arm64-macos) from exported names, for a dylib that does not exist yet.
import sys
inst, out, syms = sys.argv[1], sys.argv[2], sorted(set(sys.argv[3:]))
with open(out, "w") as f:
    f.write("--- !tapi-tbd\n# Link-time stub written from exported names (the dylib is not built yet); the launcher maps the real one.\n")
    f.write("tbd-version:     4\ntargets:         [ arm64-macos ]\ninstall-name:    '%s'\ncurrent-version: 1\nexports:\n  - targets:         [ arm64-macos ]\n    symbols:         [ " % inst)
    f.write(", ".join(syms) + " ]\n...\n")
