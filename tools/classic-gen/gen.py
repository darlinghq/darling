#!/usr/bin/env python3
"""Generate the classic Mac OS (68k) trap, low-memory, layout and procInfo tables.

Input is Multiversal's defs/*.yaml (MIT, https://github.com/autc04/multiversal, pinned in
src/external/multiversal) and optional in-tree declarations for public entries missing there.
Output is C headers written to --out; nothing generated is committed.

Sources of the rules: Inside Macintosh (Operating System Utilities, Trap Manager: trap word
format; PowerPC System Software, Mixed Mode Manager: procInfo bits) and Multiversal's own
cincludes.rb (flag-variant numbering, TrapBits selectors, register codes in MixedMode.yaml).
"""
import argparse
import collections
import glob
import json
import os
import re
import sys

import yaml

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from glue import Glue, GlueError  # noqa: E402
import cfm68k  # noqa: E402
from layout import PASCAL_BYTE1_OFFSET, PASCAL_ENUM1_OFFSET, Excluded, Types  # noqa: E402

# Entries whose comment or name says the value was invented, guessed, read off a disassembly or
# is of unknown provenance are never emitted; low-memory rows citing Private.a (not public) too.
# "does not exist" only counts when the comment names the entry itself: AESizeOfParam carries a stray
# note about AEDeleteAttribute.
GUESS_RE = re.compile(r"made\s*up|guess|disassembl|idunno|who\s*knows|unknown|uknown|not\s+sure|"
                      r"(?P<own>does\s+not\s+exist)", re.I)
PRIVATE_RE = re.compile(r"Private\.a")
TRAPBIT = {"SYSBIT": 0x400, "CLRBIT": 0x200}
KINDS = ("function", "struct", "union", "funptr", "lowmem", "typedef", "enum", "common", "dispatcher", "define")
REG_CODES = {"D0": 0, "D1": 1, "D2": 2, "D3": 3, "A0": 4, "A1": 5, "A2": 6, "A3": 7, "D4": 8,
             "D5": 9, "D6": 10, "D7": 11, "A4": 12, "A5": 13, "A6": 14}
# Trap-word flag bits the opaque Executor stubs honour (IM: Text, Text Utilities: _CmpString and
# _RelString take ,MARKS and ,CASE; IM: Operating System Utilities, Trap Manager: bits 9 and 10).
OPAQUE_FLAGS = {"EqualString": 0x600, "RelString": 0x600}
ONE_BYTE_GUESS = {"enum": "pascal-enum1", "other": "pascal-byte1"}
ONE_BYTE_REASON = {
    "pascal-enum1": "IM documents it as an enumeration: one of fewer than 128 elements is passed as a byte, in the high-order byte, as BOOLEAN (IM: Operating System Utilities, Trap Manager, the note after Table 8-1; IM I-85, I-91)",
    "pascal-byte1": "one-byte type IM does not describe, not known to be an enumeration: taken as a subrange, a word with the value in the low-order byte, as Byte (IM I-91; IM: Operating System Utilities, Trap Manager, Table 8-1 and the text after it)"}
STATUS = {"unmapped": 0, "absent": 1, "classic": 2, "darling": 3, "todo": 4}
MAPPED = [s for s in STATUS if s != "unmapped"]


def u16(n):
    """A size for a C unsigned short column."""
    if not 0 <= n <= 0xFFFF:
        raise ValueError("size %d does not fit an unsigned short" % n)
    return n


def c_str(s):
    return "NULL" if s is None else json.dumps(str(s))


def guess_reason(kind, body):
    """Why an entry must not be emitted, or None."""
    names = [] if kind == "enum" else [body.get("name") or ""]  # enum constants such as envMachUnknown are real API
    texts = [body.get("comment")] + [m.get("comment") for m in (body.get("members") or []) + (body.get("values") or [])]
    own = body.get("name") or ""
    why = ["comment or name mentions '%s'" % m.group(0) for t in names + texts
           if (m := GUESS_RE.search(t or "")) and (not m["own"] or own in t)][:1]
    if kind == "lowmem" and PRIVATE_RE.search(body.get("comment") or ""):
        why.append("low-memory global sourced from Private.a (non-public)")
    return "; ".join(why) or None


# libyaml's parser, where PyYAML was built with it: the same safe subset, several times faster than the Python one
YAML_LOADER = getattr(yaml, "CSafeLoader", yaml.SafeLoader)


def load(defs, strict=False):
    """Return (entries, guessed): entries are dicts {kind, body, file, filt}. strict (an in-tree declaration file): an entry that
    names no kind, or that the guess rules would drop, is an error, not skipped."""
    entries, guessed = [], []
    if strict and not os.path.isfile(defs):
        sys.exit("classic-gen: %s: import declaration file not found" % defs)
    for path in [defs] if os.path.isfile(defs) else sorted(glob.glob(os.path.join(defs, "*.yaml"))):
        with open(path) as f:
            doc = yaml.load(f, Loader=YAML_LOADER)
        for e in doc or []:
            kind = next((k for k in KINDS if k in e), None)
            if kind is None or not isinstance(e[kind], dict):
                if strict:
                    sys.exit("classic-gen: %s: entry %r names no kind of %s" % (path, e, "/".join(KINDS)))
                continue
            body, f = e[kind], os.path.basename(path)
            filt = (e.get("only-for") or "").lower(), (e.get("not-for") or "").lower()
            reason = guess_reason(kind, body)
            if reason and strict:
                sys.exit("classic-gen: %s: %s would be dropped: %s" % (path, body.get("name"), reason))
            if reason:
                guessed.append((kind, body.get("name") or body["values"][0]["name"], f, reason))
            else:
                entries.append(dict(kind=kind, body=body, file=f, filt=filt, library=e.get("library")))
    return entries, guessed


def entry_types(e):
    """Type spellings an entry needs sized: lowmem type, function and funptr result and arguments."""
    b = e["body"]
    if e["kind"] == "lowmem":
        return [b["type"]]
    if e["kind"] in ("function", "funptr"):
        return [t for t in [b.get("return")] + [a["type"] for a in b.get("args") or []] if t and t != "..."]
    return []


def trapbit(reg):
    m = re.fullmatch(r"TrapBit<(\w+)>", reg or "")
    return (TRAPBIT[m.group(1)] if m.group(1) in TRAPBIT else int(m.group(1), 0)) if m else 0


def trap_side(entries):
    """One function entry per name, carrying the trap-side (callee) convention.

    Multiversal keeps the caller-side C glue (not-for: executor, Pascal arguments and m68k-inline)
    beside the trap-side entry (only-for: executor, register arguments and returnreg); the trap
    table needs the latter. Yields (entry, signature, opaque): opaque means only an executor_raw
    stub defines the trap, so the word and name come from it and the argument and result types,
    if any, from the non-Executor declaration; the registers are not known."""
    groups = collections.OrderedDict()
    for e in entries:
        if e["kind"] == "function":
            groups.setdefault(e["body"]["name"], []).append(e)
    for g in groups.values():
        side = [x for x in g if x["filt"][0] == "executor"]
        full = next((x for x in side if not x["body"].get("executor_raw")), None)
        other = [x for x in g if x["filt"][0] != "executor"]
        entry = full or (side or g)[0]
        yield entry, (other[0] if bool(side) and not full and other else entry)["body"], bool(side) and not full


def functions(entries):
    """Trap rows, inline rows and dispatcher rows from function entries."""
    disp = {e["body"]["name"]: e["body"] for e in entries if e["kind"] == "dispatcher"}
    traps = []
    inl = [(e["body"]["name"], e["body"].get("return"), e["body"]["inline"], e["file"])
           for e in entries if e["kind"] == "function" and e["body"].get("inline")]
    for e, sig, opaque in trap_side(entries):
        f = e["body"]
        args = [a for a in sig.get("args") or [] if a["type"] != "..."]
        d = disp.get(f.get("dispatcher"))
        word, sel, dname = f.get("trap", d["trap"] if d else None), f.get("selector", -1), f.get("dispatcher")
        if word is None:
            continue
        if d and d["selector-location"] == "TrapBits":  # the selector is part of the trap word
            word, sel, dname = word | sel, -1, None
        reg = bool(f.get("returnreg") or f.get("executor_extras") or any(a.get("register") for a in args))
        row = dict(name=f["name"], word=word, reg=reg, disp=dname, sel=sel, ret=sig.get("return"),
                   retreg=f.get("returnreg"), xonly=opaque, file=e["file"], set=0, extras=f.get("executor_extras"),
                   mask=OPAQUE_FLAGS.get(f["name"], 0) if opaque else sum(trapbit(a.get("register")) for a in args),
                   args=[(a.get("name", ""), a["type"], None if opaque else a.get("register")) for a in args])
        names = f.get("variants") or []
        nbits = len(names).bit_length() - 1
        if names and not all(trapbit(a.get("register")) for a in args[len(args) - nbits:]):
            raise ValueError("%s: variants need %d trailing TrapBit arguments" % (f["name"], nbits))
        for i, vn in enumerate(names):  # variant i sets the flag of argument -1-j for each set bit j of i
            bits = sum(trapbit(args[-1 - j].get("register")) for j in range(nbits) if i >> j & 1)
            traps.append(dict(row, name=vn, word=word | bits, set=bits, args=row["args"][:len(args) - nbits]))
        if not names:
            traps.append(row)
    return traps, inl, sorted(disp.values(), key=lambda d: d["name"])


def emit_traps(out, traps, inl, dispatchers, ty):
    argrows = []
    lines = ["#pragma once", "#include <stddef.h> /* NULL */", "/* generated by tools/classic-gen/gen.py; do not edit */",
             "/* size: the value's size; pushed, value_offset, by_pointer: its Pascal stack slot (IM I-90, I-91), meaningful when",
             "   reg_conv is 0. by_pointer: 0 the value is in the slot, 1 the slot holds a pointer to the value, 2 a pointer to the",
             "   value converted to 10-byte EXTENDED (SINGLE, DOUBLE, COMP) */",
             "struct classic_arg { const char *name, *type; unsigned short size, pushed, value_offset, by_pointer; const char *reg; };",
             "/* Pascal value offset assumed for one-byte enumerations (GrafVerb, DateForm, ...), which IM's table does not cover:",
             "   BOOLEAN is the predefined enumeration (false, true), one byte in storage (IM I-85), and its slot has the value in",
             "   the high-order byte (IM I-91), so the other one-byte ordinals are assumed to follow. Listed in GUESS.tsv as pascal-enum1 */",
             "#define CLASSIC_PASCAL_ENUM1_OFFSET %d" % PASCAL_ENUM1_OFFSET,
             "/* Pascal value offset of a one-byte type IM does not name and that is not known to be an enumeration (ISAType, UInt8, ...):",
             "   a word with the value in the low-order byte, as for Byte (IM I-91; IM: Operating System Utilities, Trap Manager,",
             "   Table 8-1 and the text after it). Listed in GUESS.tsv as pascal-byte1. Signed bytes are not of this kind (layout.py) */",
             "#define CLASSIC_PASCAL_BYTE1_OFFSET %d" % PASCAL_BYTE1_OFFSET,
             "/* flags_set: TrapBit flags this entry puts in the trap word; flags_mask: all flags the trap takes */",
             "/* reg_conv: 0 Pascal stack, 1 register, 2 unknown (opaque Executor stub: types only, no registers) */",
             "struct classic_trap { const char *name; unsigned short word, index; unsigned char toolbox, reg_conv, xonly /* only an opaque Executor stub: no signature */, status;",
             "  unsigned short flags_set, flags_mask, first_arg, nargs; const char *dispatcher; unsigned int selector, has_selector;",
             "  const char *ret; unsigned short ret_size, ret_pushed, ret_value_offset, ret_by_pointer; const char *ret_reg; };",
             "struct classic_dispatcher { const char *name; unsigned short word; const char *selector_location; };",
             "struct classic_inline { const char *name, *ret, *expr; int lowmem_addr, lowmem_size; };",
             "enum { CLASSIC_UNMAPPED, CLASSIC_ABSENT, CLASSIC_NATIVE, CLASSIC_DARLING, CLASSIC_TODO };", ""]
    rows, enum1 = [], {}
    for t in traps:
        first = len(argrows)
        for n, typ, reg in t["args"]:
            argrows.append("  {%s, %s, %d, %d, %d, %d, %s}," % (c_str(n), c_str(typ), u16(ty.size(typ)), *ty.slot(typ), c_str(reg)))
        ret = (u16(ty.size(t["ret"])), *ty.slot(t["ret"])) if t["ret"] else (0, 0, 0, 0)
        if not t["reg"] and not t["xonly"]:  # only Pascal slots depend on the assumption
            for typ in [a[1] for a in t["args"]] + [t["ret"]]:
                if typ and ty.one_byte_kind(typ) in ONE_BYTE_GUESS:
                    enum1[typ] = (ONE_BYTE_GUESS[ty.one_byte_kind(typ)], ty.files.get(typ, ""))
        tb = bool(t["word"] & 0x800)
        rows.append("  {%s, 0x%04X, %d, %d, %d, %d, %d, 0x%X, 0x%X, %d, %d, %s, 0x%XU, %d, %s, %d, %d, %d, %d, %s}," % (
            c_str(t["name"]), t["word"], t["word"] & (0x3FF if tb else 0xFF), tb, 2 if t["xonly"] else t["reg"], t["xonly"],
            STATUS[t["status"]], t["set"], t["mask"], first, len(t["args"]), c_str(t["disp"]), max(t["sel"], 0), t["sel"] >= 0,
            c_str(t["ret"]), *ret, c_str(t["retreg"])))
    lines += ["static const struct classic_arg classic_args[] = {"] + argrows + ["  {0}", "};",
              "static const struct classic_trap classic_traps[] = {"] + rows + ["};",
              "static const struct classic_dispatcher classic_dispatchers[] = {"]
    lines += ["  {%s, 0x%04X, %s}," % (c_str(d["name"]), d["trap"], c_str(d["selector-location"])) for d in dispatchers]
    lines += ["};", "/* Multiversal inline: functions; a *(T *)ADDR expression is a low-memory read */",
              "static const struct classic_inline classic_inlines[] = {"]
    for name, ret, expr, _ in inl:
        m = re.fullmatch(r"\*\(\s*(\w+)\s*\*\)\s*(0[xX][0-9A-Fa-f]+|\d+)", expr.strip())
        lines.append("  {%s, %s, %s, %d, %d}," % (c_str(name), c_str(ret), c_str(expr),
                     int(m.group(2), 0) if m else -1, ty.size(m.group(1)) if m else 0))
    lines.append("};")
    with open(os.path.join(out, "classic_traps.h"), "w") as f:
        f.write("\n".join(lines) + "\n")
    return enum1


def lowmem_rows(entries, ty):
    """Low-memory globals sorted by address. Two names for the same address and size are aliases
    (MacPgm and heapcheck at 0x316); any other overlap is an error unless the later public
    declaration explicitly carries allow-overlap."""
    lm = sorted((e for e in entries if e["kind"] == "lowmem"), key=lambda e: (e["body"]["address"], e["body"]["name"]))
    rows, errors, end, prev = [], [], (0, None), None
    for e in lm:
        b = e["body"]
        size = u16(ty.size(b["type"]))
        if b["address"] < end[0] and (b["address"], size) != prev and not b.get("allow-overlap"):
            errors.append("low memory: %s (0x%X) overlaps %s" % (b["name"], b["address"], end[1]))
        end, prev = max(end, (b["address"] + size, b["name"])), (b["address"], size)
        rows.append("  {%s, %s, 0x%X, %d, %s}," % (c_str(b["name"]), c_str(b["type"]), b["address"], size, c_str(e["file"])))
    return rows, errors


def write_table(path, struct, rows):
    """C header with `struct classic_<struct>` (fields after the name) and its table of rows."""
    name, fields = struct.split(" ", 1)
    with open(path, "w") as f:
        f.write("\n".join(["#pragma once", "struct classic_%s { %s };" % (name, fields),
                           "static const struct classic_%s classic_%ss[] = {" % (name, name)] + rows + ["};"]) + "\n")


def drop_dependents(ty, entries, guessed):
    """Keep the entries whose types are all known; list the others as guessed (they use an excluded type)."""
    kept = []
    for e in entries:
        try:
            for t in entry_types(e):
                ty.size(t)
        except Excluded as ex:
            guessed.append((e["kind"], e["body"]["name"], e["file"], "uses excluded type %s" % ex))
        else:
            kept.append(e)
    return kept


def layout_rows(ty, guessed):
    """Record layouts with computed sizes; every YAML size: must equal the computed one."""
    rows, bad = [], []
    for name, (kind, b) in sorted(ty.records.items()):
        try:
            size, align = ty.layout(name)
        except Excluded as ex:
            guessed.append((kind, name, ty.files[name], "uses excluded type %s" % ex))
            continue
        except KeyError as ex:
            bad.append("%s: unknown type %s" % (name, ex))
            continue
        if "size" in b and b["size"] != size:
            bad.append("%s: computed size %d, YAML size %d" % (name, size, b["size"]))
        rows.append("  {%s, %d, %d, %d}," % (c_str(name), kind == "union", u16(size), b.get("size", -1)))
    return rows, bad


class Inexpressible(ValueError):
    """A by-value argument that a Mixed Mode procInfo cannot describe."""


def size_code(ty, t, c_conv):
    """Mixed Mode SIZE_CODE of a parameter or result (IM: PowerPC System Software, Mixed Mode Manager):
    1, 2 and 4 bytes give 1, 2 and 3. Any other size would be kNoByteCode (0), which silently drops
    the argument, so a by-value one raises instead. Arrays decay to pointers in C; Pascal passes what
    the stack slot passes by pointer (IM I-90) as a pointer."""
    base, _ = ty.resolve(t)
    size = ty.size(base)
    if size == 0:
        return 0
    if (c_conv and base.endswith("]")) or (not c_conv and ty.slot(t)[2]):
        return 3
    if size not in (1, 2, 4):
        raise Inexpressible("%s is %d bytes by value" % (t, size))
    return {1: 1, 2: 2, 4: 3}[size]


def procinfo(f, ty):
    """Mixed Mode procInfo of a funptr (IM: PowerPC System Software, Mixed Mode Manager)."""
    c_conv = f.get("callconv") == "C"
    args = [a for a in f.get("args") or [] if a["type"] != "..."]
    ret = size_code(ty, f["return"], c_conv) if f.get("return") else 0
    if f.get("returnreg") or any(a.get("register") for a in args):
        info = 2 | ret << 4 | REG_CODES[f.get("returnreg", "D0")] << 6
        for i, a in enumerate(args):
            info |= (size_code(ty, a["type"], False) | REG_CODES[a["register"]] << 2) << (11 + 5 * i)
        return info
    info = c_conv | ret << 4
    for i, a in enumerate(args):
        info |= size_code(ty, a["type"], c_conv) << (6 + 2 * i)
    return info


# fn=<Darling function>: serve the trap with that function; ptrs=<field>,...: record fields to translate; regs=<register>,...:
# the argument registers of a trap that only an opaque Executor stub defines (the result is in D0); sign=ok: the Darling function spells an
# integer of the same width with the other signedness (a Carbon item index is unsigned where INTEGER is signed), which keeps the bits
# procs=<argument>,...: the arguments that are procedure pointers to 68k routines (ProcPtr, a UPP): the native function gets a thunk that calls
# the routine back (classic_callback.h); the thunk's signature and procInfo come from the Multiversal funptr the argument's type names.
# A bare ProcPtr argument has no funptr: it is named too, only on a classic_* function, which gets the 68k routine's address as a uint32_t
# and calls the routine itself
# procrec=<argument>:<member>: the argument points at a record (SndDoubleBufferHeader) with a member that is a procedure pointer to a 68k
# routine (dbhDoubleBack): for the call the member holds a native thunk, as with procs=, and has the 68k routine again afterwards; the
# record's data pointers are not translated
# fn24=<function>: the one that an application with 24-bit addressing's trap calls instead (the glue's second table)
# procif=<argument>:<type argument>:<UPP>,...: the argument is a procedure pointer (of that type) when the integer argument before it says
# userItem, a handle otherwise (SetDialogItem)
# procraw=<argument>: a classic_* function (fn=) also gets the 68k value of that procif= argument, as a last uint32_t
# procout=<argument>:<type argument>:<UPP>,...: the argument points at the handle that the function stores (GetDialogItem); when the item type
# that it stored through the pointer <type argument> is userItem, the handle is a thunk and the 68k side gets the routine behind it
# procref=<argument>: the argument points at a procedure pointer that the function stores; the thunk is turned back into the 68k routine
# procret=ok: the result is a procedure pointer that the application may have given: a thunk is returned as the 68k routine it calls
# screen=none: the call does not draw and does not read or write the pixels of the screen or of a port, so the classic screen is not synchronised
# around it (comparing the whole screen before a call and copying it after costs far more than such a call does)
# idle=neutral: the call only asks or converts, so a program that calls it between its polls for events is still waiting
# raw=<function>: the glue only calls this function of the classic layer with the environment and the registers; it reads its own arguments
# (their number varies from call to call) and returns from the trap itself
# (a trap with a fixed frame uses the other hints instead, also for its procedure arguments: procs=)
# retrec=4: Multiversal gives the 4-byte result as an integer (NumVersion) and Darling's function returns the record, which the ABI returns
# through a hidden pointer on PowerPC: the glue calls it with a record type of that size
HINTS = ("quirk", "fn", "fn24", "raw", "screen", "idle", "ptrs", "regs", "sign", "procs", "procrec", "procif", "procraw", "procout", "procret", "procref", "retrec", "status")


def read_mapping(path, traps):
    """The committed mapping file: lines `trap-name<TAB>status[<TAB>note[<TAB>key=value ...]]`.

    Returns (status by name, glue hints by name); see HINTS for the keys."""
    mapping, hints = {}, {}
    for n, ln in enumerate(open(path) if path else [], 1):
        f = ln.rstrip("\n").split("\t")
        if not ln.strip() or ln.startswith("#"):
            continue
        kv = [x.partition("=")[::2] for x in (f[3].split() if len(f) > 3 else [])]
        bad_hint = next((k for k, _ in kv if k not in HINTS), None)
        twice = next((k for k, _ in kv if [x for x, _ in kv].count(k) > 1), None)
        err = ("expected name<TAB>status" if len(f) < 2 else "status %r is not one of %s" % (f[1], "/".join(MAPPED))
               if f[1] not in MAPPED else "%s is mapped twice" % f[0] if f[0] in mapping else
               "unknown hint %r (one of %s)" % (bad_hint, "/".join(HINTS)) if bad_hint else
               "hint %r is given twice" % twice if twice else
               "hints only go with the darling status" if kv and f[1] != "darling" else None)
        if err:
            sys.exit("%s:%d: %s" % (path, n, err))
        mapping[f[0]] = f[1]
        hints[f[0]] = dict(kv)
    unknown = set(mapping) - {t["name"] for t in traps}
    if unknown:
        sys.exit("mapping names no trap: %s" % ", ".join(sorted(unknown)))
    return mapping, hints


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--defs", required=True, action="append", help="Multiversal defs directory; then (repeatable) in-tree import "
                    "declaration files, whose functions carry a `library:` key (see appearance-101.yaml)")
    ap.add_argument("--extra-defs", action="append", default=[], help="in-tree public API declarations missing from Multiversal "
                    "(repeatable; entries extend the generated system tables)")
    ap.add_argument("--out", required=True, help="output directory")
    ap.add_argument("--mapping", help="TSV: trap name, absent|classic|darling|todo (committed by G2/L2)")
    ap.add_argument("--glue", help="write the C glue of the darling traps to this file (plan task G2)")
    ap.add_argument("--late-bind", action="store_true", help="with --glue: call the Darling functions through pointers found at run time by classic_glue_import")
    ap.add_argument("--mocks", help="with --glue: also write weak host-test stand-ins of the Darling functions the glue calls")
    ap.add_argument("--check", help="with --glue: also write the ppc-slice check of the glue's assumptions to this file")
    ap.add_argument("--check-header", action="append", default=[], help="a Darling header the check includes (repeatable)")
    a = ap.parse_args(argv)
    if len(a.defs) > 1 and not a.glue:
        ap.error("a second --defs gives imports, which are written with the glue: give --glue")
    os.makedirs(a.out, exist_ok=True)
    entries, guessed = load(a.defs[0])
    for d in a.extra_defs:
        more, gone = load(d, strict=True)
        # `replaces: true` corrects a Multiversal declaration instead of adding one
        replaced = {e["body"]["name"] for e in more if e["kind"] == "function" and e["body"].get("replaces")}
        entries = [e for e in entries if e["kind"] != "function" or e["body"]["name"] not in replaced]
        entries += more
        guessed += gone
    declared = []  # the import declaration files: types for the imports only, nothing of them reaches the other tables
    groups = {}  # header prefix -> that file's entries: appearance-101.yaml gives classic_appearance_imports.h
    for d in a.defs[1:]:
        more, gone = load(d, strict=True)
        prefix = re.match(r"[A-Za-z0-9_]+", os.path.basename(d))[0]
        if prefix in groups:
            ap.error("two import declaration files give the same header prefix %r" % prefix)
        groups[prefix] = more
        declared += more
        guessed += gone
    ty = Types(entries, {g[1] for g in guessed})
    entries = drop_dependents(ty, entries, guessed)
    ty = Types(entries + declared, {g[1] for g in guessed})
    traps, inl, disps = functions(entries)
    mapping, hints = read_mapping(a.mapping, traps)
    for t in traps:
        t["status"] = mapping.get(t["name"], "unmapped")
    if a.glue:
        try:
            glue = Glue(ty, hints, late_bind=a.late_bind, procinfo=lambda f: procinfo(f, ty),
                        dispatchers={d["name"]: d["selector-location"] for d in disps})
            text = glue.emit(traps)
            imports_text = {}
            for prefix, group in groups.items():
                iglue = Glue(ty, {}, late_bind=True, procinfo=lambda f: procinfo(f, ty))
                imports_text[prefix] = iglue.emit_imports(group, cfm68k.imports(group, ty, guessed),
                                                          {g[1]: g[3] for g in guessed if g[0] == "cfm68k"}, prefix)
                glue.absorb(iglue)
            check = glue.emit_check(a.check_header) if a.check else None
            mocks = glue.emit_mocks() if a.mocks else None
        except (GlueError, ValueError) as ex:
            sys.exit("classic-gen: glue: %s" % ex)
        except (KeyError, Excluded) as ex:  # a type of an import declaration that no entry declares
            sys.exit("classic-gen: glue: unknown type %s in an import declaration" % ex)
        with open(a.glue, "w") as g:
            g.write(text)
        for prefix, text in imports_text.items():
            with open(os.path.join(a.out, "classic_%s_imports.h" % prefix), "w") as g:
                g.write(text)
        if check:
            with open(a.check, "w") as g:
                g.write(check)
        if mocks:
            with open(a.mocks, "w") as g:
                g.write(mocks)
    one = emit_traps(a.out, traps, inl, disps, ty)
    imps = cfm68k.imports(entries, ty, guessed)
    cfm68k.emit(a.out, imps)
    one.update({t: (ONE_BYTE_GUESS[k], ty.files.get(t, "")) for r in imps for t, k in r["onebyte"] if k in ONE_BYTE_GUESS})
    for name, (kind, f) in sorted(one.items()):
        guessed.append((kind, name, f, ONE_BYTE_REASON[kind]))
    lm, bad = lowmem_rows(entries, ty)
    lay, more = layout_rows(ty, guessed)
    out = lambda name: os.path.join(a.out, name)
    write_table(out("classic_lowmem.h"), "lowmem const char *name, *type; unsigned long address; unsigned short size; const char *file;", lm)
    write_table(out("classic_layouts.h"), "layout const char *name; unsigned char is_union; unsigned short size; int yaml_size;", lay)
    pi = []
    for e in (e for e in entries if e["kind"] == "funptr"):
        try:
            pi.append("  {%s, 0x%08X}," % (c_str(e["body"]["name"]), procinfo(e["body"], ty)))
        except Inexpressible as ex:
            guessed.append(("funptr", e["body"]["name"], e["file"], "procInfo cannot describe it: %s" % ex))
    write_table(out("classic_procinfo.h"), "procinfo const char *name; unsigned long procinfo;", pi)
    with open(out("GUESS.tsv"), "w") as g:
        g.write("kind\tname\tfile\treason\n")
        g.writelines("\t".join(str(x) for x in r) + "\n" for r in guessed)
    bad += more
    for b in bad:
        print("classic-gen: error: " + b, file=sys.stderr)
    count = collections.defaultdict(collections.Counter)  # per-module coverage, for the plan's gap check
    for k, f in [("traps", t["file"]) for t in traps] + [(e["kind"], e["file"]) for e in entries]:
        count[f][{"union": "struct"}.get(k, k)] += 1
    for f in sorted(count):
        print("classic-gen: %-22s traps=%-4d lowmem=%-4d structs=%-4d funptrs=%d" % (
            f, *(count[f][k] for k in ("traps", "lowmem", "struct", "funptr"))))
    print("classic-gen: %d traps, %d lowmem, %d cfm68k imports, %d guessed" % (len(traps), len(lm), len(imps), len(guessed)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
