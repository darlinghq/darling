#!/usr/bin/env python3
# The files of tests/ppc-slice-thin.cmake, which checks tests/ppc-slice.cmake on a tree of thin ppc files:
#
#   fixture.py dylib <out> <arch> <install name> <load>... < symbols
#       writes a Mach-O dylib of that arch (ppc or i386) with no code but one instruction: its install name, the dylibs
#       it loads, and the symbols read from the standard input, one per line, "ext <name>" or "priv <name>"
#   fixture.py otool <-L|-D|-tV> -arch <arch> <file>
#       stands in for the toolchain's otool, which needs a linker to be built, and prints what the test reads
#
# The toolchain's lipo and nm read the files written here, so that the test runs against files tools other than this
# one accept.

import struct
import sys

CPUS = {"ppc": (18, 0, ">"), "i386": (7, 3, "<")}
MH_DYLIB = 6
LC_SEGMENT, LC_SYMTAB, LC_DYSYMTAB, LC_LOAD_DYLIB, LC_ID_DYLIB = 0x1, 0x2, 0xB, 0xC, 0xD
N_EXT, N_PEXT, N_SECT = 0x01, 0x10, 0x0E
BLR = bytes.fromhex("4e800020")


def dylib_command(order, cmd, name):
    padded = name.encode() + b"\0"
    padded += b"\0" * (-len(padded) % 4)
    return struct.pack(order + "6I", cmd, 24 + len(padded), 24, 1, 0x10000, 0x10000) + padded


def write_dylib(out, arch, install_name, loads, symbols):
    cputype, cpusubtype, order = CPUS[arch]
    # as in a linked image: the private symbols are not external, and come first
    symbols = sorted(symbols, key=lambda symbol: symbol[0] != "priv")
    private_count = sum(1 for kind, _ in symbols if kind == "priv")
    commands = [dylib_command(order, LC_ID_DYLIB, install_name)]
    commands += [dylib_command(order, LC_LOAD_DYLIB, load) for load in loads]
    segment_size, symtab_size, dysymtab_size = 56 + 68, 24, 80
    commands_size = segment_size + symtab_size + dysymtab_size + sum(len(c) for c in commands)
    text_offset = 28 + commands_size
    symbol_offset = text_offset + len(BLR)
    strings = b"\0"
    entries = b""
    for kind, name in symbols:
        entries += struct.pack(order + "I2BHI", len(strings), N_SECT | (N_PEXT if kind == "priv" else N_EXT), 1, 0, 0)
        strings += name.encode() + b"\0"
    string_offset = symbol_offset + len(entries)
    size = string_offset + len(strings)
    segment = struct.pack(order + "I2I", LC_SEGMENT, segment_size, 0)[:8] + struct.pack(
        order + "16s8I", b"__TEXT", 0, size, 0, size, 7, 5, 1, 0)
    section = struct.pack(order + "16s16s7I", b"__text", b"__TEXT", text_offset, len(BLR), text_offset, 2, 0, 0, 0x80000400) \
        + struct.pack(order + "2I", 0, 0)
    symtab = struct.pack(order + "6I", LC_SYMTAB, symtab_size, symbol_offset, len(symbols), string_offset, len(strings))
    dysymtab = struct.pack(order + "20I", LC_DYSYMTAB, dysymtab_size, 0, private_count, private_count,
                           len(symbols) - private_count, len(symbols), 0, *[0] * 12)
    body = segment + section + symtab + dysymtab + b"".join(commands)
    header = struct.pack(order + "7I", 0xFEEDFACE, cputype, cpusubtype, MH_DYLIB, 3 + len(commands), len(body), 0x85)
    with open(out, "wb") as f:
        f.write(header + body + BLR + entries + strings)


def read_dylib(path, arch):
    cputype, _, order = CPUS[arch]
    data = open(path, "rb").read()
    magic, cpu, _, filetype, ncmds, _, _ = struct.unpack(order + "7I", data[:28])
    if magic != 0xFEEDFACE or cpu != cputype:
        sys.exit("otool: %s is not a %s file" % (path, arch))
    names, symbols, offset = [], [], 28
    for _ in range(ncmds):
        cmd, size = struct.unpack(order + "2I", data[offset:offset + 8])
        if cmd in (LC_ID_DYLIB, LC_LOAD_DYLIB):
            start = offset + struct.unpack(order + "I", data[offset + 8:offset + 12])[0]
            names.append((cmd, data[start:offset + size].split(b"\0")[0].decode()))
        elif cmd == LC_SYMTAB:
            symoff, nsyms, stroff, _ = struct.unpack(order + "4I", data[offset + 8:offset + 24])
            for i in range(nsyms):
                strx = struct.unpack(order + "I", data[symoff + 12 * i:symoff + 12 * i + 4])[0]
                symbols.append(data[stroff + strx:].split(b"\0")[0].decode())
        offset += size
    return names, symbols


def otool(args):
    modes = [arg for arg in args if arg in ("-L", "-D", "-tV")]
    if len(args) != 4 or len(modes) != 1 or "-arch" not in args or args.index("-arch") + 1 >= len(args) - 1:
        sys.exit("otool: usage: otool <-L|-D|-tV> -arch <arch> <file>")
    mode, arch, path = modes[0], args[args.index("-arch") + 1], args[-1]
    if arch not in CPUS:
        sys.exit("otool: unknown architecture " + arch)
    names, symbols = read_dylib(path, arch)
    print(path + ":")
    if mode == "-D":
        print(next(name for cmd, name in names if cmd == LC_ID_DYLIB))
    elif mode == "-L":
        for _, name in names:
            print("\t%s (compatibility version 1.0.0, current version 1.0.0)" % name)
    else:
        print("(__TEXT,__text) section")
        for name in symbols:
            print("%s:\n00000000\tblr" % name)


def write_exe(out, mode):
    if mode == "trunc":
        data = struct.pack(">3I", 0xFEEDFACE, 18, 0)
    else:
        flags = 0x00200085 if mode == "pie" else 0x00000085
        data = struct.pack(">7I", 0xFEEDFACE, 18, 0, 2, 0, 0, flags)
    with open(out, "wb") as f:
        f.write(data)


if __name__ == "__main__":
    if sys.argv[1] == "dylib":
        symbols = [tuple(line.split(" ", 1)) for line in sys.stdin.read().splitlines() if line]
        write_dylib(sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5:], symbols)
    elif sys.argv[1] == "exe" and len(sys.argv) == 4 and sys.argv[3] in ("pie", "nopie", "trunc"):
        write_exe(sys.argv[2], sys.argv[3])
    elif sys.argv[1] == "otool":
        otool(sys.argv[2:])
    else:
        sys.exit("usage: fixture.py dylib|exe|otool ...")
