#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""A PEF process reaches only the Carbon routines of cfm_toolbox_carbon_names (LaunchCFMApp/cfm_toolbox.c), which the host binds at
start; a routine that the classic layer asks for by name and the list lacks ends every PowerPC program with "Darling's Carbon has no <name>".
This checks that each HIToolbox routine (a "_HI..." name) that classic_toolbox.c, which serves the PowerPC programs' classic Toolbox calls,
passes to the name lookup as a string is in the list.
Usage: check_carbon_names.py cfm_toolbox.c classic_toolbox.c"""
import os
import re
import sys

toolbox, classic = sys.argv[1:3]
text = open(toolbox).read()
body = re.search(r"cfm_toolbox_carbon_names\[\]\s*=\s*\{(.*?)\n\};", text, re.S)
if not body:
    print("FAIL: no cfm_toolbox_carbon_names list in %s" % toolbox)
    sys.exit(1)
names = body.group(1)
# the packages' names are in files the list includes
for inc in re.findall(r"^#include \"([\w.]+)\"", names, re.M):
    names += open(os.path.join(os.path.dirname(toolbox), inc)).read()
listed = set(re.findall(r"\"(\w+)\"", re.sub(r"/\*.*?\*/|^#include.*?$", "", names, flags=re.S | re.M)))
wanted = sorted(set(re.findall(r"\"(_HI\w+)\"", open(classic).read())))
if not wanted:
    print("FAIL: no _HI name found in %s: the check looks at nothing" % classic)
    sys.exit(1)
missing = [n for n in wanted if n not in listed]
for n in missing:
    print("FAIL: %s is asked for by %s but is not in cfm_toolbox_carbon_names" % (n, classic))
if missing:
    sys.exit(1)
print("ok: %d _HI names of %s are in the list" % (len(wanted), classic))
