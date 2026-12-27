#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
#
# Tests tools/check-imports.py with Mach-O files written here: a program that imports from a library which
# defines some of the symbols and re-exports another library that defines one more.

import os
import struct
import subprocess
import sys
import tempfile

tool = sys.argv[1]
EXECUTE, DYLIB = 2, 6
LOAD_DYLIB, LOAD_WEAK_DYLIB, REEXPORT_DYLIB, SYMTAB = 0xC, 0x80000018, 0x8000001F, 0x2


def macho(filetype, dylibs=(), imports=(), exports=()):
    """imports are (name, library ordinal, weak); exports are names."""
    commands = b""
    for command, name in dylibs:
        data = name.encode() + b"\0"
        data += b"\0" * (-len(data) % 8)
        commands += struct.pack("<IIIIII", command, 24 + len(data), 24, 0, 0, 0) + data
    strings = b"\0"
    symbols = b""
    for name, ordinal, weak in list(imports) + [(n, None, False) for n in exports]:
        if ordinal is None:
            symbols += struct.pack("<IBBHQ", len(strings), 0x0F, 1, 0, 0x1000)
        else:
            symbols += struct.pack("<IBBHQ", len(strings), 0x01, 0, (ordinal << 8) | (0x40 if weak else 0), 0)
        strings += name.encode() + b"\0"
    symoff = 32 + len(commands) + 24
    commands += struct.pack("<IIIIII", SYMTAB, 24, symoff, len(symbols) // 16, symoff + len(symbols), len(strings))
    header = struct.pack("<IiiIIIII", 0xFEEDFACF, 0x01000007, 3, filetype, len(dylibs) + 1, len(commands), 0, 0)
    return header + commands + symbols + strings


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)


with tempfile.TemporaryDirectory() as top:
    root = os.path.join(top, "root")
    write(os.path.join(root, "usr/lib/libbase.dylib"),
          macho(DYLIB, dylibs=[(REEXPORT_DYLIB, "/usr/lib/libinner.dylib")], exports=["_here"]))
    write(os.path.join(root, "usr/lib/libinner.dylib"), macho(DYLIB, exports=["_inner"]))
    program = os.path.join(top, "program")
    write(program, macho(EXECUTE,
                         dylibs=[(LOAD_DYLIB, "/usr/lib/libbase.dylib"), (LOAD_WEAK_DYLIB, "/usr/lib/libgone.dylib")],
                         imports=[("_here", 1, False), ("_inner", 1, False), ("_absent", 1, False),
                                  ("_optional", 1, True), ("_fromgone", 2, False)]))

    def run():
        return subprocess.run([sys.executable, "-I", tool, "--root", root, program], capture_output=True, text=True)

    result = run()
    found = sorted(tuple(line.split("\t")[:3]) for line in result.stdout.splitlines())
    expected = [("required", "/usr/lib/libbase.dylib", "_absent"), ("weak", "/usr/lib/libbase.dylib", "_optional"),
                ("weak", "/usr/lib/libgone.dylib", "_fromgone")]
    if found != expected or result.returncode != 1:
        sys.exit("unexpected result %d: %r %s" % (result.returncode, found, result.stderr))

    write(program, macho(EXECUTE, dylibs=[(LOAD_DYLIB, "/usr/lib/libbase.dylib")], imports=[("_inner", 1, False)]))
    result = run()
    if result.stdout or result.returncode != 0:
        sys.exit("expected nothing missing: %d %r %s" % (result.returncode, result.stdout, result.stderr))
print("ok")
