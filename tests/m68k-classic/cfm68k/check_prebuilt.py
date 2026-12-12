#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Drift guard for prebuilt/: the committed .bin files are what CI's engine tests load, because CI has no m68k-elf
toolchain. prebuilt/SOURCES.sha256 holds the sha256 of every 68k source they come from and of each .bin itself, so
editing a source without running `build.sh --update-prebuilt`, or hand-editing a .bin, fails here.

usage: check_prebuilt.py     exit 0 when every recorded hash matches
"""
import hashlib
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
LIST = os.path.join(HERE, "prebuilt", "SOURCES.sha256")
SOURCES = ("segloader.s", "code0.s", "seg1.s", "seg2.s", "cfm68k.inc")
BINS = tuple("prebuilt/%s.bin" % n for n in ("segloader", "code0", "seg1", "seg2"))


def main():
    try:
        with open(LIST) as f:
            rows = [ln.split() for ln in f if ln.strip()]
    except OSError as e:
        print("check_prebuilt: cannot read %s: %s" % (LIST, e))
        return 1
    if any(len(r) != 2 for r in rows):
        print("check_prebuilt: %s is not 'sha256  path' lines" % LIST)
        return 1
    recorded = {path: digest for digest, path in rows}
    bad = []
    for path in SOURCES + BINS:
        if path not in recorded:
            bad.append("%s: no recorded hash" % path)
            continue
        try:
            with open(os.path.join(HERE, path), "rb") as f:
                actual = hashlib.sha256(f.read()).hexdigest()
        except OSError as e:
            bad.append("%s: %s" % (path, e))
            continue
        if actual != recorded[path]:
            bad.append("%s: sha256 differs from prebuilt/SOURCES.sha256" % path)
    for path in sorted(set(recorded) - set(SOURCES + BINS)):
        bad.append("%s: recorded but not checked" % path)
    for b in bad:
        print("check_prebuilt:", b)
    if bad:
        print("check_prebuilt: run tests/m68k-classic/cfm68k/build.sh --update-prebuilt and commit prebuilt/")
        return 1
    return 0


sys.exit(main())
