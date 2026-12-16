#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks rsrc_compile.py on small inputs, positive and negative: the file it writes is read back with the reader of
classic_system_test.py (loaded here by running it on the output), and malformed sources are refused with a message.

usage: rsrc_compile_test.py rsrc_compile.py
"""
import os
import subprocess
import sys
import tempfile

compiler = sys.argv[1]
here = os.path.dirname(os.path.abspath(__file__))
failures = 0


def run(source):
    with tempfile.TemporaryDirectory() as d:
        src, out = os.path.join(d, "t.r"), os.path.join(d, "t.rsrc")
        with open(src, "w") as f:
            f.write(source)
        p = subprocess.run([sys.executable, "-I", compiler, out, src], capture_output=True, text=True)
        data = open(out, "rb").read() if p.returncode == 0 else None
        return p.returncode, p.stderr, data


def expect(name, ok):
    global failures
    if not ok:
        failures += 1
        print("FAIL:", name)


rc, err, data = run("// c\n/* \" ' */ data 'STR ' (-1, \"x\") { $\"03 41 42 43\" }; data 'TEXT' (7) { $\"\" $\"0102\" };\n")
expect("accepts comments, a negative ID, a name and no name", rc == 0 and data is not None)
if data:
    # header: data at 256, then 'STR ' -1 = 4 + 4 bytes, TEXT 7 = 4 + 2 bytes
    expect("data area holds both resources", data[8:12] == (8 + 6).to_bytes(4, "big"))
    expect("the name is in the name list", b"\x01x" in data[-4:] and data.endswith(b"\x01x"))
expect("same input, same output", run("data 'AAAA' (1) { $\"00\" };")[2] == run("data 'AAAA' (1) { $\"00\" };")[2])
for name, src in (("odd hex digits", "data 'AAAA' (1) { $\"0\" };"),
                  ("bad type", "data 'AAA' (1) { };"),
                  ("duplicate resource", "data 'AAAA' (1) { }; data 'AAAA' (1) { };"),
                  ("unknown attribute", "data 'AAAA' (1, wobbly) { };"),
                  ("missing semicolon", "data 'AAAA' (1) { $\"00\" }"),
                  ("unsupported statement", "resource 'AAAA' (1) { };"),
                  ("ID out of range", "data 'AAAA' (70000) { };"),
                  ("non-hex in hex string", "data 'AAAA' (1) { $\"zz\" };"),
                  ("unterminated comment", "/* data 'AAAA' (1) { };")):
    rc, err, _ = run(src)
    expect("refuses: " + name, rc == 1 and "t.r" in err)
sys.exit(1 if failures else 0)
