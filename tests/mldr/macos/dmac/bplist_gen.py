#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Writes one binary Info.plist for bundle.sh: bplist_gen.py CASE OUT, or every case and a MANIFEST: bplist_gen.py --all DIR (python3 -I). Good cases come from plistlib
(FMT_BINARY); the refusals are laid out by hand (magic, objects, offset table, trailer) and then corrupted."""
import os, struct, sys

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

def plist(d):
    import plistlib # only the cases built with it need it
    return plistlib.dumps(d, fmt=plistlib.FMT_BINARY)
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
    "name255": lambda: one("t" * 255),
    "name256": lambda: one("t" * 256),
    "ctrl": lambda: one(b"\x57a\x1b[2Jb\r"),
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

# what dmac_bplist_exec must answer (outsz 256) for each case: the name, or (for a refusal) part of its message
EXPECT = {
    "plain": "tool", "utf16": "caf\u00e9-\u20ac-\U0001f600", "longname": "t" * 20, "longname2": "u" * 200, "decoy": "tool",
    "manykeys": "tool", "utf16key": "tool", "name255": "t" * 255, "ctrl": "a\x1b[2Jb\r", "empty": "", "dotdot": "..", "slash": "a/b",
    "twice": None, "missing": None, "emptydict": None, "notstring": None, "notstring2": None, "rootlist": None, "rootstr": None,
    "keyint": None, "nul": None, "nul16": None, "high": None, "lonehigh": None, "lonehigh_end": None, "lonelow": None,
    "toolong": None, "name256": None, "version": None, "magic": None,
}
MSG = {
    "twice": "appears twice", "missing": "is missing", "emptydict": "is missing", "notstring": "is not a string",
    "notstring2": "is not a string", "rootlist": "not a dict", "rootstr": "not a dict", "keyint": "is not a string", "nul": "holds a NUL",
    "nul16": "holds a NUL", "high": "byte above 0x7f", "lonehigh": "lone high surrogate", "lonehigh_end": "lone high surrogate",
    "lonelow": "lone low surrogate", "toolong": "is too long", "name256": "is too long", "version": "not a bplist00", "magic": "not a bplist00",
    "short": "not a bplist00", "short2": "not a bplist00", "osz0": "offset size", "osz9": "offset size", "rsz0": "reference size",
    "rsz9": "reference size", "tab_low": "outside the file", "tab_high": "outside the file", "tab_wrap": "outside the file",
    "nobj0": "does not fit", "nobj_big": "does not fit", "nobj_wrap": "does not fit", "top_big": "out of range", "ref_big": "out of range",
    "off_low": "out of range", "off_high": "out of range", "dict_count": "runs past", "dict_count2": "runs past", "ext_bad": "bad extended",
    "ext_cut": "runs past", "ext_big": "runs past", "str_cut": "runs past", "str16_cut": "runs past",
}

if sys.argv[1] == "--all": # DIR: every case as a file, and MANIFEST: one "CASE<TAB>ok|no<TAB>NAME or MESSAGE" line each, for bplist_unit.c
    os.makedirs(sys.argv[2], exist_ok=True)
    with open(os.path.join(sys.argv[2], "MANIFEST"), "wb") as m:
        for c, mk in CASES.items():
            open(os.path.join(sys.argv[2], c), "wb").write(mk())
            ok = c in EXPECT and EXPECT[c] is not None
            m.write(("%s\t%s\t%s\n" % (c, "ok" if ok else "no", EXPECT[c] if ok else MSG[c])).encode())
else:
    open(sys.argv[2], "wb").write(CASES[sys.argv[1]]())
