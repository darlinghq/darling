#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Checks that gen/trivial.c is what hostlib-gen.py would write for trivial.hostlib and trivial.h.

    trivial_gen_check.py [<dir> | --write]

hostlib-gen.py needs clang.cindex and Linux's nm -D, so on macOS gen/trivial.c is written by hand in the generator's
format (--write rewrites it from the model below). This rebuilds the table from the header's prototypes and the
.hostlib file's annotations in the generator's order, takes the struct's layouts from the compilers (i386 and x86_64
with Apple clang, ppc32 with the Darwin powerpc-apple-darwin8-gcc under $PPC_PREFIX, found as ppcguest/run.sh finds it,
its sizes read back from a const table in the assembly), builds trivial.c and requires its exports to be exactly the
functions, and fails on any difference, also when a toolchain is missing. It models only this library's vocabulary
(int32/uint32/uint8 scalars, pointers, one flat struct) and, like the generator, dies on anything outside it: a header
line it does not know, an annotation of an unknown function or argument. Exit 0 equal, 1 different, 2 unusable.

The generated file includes emu_hostlib.h by a path from tests/mldr/macos/hostlib/gen, which is where it lives."""
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ARGS = sys.argv[1:]
WRITE = ARGS == ["--write"]
D = ARGS[0] if len(ARGS) == 1 and not WRITE else HERE
PPC_PREFIX = os.environ.get("PPC_PREFIX", os.path.expanduser("~/src/darling/build-macos/toolchain/prefix"))
CANON = {"int32_t": "int", "uint32_t": "unsigned int", "uint8_t": "unsigned char", "int16_t": "short", "char": "char"}
SCALAR = {"int": (4, 4, "SINT"), "unsigned int": (4, 4, "UINT"), "short": (2, 2, "SINT"), "unsigned char": (1, 1, "UINT"),
          "char": (1, 1, "SINT")}
PRE = "typedef __INT32_TYPE__ int32_t; typedef __UINT32_TYPE__ uint32_t; typedef __INT16_TYPE__ int16_t; typedef __UINT8_TYPE__ uint8_t;\n"
W = {"in": "EMU_HL_A_IN", "out": "EMU_HL_A_OUT", "inout": "EMU_HL_A_INOUT", "string": "EMU_HL_A_STRING", "count": "EMU_HL_A_COUNT_ARG"}


# One row per guest ABI: the column of the tables, the size of a pointer, and how the compiler is asked for a layout.
# A new ABI is a new row (and a new column in emu_hostlib.h).
ABIS = [("i386", 4, lambda st, mem: layout("i386-apple-macos10.6", ["clang"], st)),
        ("x86_64", 8, lambda st, mem: layout("x86_64-apple-macos10.6", ["clang"], st)),
        ("ppc32", 4, lambda st, mem: ppc_layout(st, mem))]
I386, X86_64, PPC32 = 0, 1, 2


def die(m):
    sys.stderr.write("trivial_gen_check: %s\n" % m)
    sys.exit(2)


def canon(t):
    """'const uint8_t *' -> 'const unsigned char *'"""
    star = t.endswith("*")
    words = t.replace("*", " ").split()
    words = [CANON.get(w, w) for w in words]
    return " ".join(words) + (" *" if star else "")


def layout(target, cc, struct):
    r = subprocess.run(cc + ["-target", target, "-ffreestanding", "-S", "-emit-llvm", "-o", os.devnull, "-Xclang",
                       "-fdump-record-layouts", "-x", "c", "-"], input=PRE + struct + ";\nstruct th_rec x;\n",
                       capture_output=True, text=True)
    out = r.stdout.split("Dumping IRgen")[0]
    offs = [int(m.group(1)) * 8 for m in re.finditer(r"^\s*(\d+) \|   \S.* \w+$", out, re.M)]
    m = re.search(r"sizeof=(\d+), align=(\d+)", out)
    if r.returncode or not m or not offs:
        die("%s: no layout: %s" % (target, r.stderr.strip()[:200]))
    return int(m.group(1)), int(m.group(2)), offs


def ppc_layout(struct, members):
    gcc = os.path.join(PPC_PREFIX, "bin/powerpc-apple-darwin8-gcc")
    if not os.access(gcc, os.X_OK):
        die("no %s (tests/mldr/macos/probes/toolchain/run.sh with BUILD_GCC=1, or set PPC_PREFIX)" % gcc)
    vals = ["sizeof(struct th_rec)", "__alignof__(struct th_rec)"] + ["__builtin_offsetof(struct th_rec, %s)" % m[1] for m in members]
    src = PRE + struct + ";\nconst unsigned tbl[] = { %s };\n" % ", ".join(vals)
    r = subprocess.run([gcc, "-S", "-O0", "-ffreestanding", "-x", "c", "-", "-o", "-"], input=src, capture_output=True, text=True)
    nums = [int(x) for x in re.findall(r"^\s*\.long\s+(\d+)\s*$", r.stdout, re.M)]
    if r.returncode or len(nums) != len(vals):
        die("ppc gcc: no table: %s" % r.stderr.strip()[:200])
    return nums[0], nums[1], [o * 8 for o in nums[2:]]


HEADER_OK = [r"#include <stdint\.h>", r"#(ifndef|define) TRIVIAL_H", r"#endif"]
HOSTLIB_WORDS = {"library", "soname", "cflags", "include", "fn"}


def exports_check(names):
    """Builds the provider from trivial.c and trivial.h: its exports must be exactly the functions, and it must be
    free of missing prototypes."""
    with tempfile.TemporaryDirectory() as t:
        lib = os.path.join(t, "libtrivial.dylib")
        r = subprocess.run(["clang", "-dynamiclib", "-Wall", "-Wextra", "-Wmissing-prototypes", "-Werror", "-I", D,
                            os.path.join(D, "trivial.c"), "-o", lib], capture_output=True, text=True)
        if r.returncode:
            die("trivial.c does not build against trivial.h: %s" % r.stderr.strip()[:300])
        out = subprocess.run(["nm", "-gU", lib], capture_output=True, text=True).stdout
    got = sorted(l.split()[-1].lstrip("_") for l in out.splitlines() if " T " in l)
    if got != sorted(names):
        die("the provider exports %s, trivial.h declares %s" % (got, sorted(names)))


def main():
    if len(ARGS) > 1 or (ARGS and ARGS[0].startswith("-") and not WRITE):
        die("usage: trivial_gen_check.py [<dir> | --write]")
    if WRITE and os.environ.get("CI"):
        die("--write is refused when CI is set: CI only checks")
    for f in ("trivial.hostlib", "trivial.h", "trivial.c"):
        if not os.path.isfile(os.path.join(D, f)):
            die("no %s under %s" % (f, D))
    lines = [l.split("#", 1)[0].strip() for l in open(os.path.join(D, "trivial.hostlib"))]
    for l in lines:
        if l and l.split()[0] not in HOSTLIB_WORDS:
            die("trivial.hostlib: directive %r is outside this model" % l)
    if "include <trivial.h>" not in lines:
        die("trivial.hostlib must include <trivial.h>")
    struct, funcs = None, []
    text = re.sub(r"/\*.*?\*/", "", open(os.path.join(D, "trivial.h")).read(), flags=re.S)
    for raw in text.splitlines():
        l = re.sub(r"//.*", "", raw).strip()
        m = re.fullmatch(r"int32_t (\w+)\((.*)\);", l)
        if not l or any(re.fullmatch(p, l) for p in HEADER_OK):
            continue
        if l.startswith("struct th_rec {") and struct is None:
            struct = l.rstrip(";")
        elif m and m.group(2).strip():
            funcs.append((m.group(1), [canon(re.sub(r"\s*\b\w+$", "", p.strip())) for p in m.group(2).split(",")]))
        else:
            die("trivial.h: line %r is outside this model (only th_rec and int32_t functions)" % l)
    if struct is None or not funcs:
        die("trivial.h: no struct th_rec or no functions")
    members = re.findall(r"(\w+) (\w+)(?:\[(\d+)\])?;", struct)
    abis = [measure(struct, members) for _, _, measure in ABIS]
    funcs.sort()
    names = [n for n, _ in funcs]
    anns = {}
    for l in lines:
        if l.startswith("fn "):
            n = l.split()[1]
            if n not in names:
                die("fn %s: not a function of trivial.h" % n)
            anns[n] = l.split()[2:]
    exports_check(names)

    types, fields, params, by = [], [], [], {}

    def add(**kw):
        types.append(dict(dict(flags=[], ref=0, first=0, count=0, size=[0] * len(ABIS), align=[0] * len(ABIS)), **kw))
        return len(types) - 1

    def intern(n):
        if n in by:
            return by[n]
        if n.startswith("int ("):
            idx = by[n] = add(name=n, kind="FUNCTION")
            args = re.fullmatch(r"int \((.*)\)", n).group(1).split(", ")
            types[idx]["ref"] = intern("int")
            ids = [intern(a) for a in args]
            types[idx].update(first=len(params), count=len(ids))
            params.extend(ids)
        elif n.endswith("*"):
            idx = by[n] = add(name=n, kind="POINTER", size=[p for _, p, _ in ABIS], align=[p for _, p, _ in ABIS],
                              flags=["EMU_HL_F_CONST"] if n.startswith("const ") else [])
            types[idx]["ref"] = intern(n[:-1].strip())
        elif n == "struct th_rec":
            idx = by[n] = add(name=n, kind="STRUCT", size=[a[0] for a in abis], align=[a[1] for a in abis])
            types[idx].update(first=len(fields), count=len(members))
            for k, (t, nm, arr) in enumerate(members):
                t = CANON[t]
                fields.append((intern(t + "[%s]" % arr if arr else t), nm, [a[2][k] for a in abis]))
        elif n.endswith("]"):
            count = int(n.split("[")[1][:-1])
            idx = by[n] = add(name=n, kind="ARRAY", count=count)
            e = types[idx]["ref"] = intern(n.split("[")[0])
            types[idx].update(size=[sz * count for sz in types[e]["size"]], align=types[e]["align"])
        else:
            if n.startswith("const "):
                s, a, k = SCALAR[n[6:]]
                fl = ["EMU_HL_F_CHAR"] if s == 1 else []
            elif n in SCALAR:
                s, a, k = SCALAR[n]
                fl = ["EMU_HL_F_CHAR"] if n in ("char", "unsigned char") else []
            else:
                die("type %r is outside this model" % n)
            idx = by[n] = add(name=n, kind=k, size=[s] * len(ABIS), align=[a] * len(ABIS), flags=fl)
        return idx

    ps_of = dict(funcs)
    rows = [(n, intern("int (%s)" % ", ".join(ps))) for n, ps in funcs]

    def same(i, a, b, bytes_only=False):
        """The same bytes in columns a and b, as hostlib-gen.py's same_flags: sizes, alignments, field offsets."""
        t = types[i]
        if t["kind"] in ("POINTER", "FUNCTION") or t["size"][a] != t["size"][b] or t["align"][a] != t["align"][b]:
            return False
        if t["kind"] in ("SINT", "UINT"):
            return not bytes_only or t["size"][b] == 1
        if t["kind"] == "ARRAY":
            return same(t["ref"], a, b, bytes_only)
        return t["kind"] == "STRUCT" and all(f[2][a] == f[2][b] and same(f[0], a, b, bytes_only)
                                             for f in fields[t["first"]:t["first"] + t["count"]])

    for i, t in enumerate(types):
        if same(i, I386, X86_64):
            t["flags"].append("EMU_HL_F_SAME")
    for i, t in enumerate(types):
        if same(i, PPC32, X86_64, True):
            t["flags"].append("EMU_HL_F_SAME_PPC32")

    offs, size = {}, 0

    def ref(s):
        nonlocal size
        if s not in offs:
            offs[s], size = size, size + len(s.encode()) + 1
        return "%d /* %s */" % (offs[s], s)

    ref("")
    o = ["static const struct emu_hl_type types[] = {"]
    for i, t in enumerate(types):
        o.append("\t/* %d */ { EMU_HL_%s, %s, %d, %d, %d, { %d, %d, %d }, { %d, %d, %d }, %s }," % (
            i, t["kind"], " | ".join(t["flags"]) or "0", t["ref"], t["first"], t["count"], *t["size"], *t["align"], ref(t["name"])))
    o += ["};", "", "static const struct emu_hl_field fields[] = {"]
    o += ["\t{ %d, 0, 0, 0, { %d, %d, %d }, %s }," % (t, *off, ref(nm)) for t, nm, off in fields]
    o += ["};", "", "static const uint16_t params[] = {"]
    o += ["\t" + ", ".join(map(str, params[i:i + 16])) + "," for i in range(0, len(params), 16)]
    o += ["};", "", "static const struct emu_hl_ann anns[] = {"]
    frows, n = [], 0
    for name, tid in rows:
        first = n
        for a in anns.get(name, []):
            m = re.fullmatch(r"(\d+):([a-z]+)(?:=(\d+))?", a)
            if not m or m.group(2) not in W:
                die("%s: annotation %r is outside this model" % (name, a))
            if int(m.group(1)) > len(ps_of[name]):
                die("%s: annotation %r names argument %s of %d" % (name, a, m.group(1), len(ps_of[name])))
            o.append("\t{ %s, %s, %s }," % (m.group(1), W[m.group(2)], m.group(3) or 0))
            n += 1
        frows.append((name, tid, first, n - first))
    o += ["};", "", "static const struct emu_hl_named named[] = {", "\t{ 0, 0 },", "};", "",
          "static const struct emu_hl_func funcs[] = {"]
    o += ["\t{ %s, %d, %d, %d }," % (ref(nm), t, f, c) for nm, t, f, c in frows]
    o += ["};", "", "const struct emu_hl_library emu_hl_lib_trivial = {", '\t"trivial", "libtrivial.dylib", strings,',
          "\ttypes, sizeof(types) / sizeof(types[0]),", "\tfields, params, anns,",
          "\tfuncs, sizeof(funcs) / sizeof(funcs[0]),", "\tnamed, 0,", "};"]
    head = ["// Written by hand in hostlib-gen.py's format from trivial.hostlib and trivial.h (the generator does not run on macOS):",
            "// trivial_gen_check.py rebuilds it and fails on any difference, so change it with that script's --write.",
            "// The functions libtrivial.dylib exports, with their types in the i386, x86_64 and ppc32 ABIs.", "",
            '#include "../../../../../src/startup/mldr/emu/emu_hostlib.h"', "", "static const char strings[] ="]
    head += ["\t\"%s\\0\"" % s for s in offs] + ["\t;", ""]
    want = "\n".join(head + o) + "\n"
    if WRITE:
        open(os.path.join(D, "gen/trivial.c"), "w").write(want)
        print("wrote %s" % os.path.join(D, "gen/trivial.c"))
        sys.exit(3)
    have = open(os.path.join(D, "gen/trivial.c")).read()
    if want == have:
        print("ok: gen/trivial.c matches trivial.hostlib and the compilers' layouts")
        return
    import difflib
    sys.stdout.writelines(list(difflib.unified_diff(have.splitlines(True), want.splitlines(True), "gen/trivial.c", "expected"))[:40])
    print("FAIL: gen/trivial.c differs from trivial.hostlib")
    sys.exit(1)


main()
