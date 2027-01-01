#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Checks that gen/LIB.c is what hostlib-gen.py would write for LIB.hostlib and LIB.h.

    hostlib_gen_check.py LIB [<dir>] [--model] [--write]

hostlib-gen.py needs clang.cindex and Linux's nm -D, so on macOS gen/LIB.c is written by hand in the generator's
format (--write rewrites it from the model below). This rebuilds the table from the header's prototypes and the
.hostlib file's annotations in the generator's order, takes the structs' layouts from the compilers (i386 and x86_64
with Apple clang, ppc32 with the Darwin powerpc-apple-darwin8-gcc under $PPC_PREFIX, found as ppcguest/run.sh finds it,
its sizes read back from a const table in the assembly), builds LIB.c and requires its exports to be exactly the
functions, and fails on any difference, also when a toolchain is missing. It reads the header through the compiler's preprocessor (macros, comments and conditionals are the compiler's) and models
only this library's vocabulary: int32/uint32/uint8/int16/char scalars, pointers to them and to void, flat structs (plain
or typedef, also when the typedef name differs from the tag) with scalars and arrays of them, whose lengths and layouts
the compilers measure. Like the generator it dies on anything outside it, by name: a declaration it does not know, an
annotation of an unknown function or argument. Exit 0 equal, 1 different, 2 unusable.

The generated file includes emu_hostlib.h by a path from tests/mldr/macos/hostlib/gen, which is where it lives."""
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
LIB = sys.argv[1] if len(sys.argv) > 1 else ""
ARGS = sys.argv[2:]
WRITE, MODEL = "--write" in ARGS, "--model" in ARGS
POS = [a for a in ARGS if a not in ("--write", "--model")]
# Where a library's files are when no directory is given: the trivial one has everything beside this script; libdarlinghost's
# description is in the emulator's hostlib directory and its header (the provider's, which this check never edits) elsewhere.
# m68k_bridge's header is the classic lane's (src/startup/mldr/emu/m68k/macos); M68K_BRIDGE_INC names the folder that holds it
# while the two branches are not joined, so a run can read it from git without a copy in this tree.
PROFILES = {"libdarlinghost": dict(dir="../../../../src/startup/mldr/emu/hostlib", inc="../../../../src/desktop-integration/darlinghost/include",
                                   emu="../../emu_hostlib.h"),
            "m68k_bridge": dict(dir="../../../../src/startup/mldr/emu/hostlib", emu="../../emu_hostlib.h",
                                inc=os.environ.get("M68K_BRIDGE_INC") or "../../../../src/startup/mldr/emu/m68k/macos")}
PROF = PROFILES.get(LIB, {}) if not POS else {}
D = POS[0] if POS else os.path.normpath(os.path.join(HERE, PROF.get("dir", ".")))
INC = os.path.normpath(os.path.join(HERE, PROF["inc"])) if PROF else D
EMU_H = PROF.get("emu", "../../../../../src/startup/mldr/emu/emu_hostlib.h")
HL_SLOTS_H = os.path.join(HERE, "../../../../src/startup/mldr/macos/hostlib/hl_slots.h")
HOST_ONLY = ("dh_host_resolve", "dh_bs_look_up", "dh_bs_check_in")  # in the archive and darlinghost_host.h, never in the table
PPC_PREFIX = os.environ.get("PPC_PREFIX", os.path.expanduser("~/src/darling/build-macos/toolchain/prefix"))
CANON = {"int32_t": "int", "uint32_t": "unsigned int", "uint8_t": "unsigned char", "int16_t": "short", "char": "char"}
SCALAR = {"int": (4, 4, "SINT"), "unsigned int": (4, 4, "UINT"), "short": (2, 2, "SINT"), "unsigned char": (1, 1, "UINT"),
          "char": (1, 1, "SINT")}
PRE = "typedef __INT32_TYPE__ int32_t; typedef __UINT32_TYPE__ uint32_t; typedef __INT16_TYPE__ int16_t; typedef __UINT8_TYPE__ uint8_t;\n"
W = {"in": "EMU_HL_A_IN", "out": "EMU_HL_A_OUT", "inout": "EMU_HL_A_INOUT", "string": "EMU_HL_A_STRING", "count": "EMU_HL_A_COUNT_ARG"}


# One row per guest ABI: the column of the tables, the size of a pointer, and how the compiler is asked for a layout.
# A new ABI is a new row (and a new column in emu_hostlib.h).
ABIS = [("i386", 4, lambda st, mem, nm: layout("i386-apple-macos10.6", ["clang"], st, nm)),
        ("x86_64", 8, lambda st, mem, nm: layout("x86_64-apple-macos10.6", ["clang"], st, nm)),
        ("ppc32", 4, lambda st, mem, nm: ppc_layout(st, mem, nm))]
I386, X86_64, PPC32 = 0, 1, 2


def die(m):
    sys.stderr.write("hostlib_gen_check: %s\n" % m)
    sys.exit(2)


def canon(t):
    """'const uint8_t *' -> 'const unsigned char *'"""
    star = t.endswith("*")
    words = t.replace("*", " ").split()
    words = [CANON.get(w, w) for w in words]
    return " ".join(words) + (" *" if star else "")


def layout(target, cc, struct, name):
    r = subprocess.run(cc + ["-target", target, "-ffreestanding", "-S", "-emit-llvm", "-o", os.devnull, "-Xclang",
                       "-fdump-record-layouts", "-x", "c", "-"], input=PRE + struct + ";\nstruct %s x;\n" % name,
                       capture_output=True, text=True)
    out = r.stdout.split("Dumping IRgen")[0]
    offs = [int(m.group(1)) * 8 for m in re.finditer(r"^\s*(\d+) \|   \S.* \w+$", out, re.M)]
    m = re.search(r"sizeof=(\d+), align=(\d+)", out)
    if r.returncode or not m or not offs:
        die("%s: no layout: %s" % (target, r.stderr.strip()[:200]))
    return int(m.group(1)), int(m.group(2)), offs


def ppc_layout(struct, members, name):
    gcc = os.path.join(PPC_PREFIX, "bin/powerpc-apple-darwin8-gcc")
    if not os.access(gcc, os.X_OK):
        die("no %s (tests/mldr/macos/probes/toolchain/run.sh with BUILD_GCC=1, or set PPC_PREFIX)" % gcc)
    vals = ["sizeof(struct %s)" % name, "__alignof__(struct %s)" % name] + ["__builtin_offsetof(struct %s, %s)" % (name, m[1]) for m in members]
    src = PRE + struct + ";\nconst unsigned tbl[] = { %s };\n" % ", ".join(vals)
    r = subprocess.run([gcc, "-S", "-O0", "-ffreestanding", "-x", "c", "-", "-o", "-"], input=src, capture_output=True, text=True)
    nums = [int(x) for x in re.findall(r"^\s*\.long\s+(\d+)\s*$", r.stdout, re.M)]
    if r.returncode or len(nums) != len(vals):
        die("ppc gcc: no table: %s" % r.stderr.strip()[:200])
    return nums[0], nums[1], [o * 8 for o in nums[2:]]


# Stand-ins for the two system headers, in plain C types so that every compiler reads the same tokens.
STUBS = {"stdint.h": "typedef int int32_t; typedef unsigned int uint32_t; typedef short int16_t; typedef unsigned char uint8_t;\n"
                     "typedef long long int64_t; typedef unsigned long long uint64_t;\n",
         "stddef.h": "typedef unsigned long size_t;\n#define offsetof(t, m) __builtin_offsetof(t, m)\n"}
BUILTIN_TYPEDEFS = set(CANON) | {"int64_t", "uint64_t", "size_t"}
TOKEN = re.compile(r"[A-Za-z_]\w*|\d\w*|\"(?:\\.|[^\"\\])*\"|'(?:\\.|[^'\\])*'|==|!=|<=|>=|&&|\|\||<<|>>|->|\S")
OPEN, CLOSE = ("(", "[", "{"), (")", "]", "}")
IDENT = re.compile(r"[A-Za-z_]\w*")
HOSTLIB_WORDS = {"library", "soname", "cflags", "include", "fn"}
ANN_RE = re.compile(r"(\d+):([a-z]+)(?:=(\d+))?")


def exports_check(names):
    """Builds the provider from LIB.c and LIB.h: its exports must be exactly the functions, and it must be
    free of missing prototypes."""
    with tempfile.TemporaryDirectory() as t:
        lib = os.path.join(t, "lib%s.dylib" % LIB)
        r = subprocess.run(["clang", "-dynamiclib", "-Wall", "-Wextra", "-Wmissing-prototypes", "-Werror", "-I", D,
                            os.path.join(D, LIB + ".c"), "-o", lib], capture_output=True, text=True)
        if r.returncode:
            die("%s.c does not build against %s.h: %s" % (LIB, LIB, r.stderr.strip()[:300]))
        out = subprocess.run(["nm", "-gU", lib], capture_output=True, text=True).stdout
    got = sorted(l.split()[-1].lstrip("_") for l in out.splitlines() if " T " in l)
    if got != sorted(names):
        die("the provider exports %s, %s.h declares %s" % (got, LIB, sorted(names)))


def ppc_gcc():
    gcc = os.path.join(PPC_PREFIX, "bin/powerpc-apple-darwin8-gcc")
    if not os.access(gcc, os.X_OK):
        die("no %s (tests/mldr/macos/probes/toolchain/run.sh with BUILD_GCC=1, or set PPC_PREFIX)" % gcc)
    return gcc


# Only compared by the preprocessing check: the provider is built for the host (the default target), so a field under a
# condition that holds only there would exist in it alone.
HOST = [("the host", ["clang", "-ffreestanding"])]


def abi_compilers(*extra):
    """The compilers of the three ABIs, in the order of ABIS; extra: flags for the ppc gcc."""
    return [("i386", ["clang", "-target", "i386-apple-macos10.6", "-ffreestanding"]),
            ("x86_64", ["clang", "-target", "x86_64-apple-macos10.6", "-ffreestanding"]), ("ppc32", [ppc_gcc(), "-ffreestanding"] + list(extra))]


def preprocess(header, incdir):
    """The header's tokens after the preprocessor of each ABI's compiler: comments gone, macros expanded, conditionals
    decided. They must be the same tokens (a field under #ifdef __LP64__ is a different struct on each), else the table
    would describe the host's. <stdint.h> and <stddef.h> are small stand-ins, nothing else is searched. The ppc gcc
    lacks _Static_assert and is told it has it, so that the header's own choice of assert is the same."""
    out = []
    with tempfile.TemporaryDirectory() as t:
        for n, body in STUBS.items():
            open(os.path.join(t, n), "w").write(body)
        for name, cc in abi_compilers("-D__STDC_VERSION__=201112L") + HOST:
            r = subprocess.run(cc + ["-E", "-P", "-nostdinc", "-x", "c", "-I", t, "-I", incdir, header], capture_output=True, text=True)
            if r.returncode:
                die("%s: the preprocessor failed for %s: %s" % (os.path.basename(header), name, r.stderr.strip()[:300]))
            out.append((name, TOKEN.findall(r.stdout)))
    for name, toks in out[1:]:
        if toks != out[0][1]:
            k = next((i for i, (a, b) in enumerate(zip(toks, out[0][1])) if a != b), min(len(toks), len(out[0][1])))
            die("%s reads differently for %s and %s (a conditional on the architecture), near %r" %
                (os.path.basename(header), out[0][0], name, " ".join(out[0][1][max(0, k - 3):k + 3])))
    return out[0][1]


def split0(toks, sep):
    out, cur, depth = [], [], 0
    for t in toks:
        depth += (t in OPEN) - (t in CLOSE)
        if t == sep and depth == 0:
            out.append(cur)
            cur = []
        else:
            cur.append(t)
    return out + [cur]


def nest(toks):
    """The lowest bracket depth of toks: below 0, a ] closes more than the tokens open (int b[2][2] is not one array)."""
    depth = low = 0
    for t in toks:
        depth += (t in OPEN) - (t in CLOSE)
        low = min(low, depth)
    return low


def read_members(lib, sname, body):
    """(type, name, array length expression or None) per field of a struct body (tokens). "int32_t x, y;" is two
    fields; anything that is not a plain field of a CANON type is refused: a dropped field would shift every offset."""
    out = []
    for decl in split0(body, ";"):
        if not decl:
            continue
        ok = decl[0] in CANON and len(decl) > 1
        for dd in split0(decl[1:], ",") if ok else []:
            arr = len(dd) > 3 and dd[1] == "[" and dd[-1] == "]" and nest(dd[2:-1]) >= 0
            ok = ok and IDENT.fullmatch(dd[0]) and (len(dd) == 1 or arr)
            if ok:
                out.append((decl[0], dd[0], " ".join(dd[2:-1]) if arr else None))
        if not ok:
            die("%s: struct %s: %r is outside this model (plain fields of %s)" % (lib, sname, " ".join(decl), "/".join(sorted(CANON))))
    if not out:
        die("%s: struct %s has no fields" % (lib, sname))
    return out


def array_counts(lib, sname, src, members):
    """The compilers' own length of each array field, whatever macros and constant expressions wrote it: {name: the
    length for each ABI}."""
    arrs = [m[1] for m in members if m[2]]
    if not arrs:
        return {}
    vals = ["sizeof(((struct %s *)0)->%s) / sizeof(((struct %s *)0)->%s[0])" % (sname, a, sname, a) for a in arrs]
    per = []
    for name, cc in abi_compilers():
        r = subprocess.run(cc + ["-S", "-O0", "-x", "c", "-", "-o", "-"], input=PRE + src + ";\nconst unsigned tbl[] = { %s };\n" % ", ".join(vals),
                           capture_output=True, text=True)
        nums = [int(x) for x in re.findall(r"^\s*\.long\s+(\d+)\b", r.stdout, re.M)]  # clang adds a "## 0x.." comment
        if r.returncode or len(nums) != len(arrs) or 0 in nums:
            die("%s: struct %s: an array length is outside this model (not a constant, or less than 1) for %s: %s" % (lib, sname, name, r.stderr.strip()[:200]))
        per.append(nums)
    return {a: [p[k] for p in per] for k, a in enumerate(arrs)}


def read_header(lib, path, incdir):
    """-> structs {canonical name: {sname, src, members}}, aliases {spelling: canonical name}, funcs [(name, [param tokens])].
    A struct is known by its typedef name when it has one, else by "struct tag"; every other spelling is an alias. Each
    top-level declaration is a struct, a typedef of one, a function returning int32_t, or a skipped static inline function,
    _Static_assert or stand-in typedef; anything else is refused."""
    toks = preprocess(path, incdir)
    structs, aliases, funcs, i = {}, {}, [], 0

    def bad(d, why=""):
        die("%s: %r is outside this model%s" % (lib, " ".join(d)[:90], why))

    def define(d, tag, tdef, body):
        name = tdef or "struct " + tag
        sname = tag or tdef
        if name in structs:
            bad(d, " (defined twice)")
        members = read_members(lib, sname, body)
        src = "struct %s { %s }" % (sname, " ".join(body))
        counts = array_counts(lib, sname, src, members)
        structs[name] = dict(sname=sname, src=src, members=[(t, n, counts.get(n) if a else None) for t, n, a in members])
        for a in ([tdef] if tdef else []) + (["struct " + tag] if tag else []):
            aliases[a] = name

    while i < len(toks):
        start, depth = i, 0
        while i < len(toks):
            t = toks[i]
            i += 1
            depth += (t in OPEN) - (t in CLOSE)
            if t == "}" and depth == 0 and toks[start] == "static" or t == ";" and depth == 0:
                break
        else:
            bad(toks[start:], " (no end)")
        d = toks[start:i]
        if d[-1] == ";":
            d = d[:-1]
        if not d or d[0] == "_Static_assert" or d[:2] == ["static", "inline"]:
            continue
        if d[0] == "typedef" and d[-1] in BUILTIN_TYPEDEFS and "{" not in d:
            continue
        r = d[1:] if d[0] == "typedef" else d
        if r[:1] == ["struct"] and "{" in r and r.index("{") in (1, 2) and (d[0] == "typedef" or r[-1] == "}"):
            j, close = r.index("{"), len(r) - 1 - r[::-1].index("}")
            if d[0] == "typedef" and (len(r) != close + 2 or not IDENT.fullmatch(r[-1])):
                bad(d)
            define(d, r[1] if j == 2 else None, r[-1] if d[0] == "typedef" else None, r[j + 1:close])
        elif d[0] != "typedef" and "(" in d and d[-1] == ")" and d.index("(") >= 2 and IDENT.fullmatch(d[d.index("(") - 1]):
            p = d.index("(")
            if d[:p - 1] != ["int32_t"]:
                bad(d, " (the result must be int32_t)")
            params = split0(d[p + 1:-1], ",")
            if params in ([[]], [["void"]]):
                bad(d, " (no arguments)")
            funcs.append((d[p - 1], params))
        else:
            bad(d)
    return structs, aliases, funcs, bad


def param_type(toks, structs, aliases, bad):
    """Tokens of one parameter -> (the canonical type name, the parameter's name): "unsigned int", "const unsigned char *", "void *",
    "dh_rect *"."""
    t, name = list(toks), ""
    if len(t) > 1 and IDENT.fullmatch(t[-1]) and t[-2] != "struct" and t[-1] not in CANON and t[-1] != "void" and t[-1] not in aliases:
        t, name = t[:-1], t[-1]
    const = t[:1] == ["const"]
    t = t[const:]
    ptr = t[-1:] == ["*"]
    t = t[:len(t) - ptr]
    base = aliases.get(" ".join(t)) if t[:1] == ["struct"] or len(t) == 1 and t[0] in aliases else (t[0] if len(t) == 1 and (t[0] in CANON or t[0] == "void") else None)
    if base is None or base in structs and not ptr or base == "void" and not ptr:
        bad(toks, " (a parameter is a scalar or a pointer to a scalar, void or flat struct)")
    return "const " * const + CANON.get(base, base) + " *" * ptr, name


def header_asserts(header, incdir):
    """The header's own _Static_assert numbers (sizes and offsets), held by each compiler of the three ABIs."""
    with tempfile.TemporaryDirectory() as t:
        for n, body in STUBS.items():
            open(os.path.join(t, n), "w").write(body)
        for name, cc in abi_compilers():
            r = subprocess.run(cc + ["-fsyntax-only", "-nostdinc", "-I", t, "-I", incdir, "-x", "c", header], capture_output=True, text=True)
            if r.returncode:
                die("%s does not compile for %s, so one of its own size asserts fails: %s" % (os.path.basename(header), name, r.stderr.strip()[:300]))


def check_anns(name, ptypes, anns):
    """Every annotation names an argument of the right kind: a pointer for in/out/inout/count, a const char pointer for
    string, and for count a uint32 value argument."""
    for a in anns:
        m = ANN_RE.fullmatch(a)
        if not m or m.group(2) not in W:
            die("%s: annotation %r is outside this model" % (name, a))
        k, kind, n = int(m.group(1)), m.group(2), int(m.group(3) or 0)
        if not 1 <= k <= len(ptypes):
            die("%s: annotation %r names argument %d of %d" % (name, a, k, len(ptypes)))
        if not ptypes[k - 1].endswith("*") or kind == "string" and ptypes[k - 1] != "const char *":
            die("%s: annotation %r is on argument %d, a %r (outside this model)" % (name, a, k, ptypes[k - 1]))
        if kind == "count" and (not 1 <= n <= len(ptypes) or ptypes[n - 1] != "unsigned int"):
            die("%s: annotation %r: argument %d is not another uint32 value (outside this model)" % (name, a, n))


COUNT_NAME = re.compile(r"bytes|^n_|count|len")  # what the header calls the argument that says how many


def check_rules(fname, ptypes, names, anns, structs):
    """--model: what the header says about each pointer decides what it must be annotated with, so a table cannot drift
    from the header and the .hostlib is not a second copy of it. const: read (an out or inout is wrong); non-const: out or
    inout (an in is wrong, and the bridge would otherwise assume both); a pointer to void or to bytes is several
    elements and needs a count; so does a struct pointer whose name is a plural (rects), else it is one element; the
    count names the uint32 argument right after its pointer, which the header calls a number of bytes or elements."""
    for i, (t, nm) in enumerate(zip(ptypes, names), 1):
        if not t.endswith("*"):
            continue
        have = {m.group(2): int(m.group(3) or 0) for m in map(ANN_RE.fullmatch, anns) if int(m.group(1)) == i}
        const, base = t.startswith("const "), t[:-2].replace("const ", "", 1)
        where = "%s: argument %d (%s %s)" % (fname, i, t, nm)
        if const and ("out" in have or "inout" in have):
            die("%s is const: it is read, not written (outside this model)" % where)
        if not const and ("in" in have or not {"out", "inout"} & set(have)):
            die("%s is not const: it must say out or inout, not in (outside this model)" % where)
        several = base in ("void", "char", "unsigned char") or base in structs and nm.endswith("s")
        if several and "count" not in have:
            die("%s points to several elements and has no count (outside this model)" % where)
        if "count" in have and have["count"] != i + 1:
            die("%s: count names argument %d, not the one after the pointer (outside this model)" % (where, have["count"]))
        if "count" in have and base in structs and not nm.endswith("s"):
            die("%s: a singular struct pointer takes no count (outside this model)" % where)
        if "count" in have and not COUNT_NAME.search(names[have["count"] - 1]):
            die("%s: count names %r, which the header does not call a count (outside this model)" % (where, names[have["count"] - 1]))


def main():
    if not re.fullmatch(r"\w+", LIB) or len(POS) > 1 or len(ARGS) > 3 or any(a.startswith("-") for a in POS):
        die("usage: hostlib_gen_check.py LIB [<dir>] [--model] [--write]")
    if WRITE and os.environ.get("CI"):
        die("--write is refused when CI is set: CI only checks")
    for f in (LIB + ".hostlib",) + (() if MODEL else (LIB + ".c",)):
        if not os.path.isfile(os.path.join(D, f)):
            die("no %s under %s" % (f, D))
    lines = [l.split("#", 1)[0].strip() for l in open(os.path.join(D, LIB + ".hostlib"))]
    for l in lines:
        if l and l.split()[0] not in HOSTLIB_WORDS:
            die(LIB + ".hostlib: directive %r is outside this model" % l)
    one = lambda w: [l.split(None, 1)[1] for l in lines if l.split()[:1] == [w]]
    incs, libs, sonames = one("include"), one("library"), one("soname")
    if len(incs) != 1 or not re.fullmatch(r"<(\w+\.h)>", incs[0]) or len(libs) != 1 or len(sonames) != 1:
        die("%s.hostlib needs one library, one soname and one include <name.h>" % LIB)
    HDR, NAME, SONAME = incs[0][1:-1], libs[0], sonames[0]
    structs, aliases, raw, bad = read_header(HDR, os.path.join(INC, HDR), INC)
    typed = [(n, [param_type(q, structs, aliases, bad) for q in ps]) for n, ps in raw]
    funcs = [(n, [t for t, _ in ps]) for n, ps in typed]
    pnames = {n: [nm for _, nm in ps] for n, ps in typed}
    if not funcs:
        die("%s: no functions" % HDR)
    members = {n: s["members"] for n, s in structs.items()}
    abis = {n: [measure(s["src"], s["members"], s["sname"]) for _, _, measure in ABIS] for n, s in structs.items()}
    for n in structs:
        for ab in abis[n]:
            if len(ab[2]) != len(members[n]):
                die("struct %s: %d fields parsed but %d offsets measured" % (n, len(members[n]), len(ab[2])))
    # One layout and one length for every ABI: the model has no way to say otherwise (sizeof(void *) in a length is the case).
    for sn, ab in abis.items():
        if any(a[:2] != ab[0][:2] or a[2] != ab[0][2] for a in ab):
            die("struct %s differs between the ABIs (size, alignment, offsets): %s (outside this model)" % (sn, [a[:2] for a in ab]))
    for sn, ms in members.items():
        for t, nm, c in ms:
            if c and len(set(c)) != 1:
                die("struct %s: array %s has length %s in the i386, x86_64 and ppc32 ABIs (outside this model)" % (sn, nm, c))
    members = {n: [(t, nm, c[0] if c else None) for t, nm, c in ms] for n, ms in members.items()}
    funcs.sort()
    names = [n for n, _ in funcs]
    anns = {}
    for l in lines:
        if l.startswith("fn "):
            n = l.split()[1]
            if n in HOST_ONLY:
                die("fn %s: a host-only function never goes in the table" % n)
            if n in anns:
                die("fn %s: twice" % n)
            if n not in names:
                die("fn %s: not a function of %s" % (n, HDR))
            anns[n] = l.split()[2:]
    for n in names:
        if n in HOST_ONLY:
            die("%s declares %s, a host-only function" % (HDR, n))
    for n, ps in funcs:
        check_anns(n, ps, anns.get(n, []))
    if NAME != LIB or SONAME != "%s.dylib" % (LIB if LIB.startswith("lib") else "lib" + LIB):
        die("%s.hostlib: library %s and soname %s must follow from the file name (library %s, soname %s.dylib)" %
            (LIB, NAME, SONAME, LIB, LIB if LIB.startswith("lib") else "lib" + LIB))
    slots = open(HL_SLOTS_H).read()
    span = int(re.search(r"^#define HL_LIB_SLOTS (\d+)u$", slots, re.M).group(1))
    if len(names) > span:
        die("%s declares %d functions, and a library has %d trap numbers (hl_slots.h)" % (HDR, len(names), span))
    if not POS and not re.search(r"^#define HL_LIB_(TEST_)?%s \d+u$" % NAME.upper(), slots, re.M):
        die("hl_slots.h gives no index to library %s (HL_LIB_%s, or HL_LIB_TEST_%s for a test library): its numbers would be nobody's" % (NAME, NAME.upper(), NAME.upper()))
    if MODEL:
        header_asserts(os.path.join(INC, HDR), INC)
        for n in names:
            if n not in anns:
                die("%s: %s has no fn line in %s.hostlib" % (HDR, n, LIB))
        for n, ps in funcs:
            check_rules(n, ps, pnames[n], anns[n], structs)
        print("skipped: exports_check (--model: there is no provider source for %s)" % LIB)
        print("ok: model of %s: %d functions with valid annotations, %d structs equal in the i386, x86_64 and ppc32 ABIs, "
              "and the header's own size asserts hold in all three" % (HDR, len(funcs), len(structs)))
    else:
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
        elif n in structs:
            sn = n
            idx = by[n] = add(name=n, kind="STRUCT", size=[a[0] for a in abis[sn]], align=[a[1] for a in abis[sn]])
            types[idx].update(first=len(fields), count=len(members[sn]))
            for k, (t, nm, arr) in enumerate(members[sn]):
                t = CANON[t]
                fields.append((intern(t + "[%d]" % arr if arr else t), nm, [a[2][k] for a in abis[sn]]))
        elif n.startswith("const ") and n[6:] in structs:
            b = intern(n[6:])  # the pointee's qualified copy: the same fields, its own name
            idx = by[n] = add(name=n, kind="STRUCT", size=types[b]["size"], align=types[b]["align"],
                              first=types[b]["first"], count=types[b]["count"])
        elif n.endswith("]"):
            count = int(n.split("[")[1][:-1])
            idx = by[n] = add(name=n, kind="ARRAY", count=count)
            e = types[idx]["ref"] = intern(n.split("[")[0])
            types[idx].update(size=[sz * count for sz in types[e]["size"]], align=types[e]["align"])
        elif n in ("void", "const void"):
            idx = by[n] = add(name=n, kind="VOID")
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
            m = ANN_RE.fullmatch(a)
            o.append("\t{ %s, %s, %s }," % (m.group(1), W[m.group(2)], m.group(3) or 0))
            n += 1
        frows.append((name, tid, first, n - first))
    o += ["};", "", "static const struct emu_hl_named named[] = {", "\t{ 0, 0 },", "};", "",
          "static const struct emu_hl_func funcs[] = {"]
    o += ["\t{ %s, %d, %d, %d }," % (ref(nm), t, f, c) for nm, t, f, c in frows]
    o += ["};", "", "const struct emu_hl_library emu_hl_lib_%s = {" % NAME, '\t"%s", "%s", strings,' % (NAME, SONAME),
          "\ttypes, sizeof(types) / sizeof(types[0]),", "\tfields, params, anns,",
          "\tfuncs, sizeof(funcs) / sizeof(funcs[0]),", "\tnamed, 0,", "};"]
    head = ["// Written by hand in hostlib-gen.py's format from %s.hostlib and %s (the generator does not run on macOS):" % (LIB, HDR),
            "// hostlib_gen_check.py rebuilds it and fails on any difference, so change it with that script's --write.",
            "// The functions %s exports, with their types in the i386, x86_64 and ppc32 ABIs." % SONAME, "",
            '#include "%s"' % EMU_H, "", "static const char strings[] ="]
    # Several strings to a line (hostlib-gen.py writes one per line): a large library's table must fit a file.
    row = ""
    for s_ in offs:
        piece = '"%s\\0"' % s_
        if row and len(row) + len(piece) + 1 > 118:
            head.append("\t" + row)
            row = ""
        row += (" " if row else "") + piece
    head += ["\t" + row, "\t;", ""]
    want = "\n".join(head + o) + "\n"
    if WRITE:
        open(os.path.join(D, "gen/%s.c" % LIB), "w").write(want)
        print("wrote %s" % os.path.join(D, "gen/%s.c" % LIB))
        sys.exit(3)
    if not os.path.isfile(os.path.join(D, "gen/%s.c" % LIB)):
        die("no gen/%s.c under %s (--write writes it)" % (LIB, D))
    have = open(os.path.join(D, "gen/%s.c" % LIB)).read()
    if want == have:
        print("ok: gen/%s.c matches %s.hostlib and the compilers' layouts" % (LIB, LIB))
        return
    import difflib
    sys.stdout.writelines(list(difflib.unified_diff(have.splitlines(True), want.splitlines(True), "gen/%s.c" % LIB, "expected"))[:40])
    print("FAIL: gen/%s.c differs from %s.hostlib" % (LIB, LIB))
    sys.exit(1)


main()
