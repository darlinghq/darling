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

"""Generates the description of a wrapped host library for the 32-bit guest bridge (../emu_hostlib.h).

    hostlib-gen.py <library>.hostlib gen/<library>.c

Every function the host library exports that has a prototype in its headers is described: its type, and for every
type the size, alignment and field offsets in the i386, x86_64 and ppc32 ABIs. clang computes the i386 and x86_64
layouts: the headers are parsed once for each target. The i386 parse needs no 32-bit C library (an empty
gnu/stubs-32.h stands in for it) and gives long double Darwin's 16 bytes. The ppc32 layout follows the Darwin ppc32
"power" alignment rule and is computed here (hostlib-ppc-check.py checks it against the PowerPC compiler).

The .hostlib file has one directive per line ("#" starts a comment):

    library <name>                 the name the tables are known by (emu_hl_lib_<name>)
    soname <file>...               the host library, whose exported functions are described; several, for libraries
                                   that pass each other's data and are described as one
    import <file>                  the directives of another file (include, cflags, type, asis, hostowned, field, view), relative
                                   to this one: for libraries that share headers
    include <header>               a header to parse, as #include takes it
    cflags <flags>                 for the parse
    source <C declaration>         added to the parse after the includes (a typedef for a type the headers only imply,
                                   such as the prototype of a callback they pass as a generic function pointer)
    type <typedef>                 describe this type too, though no function names it, and list it under its typedef
                                   name (for code that looks types up by name)
    asis <type>                    treat pointers to this type as needing no conversion (memory only one side reads)
    hostowned <type>               data of this type is the library's own, which the guest only reads (such as Xlib's
                                   Display, read through macros): the guest's copy of it, and of what hangs off it, is
                                   brought up to date from the host only, and only where the host's bytes changed
    view <struct> <typedef>        describe <struct>, which the headers leave undefined, with the layout of <typedef>
                                   (or of what it points to): a struct a library exposes only through a cast
    field <struct> <field> <ann>   count=<sibling field> or count=<n>: a pointer to an array that long;
                                   string: a char pointer to a string;
                                   guestwrites: a field of a hostowned struct that the guest may set (client data,
                                   such as FreeType's generic): carried over to the host before each call that takes
                                   the struct, although the rest of the struct is only read
                                   (in an imported file, a field of a struct no function uses is ignored)
    fn <function> <arg>:<ann>...   <arg> is 1-based, or "ret". <ann> is one of in, out, inout (what the function does
                                   with the data a pointer points to; by default what the pointer's constness says),
                                   count=<arg> or n=<n> (it points to an array that long; count=<arg>*<arg>: as long
                                   as the product of the two, such as the pixels of an image), string, keep (the function
                                   keeps the pointer), release (it frees what the pointer points to), sizeof=<arg> (the
                                   integer is the size of what the argument points to), asis (pass the pointer as it
                                   is) and upto=<n> (it points to an array whose length only the library knows: as
                                   much of it as is readable, at most n elements, is converted), countp=<arg> (the
                                   result, or the pointer an out argument receives, points to an array as long as the
                                   integer argument <arg> points to after the call)

Needs python3 with the clang bindings (clang.cindex) and the library's development headers. The library is looked for in
the directories of HOSTLIB_GEN_LIBDIR (separated as PATH is), then the system's. The generator is run by hand when a
library is added or its API changes, and its output is checked in: building Darling does not need it.

For a library with a darwin-arm64 directive, set HOSTLIB_GEN_DARWIN_ARM64_FLAGS to its ARM64 Mach-O header search flags.
Point to Darwin's C library headers first, followed by any host library headers.
Use darwin-arm64-skip for a function whose Darwin declaration cannot use the same
type description, such as a function taking the platform-specific va_list or FILE*.
"""

import os
import re
import shlex
import subprocess
import sys
import tempfile

import clang.cindex as ci

K = ci.TypeKind
ABIS = ("i386", "x86_64", "ppc32")
SINT = {K.CHAR_S, K.SCHAR, K.SHORT, K.INT, K.LONG, K.LONGLONG, K.INT128, K.WCHAR}
UINT = {K.CHAR_U, K.UCHAR, K.USHORT, K.UINT, K.ULONG, K.ULONGLONG, K.UINT128, K.BOOL, K.CHAR16, K.CHAR32}
FLOAT = {K.FLOAT, K.DOUBLE, K.LONGDOUBLE}
CHARS = {K.CHAR_S, K.SCHAR, K.CHAR_U, K.UCHAR}

ANN_WORDS = {"in": "EMU_HL_A_IN", "out": "EMU_HL_A_OUT", "inout": "EMU_HL_A_INOUT", "string": "EMU_HL_A_STRING",
             "count": "EMU_HL_A_COUNT_ARG", "n": "EMU_HL_A_COUNT_CONST", "release": "EMU_HL_A_RELEASE",
             "keep": "EMU_HL_A_KEEP", "sizeof": "EMU_HL_A_SIZEOF", "asis": "EMU_HL_A_ASIS", "upto": "EMU_HL_A_COUNT_UPTO",
             "countp": "EMU_HL_A_COUNT_DEREF"}


def die(msg):
    sys.stderr.write("hostlib-gen: %s\n" % msg)
    sys.exit(1)


def read_config(path, cfg=None, imported=False):
    if cfg is None:
        cfg = {"includes": [], "cflags": [], "fn": {}, "field": {}, "asis": [], "hostowned": [], "type": [], "view": {}, "library": None,
               "soname": None, "source": [], "field_opt": set(),
               "darwin-arm64": False, "darwin-arm64-skip": []}
    for n, line in enumerate(open(path), 1):
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        word, _, rest = line.partition(" ")
        rest = rest.strip()
        if imported and word in ("library", "soname", "fn", "import", "darwin-arm64", "darwin-arm64-skip"):
            die("%s:%d: %s is not allowed in an imported file" % (path, n, word))
        if word in ("library", "soname"):
            cfg[word] = rest
        elif word == "darwin-arm64" and not rest:
            cfg[word] = True
        elif word == "darwin-arm64-skip" and rest:
            cfg[word].append(rest)
        elif word == "import":
            read_config(os.path.join(os.path.dirname(path), rest), cfg, True)
        elif word == "view":
            tag, _, typedef = rest.rpartition(" ")
            if not tag:
                die("%s:%d: view needs a struct and a typedef" % (path, n))
            cfg["view"][tag.strip()] = typedef
        elif word == "include":
            if rest not in cfg["includes"]:
                cfg["includes"].append(rest)
        elif word == "source":
            cfg["source"].append(rest)
        elif word == "cflags":
            cfg["cflags"] += rest.split()
        elif word in ("asis", "type"):
            if rest not in cfg[word]:
                cfg[word].append(rest)
        elif word == "hostowned":
            if (rest, imported) not in cfg[word]:
                cfg[word].append((rest, imported))
        elif word == "field":
            # field <struct tag> <field> count=<sibling field>|count=<n>|string
            tag, fname, ann = rest.rsplit(None, 2) if rest.count(" ") >= 2 else (None, None, None)
            if tag is None:
                die("%s:%d: field needs a struct, a field and an annotation" % (path, n))
            cfg["field"][(tag, fname)] = ann
            if imported:
                cfg["field_opt"].add((tag, fname))
        elif word == "fn":
            name, *anns = rest.split()
            cfg["fn"][name] = anns
        else:
            die("%s:%d: unknown directive %r" % (path, n, word))
    if not imported and (not cfg["library"] or not cfg["soname"]):
        die("%s: needs library and soname" % path)
    return cfg


def exported_functions(soname):
    path = None
    # HOSTLIB_GEN_LIBDIR (directories, separated as PATH is) is searched first: a library that Darling builds itself, such as
    # libdarling-m68k.so, is in no system directory
    dirs = [d for d in os.environ.get("HOSTLIB_GEN_LIBDIR", "").split(os.pathsep) if d]
    for d in dirs + ["/usr/lib", "/usr/lib64", "/usr/lib/x86_64-linux-gnu", "/lib/x86_64-linux-gnu"]:
        if os.path.exists(os.path.join(d, soname)):
            path = os.path.join(d, soname)
            break
    if path is None:
        die("cannot find %s" % soname)
    out = subprocess.run(["nm", "-D", "--defined-only", path], capture_output=True, text=True, check=True).stdout
    return sorted({l.split()[-1].split("@")[0] for l in out.splitlines() if re.search(r" [TtWi] ", l)})


def parse(src, target, extra):
    resource = subprocess.run(["clang", "-print-resource-dir"], capture_output=True, text=True).stdout.strip()
    args = ["-target", target, "-std=gnu11", "-resource-dir", resource] + extra
    tu = ci.Index.create().parse("hostlib.c", args=args, unsaved_files=[("hostlib.c", src)])
    errors = [d for d in tu.diagnostics if d.severity >= ci.Diagnostic.Error]
    if errors:
        die("%s: %s" % (target, errors[0]))
    return tu


class Types:
    def __init__(self, field_anns, views):
        self.field_anns = dict(field_anns)
        self.views = views   # struct spelling -> (x86_64 type, i386 type) of the layout it is described with
        self.types = []      # dicts
        self.fields = []
        self.params = []
        self.by_key = {}

    def key(self, t64, t32):
        c = t64.get_canonical()
        if c.kind == K.RECORD:
            return ("rec", c.get_declaration().get_usr() or c.spelling)
        # with the i386 type: one x86_64 type can be two i386 ones (unsigned long is uint64_t, and also uintptr_t)
        return ("t", c.spelling, t32.get_canonical().spelling)

    def intern(self, t64, t32):
        c64, c32 = t64.get_canonical(), t32.get_canonical()
        k = self.key(t64, t32)
        if k in self.by_key:
            return self.by_key[k]
        idx = len(self.types)
        entry = {"kind": None, "flags": [], "ref": 0, "first": 0, "count": 0, "name": c64.spelling,
                 "size": [0, 0, 0], "align": [0, 0, 0]}
        self.types.append(entry)
        self.by_key[k] = idx
        view = self.views.get(c64.spelling.replace("const ", "")) if c64.kind == K.RECORD else None
        if view is not None:
            c64, c32 = view
        kind = c64.kind
        if kind == K.ENUM:
            u64 = c64.get_declaration().enum_type.get_canonical()
            kind = u64.kind
        if kind == K.VOID:
            entry["kind"] = "VOID"
        elif kind in SINT or kind in UINT:
            entry["kind"] = "SINT" if kind in SINT else "UINT"
            if kind in CHARS:
                entry["flags"].append("EMU_HL_F_CHAR")
        elif kind in FLOAT:
            entry["kind"] = "FLOAT"
        elif kind == K.POINTER:
            entry["kind"] = "POINTER"
            entry["ref"] = self.intern(c64.get_pointee(), c32.get_pointee())
            if c64.get_pointee().is_const_qualified():
                entry["flags"].append("EMU_HL_F_CONST")
        elif kind in (K.CONSTANTARRAY, K.INCOMPLETEARRAY):
            entry["kind"] = "ARRAY"
            entry["ref"] = self.intern(c64.element_type, c32.element_type)
            entry["count"] = c64.get_array_size() if kind == K.CONSTANTARRAY else 0
        elif kind == K.RECORD:
            decl = c64.get_declaration()
            decl = decl.get_definition() or decl
            f64 = list(c64.get_fields())
            f32 = list(c32.get_fields())
            if not decl.is_definition():
                entry["kind"] = "OPAQUE"
            elif len(f64) != len(f32):
                # a struct the C library defines per architecture (struct stat): not described
                entry["kind"] = "FOREIGN"
            else:
                entry["kind"] = "UNION" if decl.kind == ci.CursorKind.UNION_DECL else "STRUCT"
                rows = []
                tag = entry["name"].replace("const ", "").replace("volatile ", "")
                names = [a.spelling for a in f64]
                for a, b in zip(f64, f32):
                    rows.append({"name": a.spelling, "bits": a.get_bitfield_width() if a.is_bitfield() else 0,
                                 "off": [b.get_field_offsetof(), a.get_field_offsetof(), 0],
                                 "type": self.intern(a.type, b.type), "count": "0", "ann": "0"})
                    ann = self.field_anns.pop((tag, a.spelling), None)
                    if ann is None:
                        continue
                    m = re.fullmatch(r"count=(\w+)", ann)
                    if ann == "string":
                        rows[-1]["ann"] = "EMU_HL_FA_STRING"
                    elif ann == "guestwrites":
                        rows[-1]["ann"] = "EMU_HL_FA_GUEST_WRITES"
                    elif m and m.group(1).isdigit():
                        rows[-1]["ann"], rows[-1]["count"] = "EMU_HL_FA_COUNT_CONST", m.group(1)
                    elif m and m.group(1) in names:
                        rows[-1]["ann"], rows[-1]["count"] = "EMU_HL_FA_COUNT_FIELD", str(names.index(m.group(1)))
                    else:
                        die("%s.%s: bad field annotation %r" % (tag, a.spelling, ann))
                entry["first"] = len(self.fields)
                entry["count"] = len(rows)
                self.fields += rows
                if any(r["bits"] for r in rows):
                    entry["flags"].append("EMU_HL_F_BITFIELDS")
                if any(r["ann"] == "EMU_HL_FA_GUEST_WRITES" for r in rows):
                    entry["flags"].append("EMU_HL_F_GUEST_WRITES")
        elif kind in (K.FUNCTIONPROTO, K.FUNCTIONNOPROTO):
            entry["kind"] = "FUNCTION"
            entry["ref"] = self.intern(c64.get_result(), c32.get_result())
            a64 = list(c64.argument_types()) if kind == K.FUNCTIONPROTO else []
            a32 = list(c32.argument_types()) if kind == K.FUNCTIONPROTO else []
            ids = [self.intern(a, b) for a, b in zip(a64, a32)]
            entry["first"] = len(self.params)
            entry["count"] = len(ids)
            self.params += ids
            if kind == K.FUNCTIONPROTO and c64.is_function_variadic():
                entry["flags"].append("EMU_HL_F_VARIADIC")
        else:
            die("unsupported type %s (%s)" % (c64.spelling, kind))
        if entry["kind"] not in ("VOID", "OPAQUE", "FUNCTION", "FOREIGN"):
            entry["size"][0], entry["align"][0] = max(c32.get_size(), 0), max(c32.get_align(), 0)
            entry["size"][1], entry["align"][1] = max(c64.get_size(), 0), max(c64.get_align(), 0)
        return idx

    # Darwin ppc32: ILP32, big-endian, _Bool and enums 4 bytes, long double 16; in a struct, a member after the first
    # is aligned to at most 4, and a struct whose first member wants 8 is 8-aligned ("power" alignment). Bitfields are
    # allocated from the most significant bit: a field does not straddle a unit as large as its type's alignment, and
    # its offset is counted in bits from the most significant bit of the struct's first byte. hostlib-ppc-check.py
    # checks the result against the compiler.
    def ppc32(self):
        done = {}

        def natural(i):
            t = self.types[i]
            if i in done:
                return done[i]
            done[i] = (0, 0)
            k = t["kind"]
            if k in ("SINT", "UINT", "FLOAT"):
                size = t["size"][0]
                if t["name"] in ("_Bool",):
                    size = 4
                if k == "FLOAT" and size > 8:
                    size = 16
                r = (size, min(size, 16))
            elif k == "POINTER":
                r = (4, 4)
            elif k == "ARRAY":
                s, a = natural(t["ref"])
                r = (s * t["count"], a)
            elif k in ("STRUCT", "UNION"):
                pos = size = 0      # in bits
                align = 1
                ok = True
                for n in range(t["count"]):
                    f = self.fields[t["first"] + n]
                    s, a = natural(f["type"])
                    if s == 0 and self.types[f["type"]]["kind"] != "ARRAY":
                        ok = False
                        break
                    emb = a if n == 0 else min(a, 4)
                    if k == "UNION":
                        f["off"][2] = 0
                        size = max(size, f["bits"] or s * 8)
                        align = max(align, emb)
                        continue
                    if f["bits"]:
                        unit = emb * 8
                        if pos // unit != (pos + f["bits"] - 1) // unit:
                            pos = (pos + unit - 1) // unit * unit
                        f["off"][2] = pos
                        pos += f["bits"]
                        if f["name"]:
                            align = max(align, emb)
                    else:
                        pos = (pos + emb * 8 - 1) // (emb * 8) * (emb * 8)
                        f["off"][2] = pos
                        pos += s * 8
                        align = max(align, emb)
                    size = pos
                nbytes = (size + 7) // 8
                r = ((nbytes + align - 1) // align * align, align) if ok else (0, 0)
            else:
                r = (0, 0)
            done[i] = r
            return r

        for i, t in enumerate(self.types):
            s, a = natural(i)
            t["size"][2], t["align"][2] = s, a

    def same_flags(self):
        memo = {}

        def same(i):
            if i in memo:
                return memo[i]
            memo[i] = True
            t = self.types[i]
            k = t["kind"]
            if k in ("POINTER", "FUNCTION", "OPAQUE", "VOID", "FOREIGN"):
                r = False
            elif t["size"][0] != t["size"][1] or t["align"][0] != t["align"][1]:
                r = False
            elif k == "ARRAY":
                r = same(t["ref"])
            elif k in ("STRUCT", "UNION"):
                r = all(self.fields[t["first"] + n]["off"][0] == self.fields[t["first"] + n]["off"][1] and
                        same(self.fields[t["first"] + n]["type"]) for n in range(t["count"]))
            else:
                r = True
            memo[i] = r
            return r

        for i, t in enumerate(self.types):
            if same(i):
                t["flags"].append("EMU_HL_F_SAME")

        # the same bytes in the ppc32 and x86_64 ABIs: only data made of bytes, as ppc32 is big-endian
        memo_be = {}

        def same_be(i):
            if i in memo_be:
                return memo_be[i]
            memo_be[i] = True
            t = self.types[i]
            k = t["kind"]
            if t["size"][2] != t["size"][1] or t["size"][2] == 0:
                r = False
            elif k in ("SINT", "UINT"):
                r = t["size"][2] == 1
            elif k == "ARRAY":
                r = same_be(t["ref"])
            elif k in ("STRUCT", "UNION"):
                r = all(self.fields[t["first"] + n]["bits"] == 0 and
                        self.fields[t["first"] + n]["off"][2] == self.fields[t["first"] + n]["off"][1] and
                        same_be(self.fields[t["first"] + n]["type"]) for n in range(t["count"]))
            else:
                r = False
            memo_be[i] = r
            return r

        for i, t in enumerate(self.types):
            if same_be(i):
                t["flags"].append("EMU_HL_F_SAME_PPC32")


class DarwinArm64Layouts:
    def __init__(self, types, views):
        self.types = types
        self.views = views
        self.seen = {}
        self.layouts = [(0, 0)] * len(types.types)
        self.offsets = [0] * len(types.fields)

    def visit(self, idx, guest):
        row = self.types.types[idx]
        name = row["name"]
        guest = guest.get_canonical()
        fingerprint = guest.spelling
        if guest.kind == K.RECORD:
            fingerprint = guest.get_declaration().get_usr() or fingerprint
        if idx in self.seen:
            if self.seen[idx] != fingerprint:
                die("Darwin ARM64 type mismatch for %s: %s versus %s" % (name, self.seen[idx], fingerprint))
            return
        self.seen[idx] = fingerprint

        tag = name.removeprefix("const ").removeprefix("volatile ")
        kind = row["kind"]
        if kind == "FOREIGN":
            die("Darwin ARM64 declaration uses foreign type %s" % name)

        def mismatch():
            die("Darwin ARM64 type mismatch for %s: %s" % (name, guest.spelling))

        if kind in ("STRUCT", "UNION", "OPAQUE"):
            guest = self.views.get(tag, guest)
            if guest.kind != K.RECORD:
                mismatch()
            decl = guest.get_declaration()
            decl = decl.get_definition() or decl
            if kind == "OPAQUE":
                if decl.is_definition():
                    mismatch()
                return
            union = decl.kind == ci.CursorKind.UNION_DECL
            fields = list(guest.get_fields())
            if union != (kind == "UNION") or len(fields) != row["count"]:
                mismatch()
            for field_id, field in enumerate(fields, row["first"]):
                spec = self.types.fields[field_id]
                offset = field.get_field_offsetof()
                if field.spelling != spec["name"] or max(0, field.get_bitfield_width()) != spec["bits"] or offset < 0:
                    die("Darwin ARM64 field mismatch: %s.%s" % (name, spec["name"]))
                self.offsets[field_id] = offset
                self.visit(spec["type"], field.type)
        elif kind == "FUNCTION":
            if guest.kind not in (K.FUNCTIONPROTO, K.FUNCTIONNOPROTO):
                mismatch()
            proto = guest.kind == K.FUNCTIONPROTO
            arguments = list(guest.argument_types()) if proto else []
            if len(arguments) != row["count"] or (proto and guest.is_function_variadic()) != (
                    "EMU_HL_F_VARIADIC" in row["flags"]):
                mismatch()
            self.visit(row["ref"], guest.get_result())
            for i, t in enumerate(arguments, row["first"]):
                self.visit(self.types.params[i], t)
            return
        elif kind == "ARRAY":
            if guest.kind not in (K.CONSTANTARRAY, K.INCOMPLETEARRAY):
                mismatch()
            if (guest.get_array_size() if guest.kind == K.CONSTANTARRAY else 0) != row["count"]:
                mismatch()
            self.visit(row["ref"], guest.element_type)
        elif kind == "POINTER":
            if guest.kind != K.POINTER or guest.get_pointee().is_const_qualified() != (
                    "EMU_HL_F_CONST" in row["flags"]):
                mismatch()
            self.visit(row["ref"], guest.get_pointee())
        elif kind == "VOID":
            if guest.kind != K.VOID:
                mismatch()
            return
        else:
            scalar = guest.get_declaration().enum_type.get_canonical() if guest.kind == K.ENUM else guest
            if scalar.kind not in {"SINT": SINT, "UINT": UINT, "FLOAT": FLOAT}[kind]:
                mismatch()
        self.layouts[idx] = max(0, guest.get_size()), max(0, guest.get_align())


def c_str(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def main():
    if len(sys.argv) != 3:
        die("usage: hostlib-gen.py <library>.hostlib gen/<library>.c")
    cfg = read_config(sys.argv[1])
    src = "".join("#include %s\n" % i for i in cfg["includes"]) + "".join(l + "\n" for l in cfg["source"])
    overlay = tempfile.mkdtemp()
    os.makedirs(os.path.join(overlay, "gnu"))
    open(os.path.join(overlay, "gnu", "stubs-32.h"), "w").close()
    tu64 = parse(src, "x86_64-linux-gnu", cfg["cflags"])
    # the Darwin i386 ABI lays structs out as the System V one does, but its long double has 16 bytes
    tu32 = parse(src, "i386-linux-gnu", ["-I", overlay, "-mlong-double-128"] + cfg["cflags"])

    def functions(tu):
        out = {}
        for c in tu.cursor.walk_preorder():
            if c.kind == ci.CursorKind.FUNCTION_DECL and c.spelling not in out:
                out[c.spelling] = c
        return out

    f64, f32 = functions(tu64), functions(tu32)
    exported = sorted({f for soname in cfg["soname"].split() for f in exported_functions(soname)})
    names = [n for n in exported if n in f64 and n in f32]
    for n in cfg["fn"]:
        if n not in names:
            die("annotated function %s is not an exported function with a prototype" % n)

    views = {}
    for tag, typedef in cfg["view"].items():
        found = []
        for tu in (tu64, tu32):
            c = next((c for c in tu.cursor.walk_preorder()
                      if c.kind == ci.CursorKind.TYPEDEF_DECL and c.spelling == typedef), None)
            if c is None:
                die("view %s: no typedef %s" % (tag, typedef))
            t = c.underlying_typedef_type.get_canonical()
            found.append(t.get_pointee().get_canonical() if t.kind == K.POINTER else t)
        views[tag] = tuple(found)
    types = Types(cfg["field"], views)
    funcs = []
    for n in names:
        funcs.append((n, types.intern(f64[n].type, f32[n].type)))
    # types no function names, which a thunk looks up by name
    wanted = set(cfg["type"])
    named = []
    for c64 in tu64.cursor.walk_preorder():
        if c64.kind == ci.CursorKind.TYPEDEF_DECL and c64.spelling in wanted:
            c32 = next(c for c in tu32.cursor.walk_preorder()
                       if c.kind == ci.CursorKind.TYPEDEF_DECL and c.spelling == c64.spelling)
            named.append((c64.spelling, types.intern(c64.underlying_typedef_type, c32.underlying_typedef_type)))
            wanted.discard(c64.spelling)
    if wanted:
        die("no typedef %s" % ", ".join(sorted(wanted)))
    unused_opt = sorted(k for k in cfg["field_opt"] if k in types.field_anns)
    for k in unused_opt:
        types.field_anns.pop(k)
    if unused_opt and os.environ.get("HOSTLIB_GEN_VERBOSE"):
        sys.stderr.write("hostlib-gen: imported field annotations not used here: %s\n" %
                         ", ".join("%s.%s" % k for k in unused_opt))
    if types.field_anns:
        die("annotated fields of no struct the functions use: %s" %
            ", ".join("%s.%s" % k for k in sorted(types.field_anns)))
    types.ppc32()
    types.same_flags()
    for name in cfg["asis"]:
        hits = [t for t in types.types if t["name"] == name]
        if not hits:
            die("asis type %s is not used by any function" % name)
        for t in hits:
            for flag in ("EMU_HL_F_SAME", "EMU_HL_F_SAME_PPC32"):
                if flag not in t["flags"]:
                    t["flags"].append(flag)
    for name, imported in cfg["hostowned"]:
        hits = [t for t in types.types if t["name"] in (name, "const " + name)]
        if not hits and not imported:
            die("hostowned type %s is not used by any function" % name)
        for t in hits:
            if t["kind"] not in ("STRUCT", "UNION"):
                die("hostowned type %s is not a struct or union" % name)
            if "EMU_HL_F_HOSTOWNED" not in t["flags"]:
                t["flags"].append("EMU_HL_F_HOSTOWNED")

    arm64 = None
    arm64_skips = set(cfg["darwin-arm64-skip"])
    if arm64_skips and not cfg["darwin-arm64"]:
        die("darwin-arm64-skip requires darwin-arm64")
    if cfg["darwin-arm64"]:
        flags = os.environ.get("HOSTLIB_GEN_DARWIN_ARM64_FLAGS")
        if not flags:
            die("darwin-arm64 requires HOSTLIB_GEN_DARWIN_ARM64_FLAGS")
        if arm64_skips - set(names):
            die("unknown Darwin ARM64 functions: %s" % ", ".join(sorted(arm64_skips - set(names))))
        tu = parse(src, "arm64-apple-macos11", shlex.split(flags) + cfg["cflags"])
        arm_functions = functions(tu)
        typedefs = {c.spelling: c.underlying_typedef_type for c in tu.cursor.walk_preorder()
                    if c.kind == ci.CursorKind.TYPEDEF_DECL}
        arm_views = {}
        for tag, typedef in cfg["view"].items():
            if typedef not in typedefs:
                die("Darwin ARM64 has no typedef %s" % typedef)
            t = typedefs[typedef].get_canonical()
            arm_views[tag] = t.get_pointee().get_canonical() if t.kind == K.POINTER else t
        arm64 = DarwinArm64Layouts(types, arm_views)
        for name, tid in funcs:
            if name in arm64_skips:
                continue
            if name not in arm_functions:
                die("Darwin ARM64 has no declaration for %s" % name)
            arm64.visit(tid, arm_functions[name].type)
        for name, tid in named:
            if name not in typedefs:
                die("Darwin ARM64 has no typedef %s" % name)
            arm64.visit(tid, typedefs[name])

    anns = []
    func_rows = []
    for n, tid in funcs:
        first = len(anns)
        nparams = types.types[tid]["count"]
        for a in cfg["fn"].get(n, []):
            m = re.fullmatch(r"(ret|\d+):([a-z]+)(?:=(\d+)(?:\*(\d+))?)?", a)
            if not m or m.group(2) not in ANN_WORDS or (m.group(4) and m.group(2) != "count"):
                die("%s: bad annotation %r" % (n, a))
            arg = 0 if m.group(1) == "ret" else int(m.group(1))
            if arg > nparams:
                die("%s: annotation %r names argument %d of %d" % (n, a, arg, nparams))
            anns.append((arg, ANN_WORDS[m.group(2)], int(m.group(3) or 0)))
            if m.group(4):
                # a product: one count annotation for each factor
                anns.append((arg, ANN_WORDS[m.group(2)], int(m.group(4))))
        func_rows.append((n, tid, first, len(anns) - first))

    lib = cfg["library"]
    ident = re.sub(r"[^A-Za-z0-9_]", "_", lib)
    o = []
    o.append("// Generated by hostlib-gen.py from %s.hostlib: do not edit." % lib)
    o.append("// The functions %s exports, with their types in the i386, x86_64 and ppc32 ABIs." % cfg["soname"])
    o.append("")
    o.append('#include "../../emu_hostlib.h"')
    o.append("")
    o.append("static const struct emu_hl_type types[] = {")
    for i, t in enumerate(types.types):
        flags = " | ".join(t["flags"]) or "0"
        o.append("\t/* %d */ { EMU_HL_%s, %s, %d, %d, %d, { %d, %d, %d }, { %d, %d, %d }, %s }," % (
            i, t["kind"], flags, t["ref"], t["first"], t["count"], *t["size"], *t["align"], c_str(t["name"])))
    o.append("};")
    o.append("")
    o.append("static const struct emu_hl_field fields[] = {")
    for f in types.fields:
        o.append("\t{ %d, %d, %s, %s, { %d, %d, %d }, %s }," % (f["type"], f["bits"], f["ann"], f["count"], *f["off"],
                                                             c_str(f["name"])))
    if not types.fields:
        o.append("\t{ 0, 0, 0, 0, { 0, 0, 0 }, 0 },")
    o.append("};")
    o.append("")
    o.append("static const uint16_t params[] = {")
    for i in range(0, len(types.params), 16):
        o.append("\t" + ", ".join(str(p) for p in types.params[i:i + 16]) + ",")
    if not types.params:
        o.append("\t0,")
    o.append("};")
    o.append("")
    o.append("static const struct emu_hl_ann anns[] = {")
    for a in anns:
        o.append("\t{ %d, %s, %d }," % a)
    if not anns:
        o.append("\t{ 0, 0, 0 },")
    o.append("};")
    o.append("")
    o.append("static const struct emu_hl_named named[] = {")
    for n, tid in sorted(named):
        o.append("\t{ %s, %d }," % (c_str(n), tid))
    if not named:
        o.append("\t{ 0, 0 },")
    o.append("};")
    o.append("")
    o.append("static const struct emu_hl_func funcs[] = {")
    for n, tid, first, count in func_rows:
        o.append("\t{ %s, %d, %d, %d }," % (c_str(n), tid, first, count))
    o.append("};")
    o.append("")
    if arm64 is not None:
        o.append("static const struct emu_hl_type_layout arm64_types[] = {")
        for i in range(0, len(arm64.layouts), 6):
            o.append("\t" + ", ".join("{ %d, %d }" % layout for layout in arm64.layouts[i:i + 6]) + ",")
        o.append("};")
        o.append("static const uint32_t arm64_field_offsets[] = {")
        for i in range(0, len(arm64.offsets), 12):
            o.append("\t" + ", ".join(str(offset) for offset in arm64.offsets[i:i + 12]) + ",")
        if not arm64.offsets:
            o.append("\t0,")
        o.append("};")
        o.append("static const bool arm64_unsupported_functions[sizeof(funcs) / sizeof(funcs[0])] = {")
        if arm64_skips:
            for i, name in enumerate(names):
                if name in arm64_skips:
                    o.append("\t[%d] = true, // %s" % (i, name))
        else:
            o.append("\tfalse,")
        o.append("};")
        o.append("static const struct emu_hl_layout darwin_arm64 = {")
        o.append("\tarm64_types, arm64_field_offsets, arm64_unsupported_functions,")
        o.append("};")
        o.append("")
    o.append("const struct emu_hl_library emu_hl_lib_%s = {" % ident)
    o.append("\t%s, %s," % (c_str(lib), c_str(cfg["soname"])))
    o.append("\ttypes, sizeof(types) / sizeof(types[0]),")
    o.append("\tfields, params, anns,")
    o.append("\tfuncs, sizeof(funcs) / sizeof(funcs[0]),")
    o.append("\tnamed, %d," % len(named))
    if arm64 is not None:
        o.append("\t&darwin_arm64,")
    o.append("};")
    with open(sys.argv[2], "w") as fh:
        fh.write("\n".join(o) + "\n")
    print("%s: %d functions, %d types, %d fields" % (lib, len(func_rows), len(types.types), len(types.fields)))


main()
