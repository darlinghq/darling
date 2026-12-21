#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Runs tools/pefimports over fixtures of tests/ppc-cfm and over patched copies of them.

usage: pefimports_test.py PEFIMPORTS MAKE_FIXTURE

The patches change only bytes the PEF format defines (Mac OS Runtime Architectures, Listing 8-4 and
Figure 8-7), at the loader offsets of tests/ppc-cfm/fixture.h; no third-party file is read.
"""
import os
import struct
import subprocess
import sys
import tempfile

LOADER_AT = 256          # hello: code at 128, 96 bytes of code, 32 of data
LIB_TABLE = LOADER_AT + 56
SYM_TABLE = LIB_TABLE + 24
HEADER = "file\tlibrary_index\tlibrary\tlibrary_weak\tlibrary_old_imp\tlibrary_current\tsymbol\tclass\tsymbol_weak"

failures = 0


def write(path, data):
    with open(path, "wb") as fh:
        fh.write(data)


def check(name, got, want):
    global failures
    if got != want:
        failures += 1
        print("FAIL %s\n  got  %r\n  want %r" % (name, got, want))
    else:
        print("ok   %s" % name)


def container(libs):
    """A PEF container with only a loader section: libs is [(name, options, [(symbol, class byte)])], and
    the symbols of all libraries share one table, so a library's first_symbol is the sum of the earlier
    counts (Listing 8-3, Listing 8-4, Figure 8-7)."""
    strings, nsym = b"", sum(len(syms) for _, _, syms in libs)
    libtab, symtab, first = b"", b"", 0
    for name, options, syms in libs:
        libtab += struct.pack(">IIIIIBBH", len(strings), 0, 0, len(syms), first, options, 0, 0)
        strings += name.encode("latin-1") + b"\0"
        first += len(syms)
        for sym, cls in syms:
            symtab += struct.pack(">I", cls << 24 | len(strings))
            strings += sym.encode("latin-1") + b"\0"
    strings_at = 56 + len(libtab) + len(symtab)
    loader = struct.pack(">iIiIiIIIIIIIII", -1, 0, -1, 0, -1, 0, len(libs), nsym, 0, strings_at, strings_at, 0, 0, 0)
    loader += libtab + symtab + strings
    head = b"Joy!peffpwpc" + struct.pack(">I", 1) + bytes(16) + struct.pack(">HHI", 1, 0, 0)
    section = struct.pack(">iIIIIIBBBB", -1, 0, len(loader), len(loader), len(loader), 40 + 28, 4, 0, 0, 0)
    return head + section + loader


def main():
    imports, make = sys.argv[1], sys.argv[2]
    with tempfile.TemporaryDirectory() as d:
        def fixture(name):
            path = os.path.join(d, name + ".pef")
            subprocess.run([make, name, path], check=True)
            return path

        def run(*paths):
            r = subprocess.run([imports, *paths], capture_output=True)
            return r.returncode, r.stdout.decode("latin-1").splitlines(), r.stderr.decode("latin-1")

        rc, out, _ = run(fixture("hello"))
        check("hello", (rc, out), (0, [HEADER, "hello.pef\t0\tStdCLib\t0\t0x00000000\t0x00000000\twrite\t2\t0"]))
        rc, out, _ = run(fixture("lifecycle"))
        check("lifecycle", (rc, out), (0, [HEADER, "lifecycle.pef\t0\tStdCLib\t0\t0x00000000\t0x00000000\twrite\t2\t0"]))
        rc, out, _ = run(fixture("weak-lib"))
        check("weak library", (rc, out), (0, [HEADER, "weak-lib.pef\t0\tNoSuchLib\t1\t0x00000000\t0x00000000\twrite\t2\t0"]))

        # versions, the weak symbol bit, class 1 (data) and a MacBinary wrapper
        with open(fixture("hello"), "rb") as fh:
            raw = bytearray(fh.read())
        struct.pack_into(">II", raw, LIB_TABLE + 4, 0x11223344, 0x55667788)
        word = struct.unpack_from(">I", raw, SYM_TABLE)[0]
        struct.pack_into(">I", raw, SYM_TABLE, (word & 0x00FFFFFF) | 0x81000000)
        patched = os.path.join(d, "patched.pef")
        write(patched, raw)
        rc, out, _ = run(patched)
        check("versions, weak symbol, data class", (rc, out),
              (0, [HEADER, "patched.pef\t0\tStdCLib\t0\t0x11223344\t0x55667788\twrite\t1\t1"]))

        mb = bytearray(128)
        mb[1] = 4
        mb[2:6] = b"test"
        struct.pack_into(">I", mb, 83, len(raw))
        wrapped = os.path.join(d, "wrapped.bin")
        write(wrapped, bytes(mb) + bytes(raw) + b"\0" * 64)
        rc, out, _ = run(wrapped)
        check("macbinary", (rc, out),
              (0, [HEADER, "wrapped.bin\t0\tStdCLib\t0\t0x11223344\t0x55667788\twrite\t1\t1"]))

        # two libraries with symbols in one table: each symbol is listed under its own library; the class is the
        # low nibble of the class byte, whatever the flag bits (0xF0) hold
        multi = os.path.join(d, "multi.pef")
        write(multi, container([("LibA", 0, [("a1", 2), ("a2", 1)]), ("LibNone", 0, []),
                                ("LibB", 0x40, [("b1", 3), ("b2", 4), ("b3", 0x72), ("b4", 0x8A)])]))
        rc, out, _ = run(multi)
        row = "multi.pef\t%d\t%s\t%d\t0x00000000\t0x00000000\t%s\t%d\t%d"
        check("two libraries, first_symbol, class nibble", (rc, out), (0, [
            HEADER, row % (0, "LibA", 0, "a1", 2, 0), row % (0, "LibA", 0, "a2", 1, 0),
            row % (2, "LibB", 1, "b1", 3, 0), row % (2, "LibB", 1, "b2", 4, 0),
            row % (2, "LibB", 1, "b3", 2, 0), row % (2, "LibB", 1, "b4", 10, 1)]))

        # backslash, tab, newline and high bytes in names and in the file name keep the nine fields
        weird = os.path.join(d, "a\tb\\c.pef")
        write(weird, container([("L\\ib\tX", 0, [("s\n\xc4", 2)])]))
        rc, out, _ = run(weird)
        check("escaping", (rc, out), (0, [HEADER, "a\\x09b\\x5Cc.pef\t0\tL\\x5Cib\\x09X\t0\t0x00000000\t0x00000000\ts\\x0A\\xC4\t2\t0"]))

        # failures are loud: garbage, a truncated container, a missing file
        junk = os.path.join(d, "junk.bin")
        write(junk, b"not a pef" * 40)
        rc, _, err = run(junk)
        check("not a container", (rc, "neither" in err), (1, True))
        trunc = os.path.join(d, "trunc.pef")
        write(trunc, bytes(raw[:200]))
        rc, _, err = run(trunc)
        check("truncated", (rc, err != ""), (1, True))
        rc, _, err = run(os.path.join(d, "absent"))
        check("missing file", (rc, "cannot read" in err), (2, True))
        rc, out, _ = run(fixture("hello"), junk)
        check("one bad file fails the run", (rc, len(out)), (1, 2))
        other = os.path.join(d, "sub", "hello.pef")
        os.mkdir(os.path.dirname(other))
        write(other, bytes(raw))
        rc, out, err = run(fixture("hello"), other)
        check("same base name twice", (rc, out, "same base name" in err), (2, [], True))
        # /dev/full yields ENOSPC on Linux; read-only os.devnull yields EBADF on macOS
        err_stdout = open("/dev/full", "wb") if os.path.exists("/dev/full") else open(os.devnull, "rb")
        with err_stdout:
            r = subprocess.run([imports, fixture("hello")], stdout=err_stdout, stderr=subprocess.PIPE)
        check("write error", (r.returncode, b"cannot write" in r.stderr), (2, True))
    return 1 if failures else 0


sys.exit(main())
