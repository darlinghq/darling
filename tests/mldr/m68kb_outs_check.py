#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The out parameters of the flat 68k provider calls, three ways, so that a table row cannot mark the wrong argument unseen.
On a big-endian guest the bridge swaps back exactly the values that a call marks as out; a wrong mark shows only there (an event word
with its kind in the low byte, a byte-reversed handle), never in a little-endian test. This compares:
  1. the prototypes of macos/m68k_bridge_flat.h: the arguments that are a pointer to uint32_t,
  2. the annotations "fn NAME N:out" in that header's comment (what the table's description says),
  3. the calls in LaunchCFMApp/cfm_m68k_stub.c: the argument at each such position must be &variable, and no other argument may be.
Usage: m68kb_outs_check.py [FLAT_HEADER [STUB_C]]   (the planted defects are in tests/mldr/m68kb_outs_check_test.sh)"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
header = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "src/startup/mldr/emu/m68k/macos/m68k_bridge_flat.h"
stub = Path(sys.argv[2]) if len(sys.argv) > 2 else ROOT / "src/frameworks/Carbon/LaunchCFMApp/cfm_m68k_stub.c"


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    return re.sub(r"//[^\n]*", " ", text)


def prototypes(text):
    """name -> (argument count, 1-based positions of the uint32_t* arguments), for every m68kb_ function declared. Every value
    argument must be exactly uint32_t and every pointer a uint32_t* (a wider value does not fit the bridge's 32-bit registers on
    i386 and ppc), and every function returns int32_t."""
    out = {}
    for m in re.finditer(r"^([\w\s\*]+?)\s*\b(m68kb_\w+)\s*\(([^)]*)\)\s*;", strip_comments(text), flags=re.M):
        ret, name, args = m.group(1).strip(), m.group(2), [a.strip() for a in m.group(3).split(",")]
        if ret != "int32_t":
            sys.exit(f"FAIL: {name} returns {ret!r}, not int32_t")
        if args == ["void"]:
            args = []
        pos = []
        for i, a in enumerate(args, 1):
            if "*" in a:
                if not re.fullmatch(r"uint32_t\s*\*\s*\w*", a):
                    sys.exit(f"FAIL: {name} argument {i} is a pointer that is not a uint32_t out: {a!r}")
                pos.append(i)
            elif not re.fullmatch(r"uint32_t\s+\w+", a):
                sys.exit(f"FAIL: {name} argument {i} is a value that is not a uint32_t: {a!r}")
        out[name] = (len(args), pos)
    return out


def annotations(text):
    """name -> positions marked `N:out` in the header's comment lines "fn NAME N:out"."""
    ann = {}
    for m in re.finditer(r"^//\s+fn\s+(m68kb_\w+)((?:\s+\d+:out)*)\s*$", text, flags=re.M):
        ann[m.group(1)] = [int(p) for p in re.findall(r"(\d+):out", m.group(2))]
    return ann


def calls(text):
    """name -> list of argument lists of every call m68kb_NAME(...) in the stub (balanced parentheses)."""
    text = strip_comments(text)
    found = {}
    for m in re.finditer(r"\b(m68kb_\w+)\s*\(", text):
        i, depth, args, cur = m.end(), 1, [], ""
        while depth:
            c = text[i]
            depth += (c == "(") - (c == ")")
            if depth == 1 and c == ",":
                args.append(cur.strip())
                cur = ""
            elif depth:
                cur += c
            i += 1
        args.append(cur.strip())
        found.setdefault(m.group(1), []).append(args)
    return found


def main():
    htext = header.read_text()
    protos, ann, used = prototypes(htext), annotations(htext), calls(stub.read_text())
    failures = []
    if len(protos) != 11:
        failures.append(f"{len(protos)} prototypes in {header.name}, 11 expected")
    for name, (n, outs) in sorted(protos.items()):
        if ann.get(name, []) != outs:
            failures.append(f"{name}: the prototype has outs at {outs}, the annotation says {ann.get(name, [])}")
        for args in used.get(name, []):
            if len(args) != n:
                failures.append(f"{name}: the stub calls it with {len(args)} arguments, {n} declared")
                continue
            for i, a in enumerate(args, 1):
                if (i in outs) != a.startswith("&"):
                    failures.append(f"{name}: argument {i} of the stub's call is {a!r}, which "
                                    f"{'must' if i in outs else 'must not'} be an address (an out)")
    for name in sorted(set(used) - set(protos) - {"m68kb_open", "m68kb_close"}):
        failures.append(f"the stub calls {name}, which {header.name} does not declare")
    for f in failures:
        print("FAIL:", f)
    if failures:
        sys.exit(1)
    print(f"PASS m68kb_outs_check: {len(protos)} calls, outs " +
          ", ".join(f"{n}:{o}" for n, (_, o) in sorted(protos.items()) if o))


main()
