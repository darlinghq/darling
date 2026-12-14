"""CFM-68K imports by name: marshaller tables for the C and Pascal conventions, and the 8-byte stub vector.

An import's convention follows its declaration. A function with `callconv: C` or a `...` argument
uses the C rules of Mac OS Runtime Architectures (RT) chapter 5, condensed with page references in
src/libpef/CFM68K.md section 3: arguments pushed right to left, each fixed argument a multiple of 4
bytes (RT 5-5); 1- and 2-byte integers in the least significant bytes of their slot, structs, unions and
extended in the most significant bytes with the pad after (RT 5-6); a double is its 8-byte image; a
10-byte extended gets 2 pad bytes (RT 5-6); a result of 4 bytes or less in D0, a larger one through a
pointer pushed after the visible arguments and returned in D0 (RT 5-7); a variadic callee pops only the
return address (RT 5-5). Every other function uses the Pascal rules of RT 11-6 and 11-7: the caller
reserves the result space, then pushes the parameters left to right; data is aligned to 2 bytes and a
single byte is padded with the most significant byte; the callee pops the parameters, the caller pops the
result; a result of 4 bytes or less is the value on the stack, a larger one a pointer on the stack.

GUESS rows (RT leaves these open; CG15 is CFM68K.md's):
- G1b-1 convention source: Multiversal records no convention on function entries (cincludes.rb declares
  every one `pascal`). Taking a CFM-68K import's convention from its declaration is an inference: RT chapter
  5 does not mention `pascal`, RT 11-6 says Pascal conventions are supported in all 68K environments, and RT
  6-16 has Mixed Mode popping the caller's parameters of a Pascal-convention call.
- G1b-2 C hidden result pointer: RT 5-7 says it is pushed after every visible argument; read as the last
  push, so it sits lowest, at offset 0, and the visible arguments start at 4.
- G1b-3 C pad bytes: position as CG15 (integers: pad before the value; others: pad after); the value is
  not specified and is not part of the table.
- G1b-4 A5 word of a native vector: RT defines it as the callee's A5, which a native stub has not; the
  table gives the field and no value, the run time fills it.
- G1b-5 8-byte scalars in the C convention: RT 5-3 lists no 64-bit integer; such an import is listed in
  GUESS.tsv, not emitted.
- G1b-6 Pascal result passed by pointer: the stack item is a pointer (IM I-90); who allocates the pointee
  is not said, so the table gives the pointer slot and the value size only.
- G1b-7 Pascal parameter and result slots are Types.slot's (layout.py, IM I-90 and I-91), with its
  pascal-byte1 and pascal-enum1 GUESS kinds for one-byte types.
- G1b-8 library of a row: Multiversal records no shared library on a function entry. A row's library follows its
  file: NavigationLib for Navigation.yaml (the names navigation-10.yaml declares under that library) and InterfaceLib
  for every other file. The last is a guess for the files whose routines Apple shipped in a library of their own
  (QuickTime.yaml, DragMgr.yaml, Displays.yaml and others), so the label is no test of the library an import names:
  the table is one namespace of symbol names, and its consumer uses the label only to refuse NavigationLib's rows.
- Every function with no row (register-based, inline-only, Executor-only, carbon: only) has a `cfm68k` row
  in GUESS.tsv saying why.
"""
import os

import layout

ALIGN = 4
FILE_LIBRARY = {"Navigation.yaml": "NavigationLib"}  # the files of Multiversal that are not InterfaceLib's (G1b-8)
EXTENDED = {"x80_t": 10, "extended96": 12}  # Multiversal's 10-byte and 12-byte extended records


class Open(Exception):
    """A type RT leaves open; the import is listed in GUESS.tsv and not emitted."""


def is_callback(ty, t):
    """Whether type spelling t names a callback procedure pointer (*UPP, *ProcPtr, *TPP or funptr)."""
    cur, seen = layout.CLEAN.sub("", t).strip(), set()
    while cur and cur not in seen:
        seen.add(cur)
        if cur in ty.ptrs or cur in ("ProcPtr", "UniversalProcPtr") or cur.endswith(("UPP", "ProcPtr", "TPP")):
            return True
        nxt = ty.typedef.get(cur)
        cur = layout.CLEAN.sub("", nxt).strip() if nxt else None
    return False


def classify(ty, t):
    """(kind, size) of a value of type spelling t."""
    r = ty.resolve(t)[0]
    if r.endswith(("*", "]")) or r in ty.ptrs:
        return "INT", 4  # a pointer; an array argument decays to one
    if r in EXTENDED:
        return "EXTENDED", EXTENDED[r]
    if r in ty.records:
        return "AGGREGATE", ty.size(r)
    size = ty.size(r)
    return {"float": "FLOAT", "double": "DOUBLE"}.get(r, "INT"), size


def slot(kind, size):
    """(slot size, offset of the value inside the slot) of a C fixed argument."""
    if kind == "DOUBLE":
        return 8, 0
    n = -(-size // ALIGN) * ALIGN
    return n, n - size if kind == "INT" else 0  # integers: value last, pad before; others: image first, pad after


def result_of(ty, ret):
    return classify(ty, ret) if ret and ty.resolve(ret)[0] != "void" else (None, 0)


def marshal_c(ty, sig):
    """C row: slots from the stack top (above the return address), D0 or hidden-pointer result."""
    rk, rs = result_of(ty, sig.get("return"))
    hidden = rk is not None and (rs > 4 or rk in ("DOUBLE", "EXTENDED"))
    slots, off = [], 4 if hidden else 0  # the hidden pointer is pushed last, so it sits lowest (G1b-2)
    for a in sig.get("args") or []:
        if a["type"] == "...":
            continue
        kind, size = classify(ty, a["type"])
        if kind == "INT" and size not in (1, 2, 4):
            raise Open("%s: RT 5-3 lists no %d-byte scalar" % (a["type"], size))
        n, voff = slot(kind, size)
        slots.append((a.get("name", ""), a["type"], kind, off, n, voff, size, 0))
        off += n
    if rk == "INT" and rs not in (1, 2, 4):
        raise Open("%s: RT 5-3 lists no %d-byte scalar" % (sig["return"], rs))
    variadic = any(a["type"] == "..." for a in sig.get("args") or [])
    cbmask = sum((1 << i) for i, a in enumerate(a for a in (sig.get("args") or []) if a["type"] != "...")
                 if is_callback(ty, a["type"]))
    return dict(conv="C", slots=slots, result="HIDDEN" if hidden else "NONE" if rk is None else "D0", rsize=rs, roff=0,
                rslot=0, rvoff=0, rptr=0, variadic=variadic, bytes=off, pops=0 if variadic else off, cbmask=cbmask)


def marshal_pascal(ty, sig):
    """Pascal row: result space highest, then the parameters left to right, so the last one is lowest."""
    ret = sig.get("return")
    rslot, rvoff, rptr = ty.slot(ret) if ret else (0, 0, 0)
    slots, off = [], 0
    for a in reversed(sig.get("args") or []):
        n, voff, byptr = ty.slot(a["type"])
        slots.append((a.get("name", ""), a["type"], classify(ty, a["type"])[0], off, n, voff, ty.size(a["type"]), byptr))
        off += n
    cbmask = sum((1 << i) for i, a in enumerate(sig.get("args") or []) if is_callback(ty, a["type"]))
    return dict(conv="PASCAL", slots=slots[::-1], result="STACK" if rslot else "NONE", rsize=ty.size(ret) if rslot else 0,
                roff=off if rslot else 0, rslot=rslot, rvoff=rvoff, rptr=rptr, variadic=False, bytes=off + rslot, pops=off,
                cbmask=cbmask)


def is_c(f):
    return f.get("callconv") == "C" or any(a["type"] == "..." for a in f.get("args") or [])


def marshal(ty, sig):
    row = dict((marshal_c if is_c(sig) else marshal_pascal)(ty, sig), ret=sig.get("return"))
    row["onebyte"] = [(t, ty.one_byte_kind(t)) for t in [a["type"] for a in sig.get("args") or []] + [sig.get("return")]
                      if t and t != "..." and ty.one_byte_kind(t)] if row["conv"] == "PASCAL" else []
    return row


def skip_reason(e):
    """Why a function entry cannot be a stack-signature import, or None."""
    f = e["body"]
    if e["filt"][0] == "executor":
        return "declared only for Executor in Multiversal: no Apple signature"
    if f.get("inline"):
        return "inline in 68K code: not an import"
    if f.get("returnreg") or any(a.get("register") for a in f.get("args") or []):
        return "register-based trap: no stack signature"
    return "carbon: only (not in InterfaceLib)" if f.get("carbon") == "only" else None


def imports(entries, ty, guessed):
    """Rows sorted by name, one per function name (the first usable entry). A name with no usable entry, or whose
    types RT leaves open, goes to guessed with the reason."""
    groups = {}
    for e in entries:
        if e["kind"] == "function":
            groups.setdefault(e["body"]["name"], []).append(e)
    rows = []
    for name, g in groups.items():
        usable = [e for e in g if not skip_reason(e)]
        if not usable:  # report the reason of a non-Executor entry first: it is the one that has a signature
            e = min(g, key=lambda e: e["filt"][0] == "executor")
            guessed.append(("cfm68k", name, e["file"], skip_reason(e)))
            continue
        try:
            e = usable[0]
            rows.append(dict(marshal(ty, e["body"]), name=name, file=e["file"],
                             library=FILE_LIBRARY.get(e["file"], "InterfaceLib")))
        except Open as ex:
            guessed.append(("cfm68k", name, usable[0]["file"], str(ex)))
    return sorted(rows, key=lambda r: r["name"])


def emit(out, rows):
    q = lambda s: "NULL" if s is None else '"%s"' % s
    lines = ["#pragma once", "#include <stdint.h>", "/* generated by tools/classic-gen/cfm68k.py; do not edit */",
             "/* CFM-68K import vector (RT 9-7): 8 bytes, code then A5. code is the address of the import's ILLEGAL stub, */",
             "/* filled in at run time; an import's stub is the one its `index` names. */",
             "struct classic_cfm68k_vector { uint32_t code, a5; };",
             "enum { CLASSIC_CFM68K_VECTOR_SIZE = 8 };",
             "enum { CFM68K_INT, CFM68K_FLOAT, CFM68K_DOUBLE, CFM68K_AGGREGATE, CFM68K_EXTENDED };",
             "enum { CFM68K_C, CFM68K_PASCAL };",
             "enum { CFM68K_RESULT_NONE, CFM68K_RESULT_D0, CFM68K_RESULT_HIDDEN, CFM68K_RESULT_STACK };",
             "/* offset: from the first byte above the return address; value_offset: of the value inside its slot.",
             "   C: CFM68K_RESULT_HIDDEN has a 4-byte result pointer at offset 0 and the slots start at offset 4. A variadic",
             "   import lists only its fixed slots; the caller pushes the rest after them, 1- and 2-byte integers and",
             "   Boolean as 4-byte integers and float as double (RT 5-7).",
             "   Pascal (IM I-90, I-91, from Types.slot in layout.py): slot_size, value_offset and by_pointer are the parameter's",
             "   stack slot; by_pointer 1: the slot holds a pointer to the value, 2: to the value converted to EXTENDED.",
             "   CFM68K_RESULT_STACK: the result slot is at result_offset with result_slot_size, result_value_offset and",
             "   result_by_pointer, as for a parameter; result_size is the value's size. */",
             "struct classic_cfm68k_slot { const char *name, *type; unsigned char kind; unsigned short offset, slot_size, value_offset, value_size, by_pointer; };",
             "/* arg_bytes: everything above the return address (result space included); callee_pops: bytes the callee",
             "   pops after the return address (C: all, 0 when variadic; Pascal: the parameters, the caller pops the result) */",
             "/* library: the shared library the row's file stands for, which need not be the one an import names (G1b-8 in cfm68k.py) */",
             "struct classic_cfm68k_import { const char *name, *library; unsigned short index, first_slot, nslots, arg_bytes, callee_pops;",
             "  unsigned char variadic, convention, result; unsigned short result_size, result_offset, result_slot_size,",
             "  result_value_offset, result_by_pointer; const char *result_type; const char *file; unsigned int callback_mask; };", ""]
    slots, imps = [], []
    for i, r in enumerate(rows):
        imps.append("  {%s, %s, %d, %d, %d, %d, %d, %d, CFM68K_%s, CFM68K_RESULT_%s, %d, %d, %d, %d, %d, %s, %s, 0x%xu}," % (
            q(r["name"]), q(r["library"]), i, len(slots), len(r["slots"]), r["bytes"], r["pops"], r["variadic"], r["conv"], r["result"],
            r["rsize"], r["roff"], r["rslot"], r["rvoff"], r["rptr"], q(r["ret"]), q(r["file"]), r["cbmask"]))
        slots += ["  {%s, %s, CFM68K_%s, %d, %d, %d, %d, %d}," % (q(n), q(t), k, o, s, v, z, p) for n, t, k, o, s, v, z, p in r["slots"]]
    lines += ["static const struct classic_cfm68k_slot classic_cfm68k_slots[] = {"] + slots + ["  {0}", "};",
              "static const struct classic_cfm68k_import classic_cfm68k_imports[] = {"] + imps + ["};"]
    with open(os.path.join(out, "classic_cfm68k_marshal.h"), "w") as f:
        f.write("\n".join(lines) + "\n")
