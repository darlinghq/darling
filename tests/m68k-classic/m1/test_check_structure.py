#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Mutation test of check_structure.py: the built resource fork passes, and each deliberate corruption of it fails.

usage: test_check_structure.py M1.rsrc
Prints only failures; exit 1 if the unmodified file fails or any mutation passes (or fails for another reason).
"""
import importlib.util
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("check_structure", os.path.join(HERE, "check_structure.py"))
cs = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cs)

blob = open(sys.argv[1], "rb").read()
res = cs.parse_rsrc(blob)
base = {k: v[0] for k, v in res.items()}  # file offset of each resource's data


def find_in(rtype, rid, pattern):
    off = res[(rtype, rid)][1].find(pattern)
    assert off >= 0, "%r not found in %s %d" % (pattern, rtype, rid)
    return off


def patch(key, at, new):
    return (base[key] + at, new)


JSR_TO_SEG2 = struct.pack(">Hh", cs.JSR_D16_A5, 32 + 1 * 8 + 2)
MUTATIONS = [
    # (name, patches [(file offset, bytes)], text the failure must contain)
    ("JT entry 1 offset past its segment", [patch(("CODE", 0), 16 + 8, b"\x0f\xfe")], "not an even offset inside"),
    ("JT entry 1 offset off the routine", [patch(("CODE", 0), 16 + 8, b"\x00\x02")], "the routine starts"),
    ("JT entry 1 offset counts the header", [patch(("CODE", 0), 16 + 8, b"\x00\x04")], "the routine starts"),
    ("JT entry 1 offset odd", [patch(("CODE", 0), 16 + 8, b"\x00\x01")], "not an even offset inside"),
    ("JT entry 1 names segment 3", [patch(("CODE", 0), 16 + 8 + 4, b"\x00\x03")], "serve segments"),
    ("JT entry 2 names a missing segment", [patch(("CODE", 0), 16 + 16 + 4, b"\x00\x09")], "not CODE 1..3"),
    ("JT entry 0 not _LoadSeg", [patch(("CODE", 0), 16 + 6, b"\xa9\xf4")], "expected _LoadSeg"),
    ("JT entry 0 not MOVE.W", [patch(("CODE", 0), 16 + 2, b"\x3f\x3d")], "MOVE.W"),
    ("CODE 0 jump table offset", [patch(("CODE", 0), 12, b"\x00\x00\x00\x30")], "application parameters"),
    ("CODE 0 jump table length", [patch(("CODE", 0), 8, b"\x00\x00\x00\x10")], "says the jump table is"),
    ("CODE 0 size above A5", [patch(("CODE", 0), 0, b"\x00\x00\x00\x30")], "size above A5"),
    ("CODE 0 size of globals", [patch(("CODE", 0), 4, b"\x00\x00\x00\x64")], "size of globals"),
    ("CODE 2 header count", [patch(("CODE", 2), 2, b"\x00\x02")], "header says"),
    ("CODE 3 header first entry", [patch(("CODE", 3), 0, b"\x00\x08")], "header says"),
    ("CODE 2 calls its own entry", [patch(("CODE", 2), 6, struct.pack(">h", 32 + 8 + 2))], "segment 3 entry"),
    ("CODE 2 calls a non-entry address", [patch(("CODE", 2), 6, struct.pack(">h", 32 + 8 + 3))], "not a jump table entry"),
    ("CODE 1 no longer calls segment 2",
     [patch(("CODE", 1), find_in("CODE", 1, JSR_TO_SEG2) + 2, struct.pack(">h", 32 + 2))], "into segment 2"),
    ("SIZE without is32BitCompatible", [patch(("SIZE", -1), 0, b"\x00\x00")], "is32BitCompatible"),
    ("SIZE with an extra flag", [patch(("SIZE", -1), 0, b"\x01\x80")], "is32BitCompatible only"),
    ("SIZE minimum above preferred", [patch(("SIZE", -1), 6, b"\x00\x30\x00\x00")], "min <= preferred"),
    ("STR 128 length byte", [patch(("STR ", 128), 0, b"\x0c")], "STR 128"),
    ("STR 128 text", [patch(("STR ", 128), 1, b"d")], "STR 128"),
    ("a resource type renamed", [(blob.rfind(b"SIZE"), b"SIZF")], "expected exactly"),
    ("map offset", [(4, struct.pack(">I", struct.unpack(">I", blob[4:8])[0] + 4))], "map offset"),
]

failed = 0
try:
    cs.check(res)
except cs.Fail as e:
    print("unmodified file fails: %s" % e)
    failed += 1

for name, patches, expect in MUTATIONS:
    mutated = bytearray(blob)
    for off, new in patches:
        assert mutated[off:off + len(new)] != new, "%s: the patch changes nothing" % name
        mutated[off:off + len(new)] = new
    try:
        cs.check(cs.parse_rsrc(bytes(mutated)))
    except cs.Fail as e:
        if expect not in str(e):
            print("mutation %r failed for another reason: %s" % (name, e))
            failed += 1
    else:
        print("mutation %r passed the check" % name)
        failed += 1

sys.exit(1 if failed else 0)
