#!/usr/bin/env python3
#
# This file is part of Darling.
#
# Copyright (C) 2026 Lubos Dolezel
#
# Darling is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# Darling is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with Darling.  If not, see <http://www.gnu.org/licenses/>.
#
"""List the imports of a program that a Darling installation does not export.

    tools/check-imports.py [--root DIR] [--arch ARCH] [--demangle SWIFT_DEMANGLE] PATH

PATH is a Mach-O file or a directory (such as an application bundle), in which every Mach-O file is checked.
Each line of the output is tab separated: "required" or "weak", the library the symbol is expected in, the symbol
and the importing file. A missing "required" symbol can stop the program from loading or abort it on first use.
The exit status is 1 when a required symbol is missing.

Only the host's Python is needed; the files are parsed here, nothing is run.
"""

import argparse
import os
import struct
import subprocess
import sys

CPU_TYPES = {"i386": 7, "x86_64": 0x01000007, "arm64": 0x0100000C, "ppc": 18}
LC_SYMTAB = 0x2
LC_LOAD_DYLIB = 0xC
LC_ID_DYLIB = 0xD
LC_LOAD_WEAK_DYLIB = 0x80000018
LC_REEXPORT_DYLIB = 0x8000001F
LC_LAZY_LOAD_DYLIB = 0x20
LC_LOAD_UPWARD_DYLIB = 0x80000023
LC_RPATH = 0x8000001C
LC_DYLD_INFO = 0x22
LC_DYLD_INFO_ONLY = 0x80000022
LC_DYLD_EXPORTS_TRIE = 0x80000033
DYLIB_COMMANDS = (LC_LOAD_DYLIB, LC_LOAD_WEAK_DYLIB, LC_REEXPORT_DYLIB, LC_LAZY_LOAD_DYLIB, LC_LOAD_UPWARD_DYLIB)


class MachO:
    def __init__(self, path, data, base):
        self.path = path
        magic = data[base:base + 4]
        if magic in (b"\xcf\xfa\xed\xfe", b"\xce\xfa\xed\xfe"):
            self.order = "<"
        else:
            self.order = ">"
        self.is64 = magic in (b"\xcf\xfa\xed\xfe", b"\xfe\xed\xfa\xcf")
        o = self.order
        self.filetype, ncmds = struct.unpack_from(o + "II", data, base + 12)
        offset = base + (32 if self.is64 else 28)
        self.dylibs = []  # (install name, command)
        self.rpaths = []
        symtab = None
        trie = None
        for _ in range(ncmds):
            cmd, size = struct.unpack_from(o + "II", data, offset)
            if cmd in DYLIB_COMMANDS:
                name_off, = struct.unpack_from(o + "I", data, offset + 8)
                self.dylibs.append((cstring(data, offset + name_off), cmd))
            elif cmd == LC_RPATH:
                name_off, = struct.unpack_from(o + "I", data, offset + 8)
                self.rpaths.append(cstring(data, offset + name_off))
            elif cmd == LC_SYMTAB:
                symtab = struct.unpack_from(o + "IIII", data, offset + 8)
            elif cmd in (LC_DYLD_INFO, LC_DYLD_INFO_ONLY):
                trie = struct.unpack_from(o + "II", data, offset + 40)
            elif cmd == LC_DYLD_EXPORTS_TRIE:
                trie = struct.unpack_from(o + "II", data, offset + 8)
            offset += size
        self.imports = []  # (symbol, library ordinal, weak)
        self.exports = set()
        self.renamed = []  # (exported name, library ordinal, name there)
        if symtab:
            symoff, nsyms, stroff, strsize = symtab
            entry = 16 if self.is64 else 12
            for i in range(nsyms):
                strx, n_type, _, desc = struct.unpack_from(o + "IBBH", data, base + symoff + i * entry)
                if n_type & 0xE0:  # debugging entry
                    continue
                kind = n_type & 0x0E
                if not n_type & 0x01:
                    continue
                name = cstring(data, base + stroff + strx)
                if kind == 0:
                    value = struct.unpack_from(o + ("Q" if self.is64 else "I"), data, base + symoff + i * entry + 8)[0]
                    if value == 0:  # a non-zero value is a common symbol
                        self.imports.append((name, desc >> 8, bool(desc & 0x40)))
                elif not trie or not trie[1]:
                    self.exports.add(name)
        if trie and trie[1]:
            self._walk(data[base + trie[0]:base + trie[0] + trie[1]])

    def _walk(self, trie):
        stack = [(0, b"")]
        seen = set()
        while stack:
            node, prefix = stack.pop()
            if node in seen or node >= len(trie):
                continue
            seen.add(node)
            terminal, pos = uleb(trie, node)
            if terminal:
                flags, p = uleb(trie, pos)
                name = prefix.decode("utf-8", "replace")
                if flags & 0x08:  # re-export of a symbol of another library
                    ordinal, p = uleb(trie, p)
                    end = trie.index(b"\0", p)
                    self.renamed.append((name, ordinal, trie[p:end].decode("utf-8", "replace") or name))
                else:
                    self.exports.add(name)
            pos += terminal
            count = trie[pos]
            pos += 1
            for _ in range(count):
                end = trie.index(b"\0", pos)
                edge = trie[pos:end]
                child, pos = uleb(trie, end + 1)
                stack.append((child, prefix + edge))


def cstring(data, offset):
    return data[offset:data.index(b"\0", offset)].decode("utf-8", "replace")


def uleb(data, pos):
    result = shift = 0
    while True:
        byte = data[pos]
        pos += 1
        result |= (byte & 0x7F) << shift
        if not byte & 0x80:
            return result, pos
        shift += 7


def load(path, arch):
    """The slice of a Mach-O file for arch, or None."""
    try:
        with open(path, "rb") as f:
            head = f.read(4)
            if head not in (b"\xca\xfe\xba\xbe", b"\xcf\xfa\xed\xfe", b"\xce\xfa\xed\xfe", b"\xfe\xed\xfa\xcf",
                            b"\xfe\xed\xfa\xce"):
                return None
            data = head + f.read()
    except OSError:
        return None
    wanted = CPU_TYPES[arch]
    if data[:4] == b"\xca\xfe\xba\xbe":
        count, = struct.unpack_from(">I", data, 4)
        if count > 20:  # a Java class file
            return None
        for i in range(count):
            cputype, _, offset, _, _ = struct.unpack_from(">iiIII", data, 8 + i * 20)
            if cputype == wanted and data[offset:offset + 4] != b"!<ar":
                return MachO(path, data, offset)
        return None
    order = "<" if data[:2] in (b"\xcf\xfa", b"\xce\xfa") else ">"
    if struct.unpack_from(order + "i", data, 4)[0] != wanted:
        return None
    return MachO(path, data, 0)


class Libraries:
    def __init__(self, root, arch, executable_dir):
        self.root = root
        self.arch = arch
        self.executable_dir = executable_dir
        self.cache = {}
        self.export_cache = {}

    def in_root(self, path):
        """Resolves a guest path below the root, following symbolic links as the guest would."""
        parts = [p for p in path.split("/") if p]
        current = self.root
        followed = 0
        while parts:
            part = parts.pop(0)
            candidate = os.path.join(current, part)
            if os.path.islink(candidate) and followed < 40:
                followed += 1
                target = os.readlink(candidate)
                if target.startswith("/"):
                    current = self.root
                parts = [p for p in target.split("/") if p] + parts
            else:
                current = os.path.normpath(candidate)
        return current

    def resolve(self, name, loader):
        loader_dir = os.path.dirname(loader.path)
        candidates = []
        if name.startswith("@rpath/"):
            rest = name[len("@rpath/"):]
            for rpath in loader.rpaths + ["@executable_path/../Frameworks"]:
                candidates.append(os.path.join(rpath, rest))
        else:
            candidates.append(name)
        for candidate in candidates:
            if candidate.startswith("@executable_path"):
                candidate = self.executable_dir + candidate[len("@executable_path"):]
            elif candidate.startswith("@loader_path"):
                candidate = loader_dir + candidate[len("@loader_path"):]
            elif candidate.startswith("/"):
                candidate = self.in_root(candidate)
            image = self.image(os.path.normpath(candidate))
            if image:
                return image
        return None

    def image(self, path):
        if path not in self.cache:
            self.cache[path] = load(path, self.arch) if os.path.isfile(path) else None
        return self.cache[path]

    def exports(self, image, active=None):
        if image.path in self.export_cache:
            return self.export_cache[image.path]
        active = active or set()
        if image.path in active:
            return set()
        active.add(image.path)
        result = set(image.exports)
        for name, command in image.dylibs:
            if command == LC_REEXPORT_DYLIB:
                child = self.resolve(name, image)
                if child:
                    result |= self.exports(child, active)
        for exported, ordinal, original in image.renamed:
            if 0 < ordinal <= len(image.dylibs):
                child = self.resolve(image.dylibs[ordinal - 1][0], image)
                if child and original in self.exports(child, active):
                    result.add(exported)
        active.discard(image.path)
        self.export_cache[image.path] = result
        return result


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("path")
    parser.add_argument("--root", default="/usr/local/libexec/darling", help="the installed libexec/darling")
    parser.add_argument("--arch", default="x86_64", choices=sorted(CPU_TYPES))
    parser.add_argument("--demangle", help="a swift-demangle to add demangled names with")
    args = parser.parse_args()

    files = []
    if os.path.isdir(args.path):
        for directory, _, names in os.walk(args.path):
            files += [os.path.join(directory, n) for n in names if not os.path.islink(os.path.join(directory, n))]
    else:
        files.append(args.path)
    files.sort()
    images = [image for image in (load(os.path.abspath(f), args.arch) for f in files) if image]
    if not images:
        sys.exit("no %s Mach-O file in %s" % (args.arch, args.path))

    mains = [image for image in images if image.filetype == 2]
    main_images = [i for i in mains if os.path.basename(os.path.dirname(i.path)) == "MacOS"] or mains or images
    main_image = min(main_images, key=lambda i: len(i.path))
    libraries = Libraries(os.path.abspath(args.root), args.arch, os.path.dirname(main_image.path))

    missing = []
    for image in images:
        for symbol, ordinal, weak in image.imports:
            if 0 < ordinal < 0xFE and ordinal <= len(image.dylibs):
                name, command = image.dylibs[ordinal - 1]
                library = libraries.resolve(name, image)
                if library and symbol in libraries.exports(library):
                    continue
                weak = weak or command == LC_LOAD_WEAK_DYLIB
            else:
                # Flat lookup: any library the file links to may provide it.
                name = "(flat)"
                providers = [libraries.resolve(n, image) for n, _ in image.dylibs] + images
                if any(p and symbol in libraries.exports(p) for p in providers):
                    continue
            missing.append(("weak" if weak else "required", name, symbol, os.path.relpath(image.path, args.path)))

    if args.demangle and missing:
        names = "\n".join(m[2][1:] for m in missing)
        out = subprocess.run([args.demangle], input=names, capture_output=True, text=True, check=True).stdout
        missing = [m + (d,) for m, d in zip(missing, out.splitlines())]
    for line in sorted(set(missing)):
        print("\t".join(line))
    required = {(m[1], m[2]) for m in missing if m[0] == "required"}
    print("%d missing required, %d missing weak symbols" %
          (len(required), len({(m[1], m[2]) for m in missing} - required)), file=sys.stderr)
    sys.exit(1 if required else 0)


if __name__ == "__main__":
    main()
