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

"""Checks the ppc32 column of a host-library description against the PowerPC compiler.

    hostlib-ppc-check.py <library>.hostlib gen/<library>.c -- <ppc compiler and its flags>

hostlib-gen.py computes the ppc32 layouts from Darwin's rules; this compiles a probe of every struct, union and
scalar type of the description with the compiler the ppc slice is built with (the library's headers as the ppc code
sees them) and compares: sizes, alignments, field offsets, and the bit positions of bitfields (from the bytes of a
static initializer that sets one bitfield, in the compiler's assembly). It prints the differences and exits with 1
if there are any. Types the compiler does not know with the guest's headers (a struct of the host's C library, such
as struct _IO_FILE) are listed and skipped: a function that needs one converted cannot be called from ppc code
anyway.

The compiler flags must make the library's headers reachable after the guest's C library headers, e.g.
"-idirafter /usr/include -idirafter /usr/include/freetype2" for FreeType (the -I flags of the .hostlib file are
added as -idirafter). Without the library's headers (not installed on the host), it exits with 77, which ctest
reports as skipped.
"""

import os
import re
import subprocess
import sys
import tempfile


def die(msg):
    sys.stderr.write("hostlib-ppc-check: %s\n" % msg)
    sys.exit(2)


def read_hostlib(path, cfg=None):
    if cfg is None:
        cfg = {"includes": [], "cflags": [], "source": [], "view": {}}
    for line in open(path):
        line = line.split("#", 1)[0].strip()
        word, _, rest = line.partition(" ")
        rest = rest.strip()
        if word == "include" and rest not in cfg["includes"]:
            cfg["includes"].append(rest)
        elif word == "cflags":
            cfg["cflags"] += rest.split()
        elif word == "source":
            cfg["source"].append(rest)
        elif word == "view":
            tag, _, typedef = rest.rpartition(" ")
            cfg["view"][tag.strip()] = typedef
        elif word == "import":
            read_hostlib(os.path.join(os.path.dirname(path), rest), cfg)
    return cfg


def unquote(s):
    return s[1:-1].replace('\\"', '"').replace("\\\\", "\\")


def read_tables(path):
    text = open(path).read()
    types, fields = [], []
    type_re = re.compile(r'\{ EMU_HL_(\w+), ([^,]+), (\d+), (\d+), (\d+), \{ (\d+), (\d+), (\d+) \}, '
                         r'\{ (\d+), (\d+), (\d+) \}, ("(?:[^"\\]|\\.)*") \},')
    field_re = re.compile(r'^\t\{ (\d+), (\d+), (\w+), (\d+), \{ (\d+), (\d+), (\d+) \}, ("(?:[^"\\]|\\.)*") \},',
                          re.M)
    for m in type_re.finditer(text):
        types.append({"kind": m.group(1), "flags": m.group(2), "ref": int(m.group(3)), "first": int(m.group(4)),
                      "count": int(m.group(5)), "size": [int(m.group(i)) for i in (6, 7, 8)],
                      "align": [int(m.group(i)) for i in (9, 10, 11)], "name": unquote(m.group(12))})
    for m in field_re.finditer(text):
        fields.append({"type": int(m.group(1)), "bits": int(m.group(2)),
                       "off": [int(m.group(i)) for i in (5, 6, 7)], "name": unquote(m.group(8))})
    if not types:
        die("%s: no types" % path)
    return types, fields


def c_spelling(types, fields, views):
    """A C spelling for each struct, union and scalar type that has one: its own name, or for an unnamed one,
    __typeof__ of a field of a type that has a spelling; a struct the headers leave undefined and the description
    shows with the layout of a pointer typedef (a view), through that typedef."""
    spell = {}
    for i, t in enumerate(types):
        n = t["name"]
        if "(unnamed" in n or "(anonymous" in n or "::" in n:
            continue
        view = views.get(n.replace("const ", ""))
        if view is not None and t["kind"] in ("STRUCT", "UNION"):
            spell[i] = "__typeof__(*(%s)0)" % view
            continue
        if t["kind"] in ("STRUCT", "UNION", "SINT", "UINT", "FLOAT", "POINTER"):
            spell[i] = n
    changed = True
    while changed:
        changed = False
        for i, t in enumerate(types):
            if i not in spell or t["kind"] not in ("STRUCT", "UNION"):
                continue
            for f in fields[t["first"]:t["first"] + t["count"]]:
                if f["type"] not in spell and f["name"] and types[f["type"]]["kind"] in ("STRUCT", "UNION"):
                    spell[f["type"]] = "__typeof__(((%s*)0)->%s)" % (spell[i], f["name"])
                    changed = True
    return spell


def main():
    args = sys.argv[1:]
    if "--" not in args or args.index("--") != 2:
        die("usage: hostlib-ppc-check.py <library>.hostlib gen/<library>.c -- <compiler> [flags...]")
    hostlib, gen, cc = args[0], args[1], args[3:]
    cfg = read_hostlib(hostlib)
    types, fields = read_tables(gen)
    spell = c_spelling(types, fields, cfg["view"])
    extra = []
    for flag in cfg["cflags"]:
        extra += ["-idirafter", flag[2:]] if flag.startswith("-I") else [flag]

    # one probe per line: what it measures, and the C expression (or a bitfield initializer)
    probes = []
    bitprobes = []
    for i, t in enumerate(types):
        # a scalar is named by its host spelling (int64_t is "long"): only enums say what the guest's type is
        if i not in spell or (t["kind"] in ("SINT", "UINT", "FLOAT", "POINTER") and "enum " not in t["name"]):
            continue
        s = spell[i]
        probes.append(("size", i, None, "sizeof(%s)" % s))
        probes.append(("align", i, None, "__alignof__(%s)" % s))
        if t["kind"] not in ("STRUCT", "UNION"):
            continue
        for n in range(t["count"]):
            f = fields[t["first"] + n]
            if not f["name"]:
                continue
            if f["bits"]:
                bitprobes.append((i, n, s, f))
            else:
                probes.append(("off", i, n, "__builtin_offsetof(%s, %s)" % (s, f["name"])))

    head = "".join("#include %s\n" % inc for inc in cfg["includes"]) + "".join(l + "\n" for l in cfg["source"])
    work = tempfile.mkdtemp()
    src = os.path.join(work, "probe.c")
    skipped = set()
    for attempt in range(40):
        lines = [head, "unsigned long probe_values[] = {\n"]
        first_line = head.count("\n") + 2
        index = []
        for k, p in enumerate(probes):
            if k in skipped:
                continue
            lines.append("\t%s,\n" % p[3])
            index.append(k)
        lines.append("};\n")
        bit_first = first_line + len(index) + 1
        bit_index = []
        for k, (ti, n, s, f) in enumerate(bitprobes):
            if ("b", k) in skipped:
                continue
            lines.append("const union { %s s; unsigned char b[sizeof(%s)]; } probe_bits_%d = { .s = { .%s = -1 } };\n"
                         % (s, s, k, f["name"]))
            bit_index.append(k)
        open(src, "w").write("".join(lines))
        r = subprocess.run(cc + extra + ["-S", "-w", "-o", "-", src], capture_output=True, text=True)
        if r.returncode == 0:
            break
        if re.search(r"fatal error: .*: No such file or directory", r.stderr):
            sys.stderr.write(r.stderr)
            sys.stderr.write("hostlib-ppc-check: the library's headers are not installed: skipped\n")
            sys.exit(77)
        bad = set()
        for m in re.finditer(r"probe\.c:(\d+):\d+: error", r.stderr):
            ln = int(m.group(1))
            if first_line <= ln < first_line + len(index):
                bad.add(index[ln - first_line])
            elif bit_first <= ln < bit_first + len(bit_index):
                bad.add(("b", bit_index[ln - bit_first]))
        if not bad:
            sys.stderr.write(r.stderr)
            die("the probe does not compile")
        skipped |= bad
    else:
        die("the probe does not compile after %d attempts" % attempt)

    asm = r.stdout
    if os.environ.get("HOSTLIB_PPC_CHECK_KEEP"):
        open(os.path.join(work, "probe.s"), "w").write(asm)
        sys.stderr.write("hostlib-ppc-check: the probe is in %s\n" % work)
    values = []
    m = re.search(r"^_probe_values:\n((?:\s*\.long\s+\S+\n)+)", asm, re.M)
    if m is None and index:
        die("no probe values in the assembly")
    values = [int(v) for v in re.findall(r"\.long\s+(\S+)", m.group(1))] if index else []
    if len(values) != len(index):
        die("%d probe values for %d probes" % (len(values), len(index)))

    def data_bytes(label):
        m = re.search(r"^_%s:\n((?:\s*\.(?:byte|short|long|space|ascii|align)\b.*\n)+)" % label, asm, re.M)
        if m is None:
            return None
        out = bytearray()
        for line in m.group(1).splitlines():
            d, val = (line.split(None, 1) + [""])[:2]
            val = val.strip()
            if d == ".byte":
                out += bytes(int(v, 0) & 0xff for v in val.split(","))
            elif d == ".short":
                out += b"".join((int(v, 0) & 0xffff).to_bytes(2, "big") for v in val.split(","))
            elif d == ".long":
                out += b"".join((int(v, 0) & 0xffffffff).to_bytes(4, "big") for v in val.split(","))
            elif d == ".space":
                out += bytes(int(val.split(",")[0], 0))
            elif d == ".ascii":
                out += val[1:-1].encode().decode("unicode_escape").encode("latin-1")
        return bytes(out)

    errors = []
    for k, v in zip(index, values):
        what, ti, n, expr = probes[k]
        t = types[ti]
        if what == "size" and t["size"][2] != v:
            errors.append("%s: size %d, the compiler says %d" % (t["name"], t["size"][2], v))
        elif what == "align" and t["align"][2] != v:
            errors.append("%s: alignment %d, the compiler says %d" % (t["name"], t["align"][2], v))
        elif what == "off":
            f = fields[t["first"] + n]
            if f["off"][2] != v * 8:
                errors.append("%s.%s: offset %d, the compiler says %d" % (t["name"], f["name"], f["off"][2] // 8, v))
    for k in bit_index:
        ti, n, s, f = bitprobes[k]
        b = data_bytes("probe_bits_%d" % k)
        if b is None:
            errors.append("%s.%s: no bytes for the bitfield probe" % (types[ti]["name"], f["name"]))
            continue
        bits = [i for i in range(len(b) * 8) if b[i // 8] & (0x80 >> (i % 8))]
        want = list(range(f["off"][2], f["off"][2] + f["bits"]))
        if bits != want:
            errors.append("%s.%s: bits %s (from the most significant bit of byte 0), the compiler says %s" % (
                types[ti]["name"], f["name"], "%d-%d" % (want[0], want[-1]),
                "%d-%d" % (bits[0], bits[-1]) if bits else "none"))
    missing = sorted({types[probes[k][1]]["name"] for k in skipped if not isinstance(k, tuple)} |
                     {types[bitprobes[k[1]][0]]["name"] for k in skipped if isinstance(k, tuple)})
    for e in errors:
        print(e)
    print("%s: %d types and %d fields checked, %d bitfields, %d differences; not in the guest's headers: %s" % (
        os.path.basename(gen), sum(1 for k in index if probes[k][0] == "size"),
        sum(1 for k in index if probes[k][0] == "off"), len(bit_index), len(errors), ", ".join(missing) or "none"))
    sys.exit(1 if errors else 0)


main()
