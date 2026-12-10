#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Compiles the .r sources of ClassicSystem.rsrc into a resource file (a resource fork kept as a plain file, which
FSOpenResourceFile reads from the data fork).

usage: rsrc_compile.py OUT SOURCE.r ...

Only the subset of the Rez language that these sources use is understood:

  data 'TYPE' (ID [, "name"] [, attribute ...]) { $"hex digits" ... };

with // and /* */ comments. ID is a decimal number (it may be negative), the attributes are the Rez names purgeable, locked,
sysheap, preload, protected and changed (none is used today: the resources have attribute 0). Anything else stops the
compiler with a message naming the file and line; it never guesses.

The output format is Inside Macintosh Volume I, The Resource Manager, "Format of a Resource File", pp. I-128 to I-130: a
256-byte header, the data (each resource a 4-byte length and its bytes), then the map. Resources are written in the order of
the sources, so the output is the same on every run.
"""
import re
import struct
import sys

ATTRIBUTES = {"sysheap": 0x40, "purgeable": 0x20, "locked": 0x10, "protected": 0x08, "preload": 0x04, "changed": 0x02}


class RezError(Exception):
    pass


def tokenize(text, name):
    """Yields (kind, value, line). kinds: word, int, str, char4, hex, punct."""
    i, line, n = 0, 1, len(text)

    def fail(msg):
        raise RezError("%s:%d: %s" % (name, line, msg))

    while i < n:
        c = text[i]
        if c == "\n":
            line += 1
            i += 1
        elif c in " \t\r":
            i += 1
        elif text.startswith("//", i):
            while i < n and text[i] != "\n":
                i += 1
        elif text.startswith("/*", i):
            end = text.find("*/", i + 2)
            if end < 0:
                fail("unterminated comment")
            line += text.count("\n", i, end)
            i = end + 2
        elif text.startswith('$"', i):
            end = text.find('"', i + 2)
            if end < 0:
                fail("unterminated hex string")
            body = text[i + 2:end]
            if re.search(r"[^0-9A-Fa-f \t]", body):
                fail("a hex string holds only hex digits and spaces")
            digits = re.sub(r"[ \t]", "", body)
            if len(digits) % 2:
                fail("a hex string needs an even number of digits")
            yield ("hex", bytes.fromhex(digits), line)
            i = end + 1
        elif c == '"':
            end = text.find('"', i + 1)
            if end < 0 or "\n" in text[i:end]:
                fail("unterminated string")
            yield ("str", text[i + 1:end], line)
            i = end + 1
        elif c == "'":
            end = text.find("'", i + 1)
            if end != i + 5:
                fail("a type is four characters in single quotes")
            yield ("char4", text[i + 1:end], line)
            i = end + 1
        elif c.isdigit() or (c == "-" and i + 1 < n and text[i + 1].isdigit()):
            m = re.compile(r"-?\d+").match(text, i)
            yield ("int", int(m.group()), line)
            i = m.end()
        elif c.isalpha() or c == "_":
            m = re.compile(r"[A-Za-z_][A-Za-z_0-9]*").match(text, i)
            yield ("word", m.group(), line)
            i = m.end()
        elif c in "(){},;":
            yield ("punct", c, line)
            i += 1
        else:
            fail("unexpected character %r" % c)


def parse(text, name, seen):
    toks = list(tokenize(text, name))
    pos = 0
    out = []

    def peek():
        return toks[pos] if pos < len(toks) else ("eof", None, toks[-1][2] if toks else 1)

    def take(kind, value=None):
        nonlocal pos
        k, v, line = peek()
        if k != kind or (value is not None and v != value):
            raise RezError("%s:%d: expected %s, found %s" % (name, line, value or kind, v if v is not None else "end of file"))
        pos += 1
        return v

    while peek()[0] != "eof":
        take("word", "data")
        rtype = take("char4")
        take("punct", "(")
        rid = take("int")
        if not -32768 <= rid <= 32767:
            raise RezError("%s:%d: the ID %d does not fit a resource ID" % (name, peek()[2], rid))
        rname, attrs = None, 0
        while peek() == ("punct", ",", peek()[2]):
            take("punct", ",")
            if peek()[0] == "str":
                rname = take("str")
            else:
                word = take("word")
                if word not in ATTRIBUTES:
                    raise RezError("%s:%d: unknown attribute %s" % (name, peek()[2], word))
                attrs |= ATTRIBUTES[word]
        take("punct", ")")
        take("punct", "{")
        body = b""
        while peek()[0] == "hex":
            body += take("hex")
        take("punct", "}")
        take("punct", ";")
        if rname is not None and len(rname.encode("mac_roman")) > 255:
            raise RezError("%s: the name of %s %d is longer than 255 bytes" % (name, rtype, rid))
        key = (rtype, rid)
        if key in seen:
            raise RezError("%s: %r %d is defined twice (first in %s)" % (name, rtype, rid, seen[key]))
        seen[key] = name
        out.append((rtype.encode("mac_roman"), rid, rname, attrs, body))
    return out


def build(resources):
    types = []
    for rtype, _, _, _, _ in resources:
        if rtype not in types:
            types.append(rtype)
    data = b""
    offsets = {}
    for rtype, rid, _, _, body in resources:
        offsets[(rtype, rid)] = len(data)
        data += struct.pack(">I", len(body)) + body
    names = b""
    name_offsets = {}
    for rtype, rid, rname, _, _ in resources:
        if rname is not None:
            raw = rname.encode("mac_roman")
            name_offsets[(rtype, rid)] = len(names)
            names += bytes([len(raw)]) + raw
    type_list_len = 2 + 8 * len(types)
    refs = b""
    entries = b""
    for t in types:
        mine = [r for r in resources if r[0] == t]
        entries += struct.pack(">4sHH", t, len(mine) - 1, type_list_len + len(refs))
        for rtype, rid, _, attrs, _ in mine:
            refs += struct.pack(">hHI", rid, name_offsets.get((rtype, rid), 0xFFFF), (attrs << 24) | offsets[(rtype, rid)])
            refs += bytes(4)
    type_list = struct.pack(">H", len(types) - 1) + entries + refs
    map_head = 28
    map_len = map_head + len(type_list) + len(names)
    header = struct.pack(">4I", 256, 256 + len(data), len(data), map_len)
    rmap = header + bytes(4) + bytes(2) + bytes(2) + struct.pack(">HH", map_head, map_head + len(type_list)) + type_list + names
    return header + bytes(240) + data + rmap


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 2
    resources = []
    seen = {}
    try:
        for path in argv[2:]:
            with open(path, encoding="utf-8") as f:
                resources += parse(f.read(), path, seen)
        blob = build(resources)
    except RezError as e:
        print("rsrc_compile: %s" % e, file=sys.stderr)
        return 1
    with open(argv[1], "wb") as f:
        f.write(blob)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
