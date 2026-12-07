#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
# SPDX-License-Identifier: GPL-3.0-or-later
"""The objects of a fat framework depend on the private headers that sit next to their sources.

With several -arch options the compiler keeps the header list of the last slice only, and a 32-bit-only source includes its private
headers for the 32-bit slice alone. Usage: fat-header-dependencies.py <build dir> (a configured ninja build tree).
The QD framework is the case that showed it: its objects must list QDPortPrivate.h as an input.
"""
import subprocess
import sys

build = sys.argv[1] if len(sys.argv) > 1 else "build"
objects = [
    "src/frameworks/ApplicationServices/QD/CMakeFiles/QD.dir/src/QDText.c.o",
    "src/frameworks/ApplicationServices/QD/CMakeFiles/QD.dir/src/QDDrawing.c.o",
    "src/frameworks/ApplicationServices/QD/CMakeFiles/QD.dir/src/QDPortState.c.o",
]
failed = 0
for obj in objects:
    out = subprocess.run(["ninja", "-C", build, "-t", "query", obj], capture_output=True, text=True).stdout
    if "QDPortPrivate.h" not in out:
        print("FAIL: %s does not depend on QDPortPrivate.h" % obj)
        failed += 1
print("FAIL" if failed else "PASS")
sys.exit(1 if failed else 0)
