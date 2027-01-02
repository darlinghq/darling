#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Writes a Mac OS resource file (a resource fork stored as a plain file, the application's <name>.rsrc sidecar) from a list of
resources, where Rez is not available. Format: Inside Macintosh: More Macintosh Toolbox, "Resource Manager", "Format of a
Resource File": a 16-byte header, the resource data (each a 4-byte length and its bytes), then the map (a copy of the header,
the next-map handle, file reference and attribute words, the offsets of the type list and the name list, the type list and
the reference lists).

  mkrsrc.py OUT TYPE:ID[:ATTRS[:NAME]]=FILE ... TYPE is four characters (use _ for a trailing space), ID a decimal number,
                                                ATTRS a number (0x20 is resPurgeable, 0x04 resLocked) or nothing, NAME the
                                                resource's name, FILE the data
  mkrsrc.py OUT 'STR :128=hex:0A48656C6C6F'     a resource from hex bytes instead of a file
"""
import struct
import sys


def parse_spec(spec):
    head, _, src = spec.partition("=")
    parts = head.split(":")
    rtype = parts[0].replace("_", " ").encode("mac_roman")
    if len(rtype) != 4:
        raise SystemExit("resource type must be four characters: %r" % parts[0])
    rid = int(parts[1])
    attrs = int(parts[2], 0) if len(parts) > 2 and parts[2] else 0
    name = parts[3].encode("mac_roman") if len(parts) > 3 else b""
    if src.startswith("hex:"):
        data = bytes.fromhex(src[4:])
    else:
        with open(src, "rb") as f:
            data = f.read()
    return rtype, rid, attrs, data, name


def build(resources):
    types = []
    for r in resources:
        if r[0] not in types:
            types.append(r[0])
    data = b""
    offsets = {}
    for rtype, rid, attrs, d, _ in resources:
        offsets[(rtype, rid)] = len(data)
        data += struct.pack(">I", len(d)) + d
        data += b"\0" * (-len(data) % 2)
    ntypes = len(types)
    type_list_len = 2 + 8 * ntypes
    refs = b""
    entries = b""
    names = b""
    for t in types:
        mine = [r for r in resources if r[0] == t]
        entries += struct.pack(">4sHH", t, len(mine) - 1, type_list_len + len(refs))
        for rtype, rid, attrs, d, name in mine:
            refs += struct.pack(">hHI", rid, len(names) if name else 0xFFFF, (attrs << 24) | offsets[(rtype, rid)]) + b"\0\0\0\0"
            if name:
                names += struct.pack(">B", len(name)) + name
    type_list = struct.pack(">H", ntypes - 1) + entries + refs
    map_head = 28
    names_off = map_head + len(type_list)
    rmap_len = map_head + len(type_list) + len(names)
    header = struct.pack(">4I", 256, 256 + len(data), len(data), rmap_len)
    rmap = header + b"\0" * 4 + b"\0" * 2 + b"\0" * 2 + struct.pack(">HH", map_head, names_off) + type_list + names
    return header + b"\0" * 240 + data + rmap


def main(argv):
    if len(argv) < 3:
        raise SystemExit(__doc__)
    out = build([parse_spec(s) for s in argv[2:]])
    with open(argv[1], "wb") as f:
        f.write(out)


if __name__ == "__main__":
    main(sys.argv)
