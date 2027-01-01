#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Writes one binary Info.plist for bundle.sh: bplist_gen.py CASE OUT (python3 -I). Good cases come from plistlib
(FMT_BINARY); the refusals are laid out by hand (magic, objects, offset table, trailer) and then corrupted."""
import plistlib, struct, sys

K = "CFBundleExecutable"

def s(text):
    """A string object: ASCII (0x5) when it is ASCII, else UTF-16BE (0x6); extended count from 15 units."""
    if text.isascii(): t, body, n = 0x50, text.encode(), len(text)
    else: t, body, n = 0x60, text.encode("utf-16-be"), len(text.encode("utf-16-be")) // 2
    return (bytes([t | n]) if n < 15 else bytes([t | 15, 0x10, n]) if n < 256 else bytes([t | 15, 0x11]) + struct.pack(">H", n)) + body

def raw16(units):
    n = len(units)
    return (bytes([0x60 | n]) if n < 15 else bytes([0x6F, 0x10, n])) + b"".join(struct.pack(">H", u) for u in units)

def dictobj(keys, vals, rsz=1):
    r = lambda i: i.to_bytes(rsz, "big")
    return bytes([0xD0 | len(keys)]) + b"".join(r(k) for k in keys) + b"".join(r(v) for v in vals)

def build(objs, top=0, osz=1, rsz=1, **over):
    """objs: raw objects; over: trailer fields (t_osz, t_rsz, nobj, top, tab) replaced after layout."""
    body, offs = b"bplist00", []
    for o in objs: offs.append(len(body)); body += o
    tab = len(body)
    body += b"".join(o.to_bytes(osz, "big") for o in offs)
    f = dict(t_osz=osz, t_rsz=rsz, nobj=len(objs), top=top, tab=tab); f.update(over)
    return body + b"\0" * 6 + bytes([f["t_osz"], f["t_rsz"]]) + struct.pack(">QQQ", f["nobj"], f["top"], f["tab"])

def one(name):
    """Objects 0 dict {K: name}, 1 key string, 2 value string."""
    return build([dictobj([1], [2]), s(K), name if isinstance(name, bytes) else s(name)])

def plist(d): return plistlib.dumps(d, fmt=plistlib.FMT_BINARY)
CASES = {
    "plain": lambda: plist({K: "tool"}),
    "utf16": lambda: plist({K: "caf\u00e9-\u20ac-\U0001f600"}),
    "longname": lambda: plist({K: "t" * 20}),      # count 15 or more: extended count
    "longname2": lambda: plist({K: "u" * 200}),
    "decoy": lambda: plist({"A": "x", K + "X": "decoy", "Sub": {K: "decoy"}, "L": [K, 1, True], "B": b"\0" * 20, K: "tool", "Z": 2.5}),
    "manykeys": lambda: plist({"k%03d" % i: i for i in range(300)} | {K: "tool"}),  # 2-byte references
    "utf16key": lambda: build([dictobj([1], [2]), raw16([ord(c) for c in K]), s("tool")]),
    "twice": lambda: build([dictobj([1, 1], [2, 2]), s(K), s("tool")]),
    "missing": lambda: plist({"CFBundleName": "x"}),
    "emptydict": lambda: plist({}),
    "notstring": lambda: plist({K: 7}),
    "notstring2": lambda: plist({K: ["tool"]}),
    "rootlist": lambda: plist([K, "tool"]),
    "rootstr": lambda: plist("tool"),
    "keyint": lambda: build([dictobj([1], [2]), b"\x10\x05", s("tool")]),
    "empty": lambda: one(""),
    "dotdot": lambda: one(".."),
    "slash": lambda: one("a/b"),
    "nul": lambda: one(b"\x54a\0bc"),
    "nul16": lambda: one(raw16([0x61, 0, 0x62])),
    "high": lambda: one(b"\x53a\xc3\xa9"),
    "lonehigh": lambda: one(raw16([0x61, 0xd800, 0x62])),
    "lonehigh_end": lambda: one(raw16([0x61, 0xd800])),
    "lonelow": lambda: one(raw16([0x61, 0xdc00])),
    "toolong": lambda: one("t" * 300),
    "version": lambda: one("tool").replace(b"bplist00", b"bplist15", 1),
    "magic": lambda: one("tool").replace(b"bplist00", b"bplist0X", 1),
    "short": lambda: b"bplist00",
    "short2": lambda: b"bplist00" + b"\0" * 20,
    "osz0": lambda: build([dictobj([1], [2]), s(K), s("tool")], t_osz=0),
    "osz9": lambda: build([dictobj([1], [2]), s(K), s("tool")], t_osz=9),
    "rsz0": lambda: build([dictobj([1], [2]), s(K), s("tool")], t_rsz=0),
    "rsz9": lambda: build([dictobj([1], [2]), s(K), s("tool")], t_rsz=9),
    "tab_low": lambda: build([dictobj([1], [2]), s(K), s("tool")], tab=4),
    "tab_high": lambda: build([dictobj([1], [2]), s(K), s("tool")], tab=1 << 40),
    "tab_wrap": lambda: build([dictobj([1], [2]), s(K), s("tool")], tab=(1 << 64) - 8),
    "nobj0": lambda: build([dictobj([1], [2]), s(K), s("tool")], nobj=0),
    "nobj_big": lambda: build([dictobj([1], [2]), s(K), s("tool")], nobj=1 << 62),
    "nobj_wrap": lambda: build([dictobj([1], [2]), s(K), s("tool")], osz=8, nobj=(1 << 61) + 3),
    "top_big": lambda: build([dictobj([1], [2]), s(K), s("tool")], top=3),
    "ref_big": lambda: build([dictobj([1], [9]), s(K), s("tool")]),
    "dict_count": lambda: build([bytes([0xDF, 0x13]) + struct.pack(">Q", 1 << 60) + b"\1\2", s(K), s("tool")]),
    "dict_count2": lambda: build([s(K), s("tool"), bytes([0xD9, 0, 1])], top=2),
    "ext_bad": lambda: build([dictobj([1], [2]), s(K), bytes([0x5F, 0x20, 1]) + b"x"]),
    "ext_cut": lambda: build([dictobj([1], [2]), s(K), bytes([0x5F])]),
    "ext_big": lambda: build([dictobj([1], [2]), s(K), bytes([0x5F, 0x13]) + struct.pack(">Q", (1 << 64) - 1)]),
    "str_cut": lambda: build([dictobj([1], [2]), s(K), bytes([0x5E]) + b"abc"]),
    "str16_cut": lambda: build([dictobj([1], [2]), s(K), bytes([0x6F, 0x11]) + struct.pack(">H", 0x7fff)]),
}
def off(where):
    b = bytearray(one("tool")); tab = len(b) - 32 - 3
    b[tab + (0 if where == "lowroot" else 1)] = 2 if where == "lowroot" else 0xff
    return bytes(b)
CASES["off_low"] = lambda: off("lowroot")
CASES["off_high"] = lambda: off("high")

open(sys.argv[2], "wb").write(CASES[sys.argv[1]]())
