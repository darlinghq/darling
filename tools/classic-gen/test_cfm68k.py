#!/usr/bin/env python3
"""Tests for cfm68k.py: C-convention marshallers and the stub vector (RT 5-4 to 5-7, CFM68K.md section 3).

usage: test_cfm68k.py [DEFS_DIR]   (same arguments and skip rules as test_gen.py)
"""
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # python -I does not add the script directory
import test_gen as base  # noqa: E402  (exits 77 when PyYAML or the defs are missing)
import cfm68k  # noqa: E402
import layout  # noqa: E402

SLOT = re.compile(r'^  \{"(\w*)", "([^"]*)", CFM68K_(\w+), (\d+), (\d+), (\d+), (\d+), (\d+)\},$', re.M)
IMPORT = re.compile(r'^  \{"(\w+)", "(\w+)", (\d+), (\d+), (\d+), (\d+), (\d+), (\d+), CFM68K_(\w+), CFM68K_RESULT_(\w+), '
                    r'(\d+), (\d+), (\d+), (\d+), (\d+), (NULL|"[^"]*"), "[^"]*", 0x([0-9a-f]+)u\},$', re.M)

x80 = {"struct": {"name": "x80_t", "members": [{"name": "exp", "type": "uint16_t"}, {"name": "mantissa", "type": "uint64_t"}], "size": 10}}
TYPES = [
    x80, {"typedef": {"name": "extended80", "type": "x80_t"}},
    {"struct": {"name": "extended96", "members": [{"name": "exp", "type": "INTEGER"}, {"name": "zero", "type": "INTEGER"}, {"name": "man", "type": "INTEGER[4]"}]}},
    {"struct": {"name": "Pair", "members": [{"name": "a", "type": "LONGINT"}, {"name": "b", "type": "LONGINT"}]}},
    {"struct": {"name": "Word", "members": [{"name": "a", "type": "INTEGER"}]}},
    {"struct": {"name": "Six", "members": [{"name": "a", "type": "INTEGER[3]"}]}},
    {"struct": {"name": "Quad", "members": [{"name": "a", "type": "LONGINT"}]}},
    {"typedef": {"name": "Buf8", "type": "Byte[8]"}}, {"typedef": {"name": "Verb", "type": "uint8_t"}},
    {"typedef": {"name": "GrafVerb", "type": "SignedByte"}},
    {"typedef": {"name": "FilterUPP", "type": "ProcPtr"}},
]


def parse(text):
    slots = [dict(zip("name type kind offset slot voff size ptr".split(), (g[0], g[1], g[2], *map(int, g[3:])))) for g in SLOT.findall(text)]
    imps = {}
    for n, lib, idx, first, cnt, argb, pops, var, conv, res, rsize, roff, rslot, rvoff, rptr, rtype, cbmask in IMPORT.findall(text):
        if n in imps:
            imps[n]["rows"] += 1
            continue
        imps[n] = dict(library=lib, index=int(idx), slots=slots[int(first):int(first) + int(cnt)], arg_bytes=int(argb), pops=int(pops), variadic=int(var),
                       conv=conv, result=res, rsize=int(rsize), roff=int(roff), rslot=int(rslot), rvoff=int(rvoff), rptr=int(rptr), rtype=rtype,
                       cbmask=int(cbmask, 16), rows=1)
    return imps


def fn(name, ret, *types, **kw):
    args = [{"type": t} if t == "..." else {"name": "a%d" % i, "type": t} for i, t in enumerate(types)]
    return {"function": dict(name=name, args=args, callconv="C", **({"return": ret} if ret else {}), **kw)}


def pas(name, ret, *types):
    """A Pascal declaration: no callconv, as every Multiversal function entry."""
    f = fn(name, ret, *types)
    del f["function"]["callconv"]
    return f


REG = [{"name": "x", "type": "LONGINT", "register": "D1"}]
ENTRIES = TYPES + [
    pas("pbool", None, "Boolean", "INTEGER", "LONGINT"), pas("pbyte", None, "Byte", "Boolean", "Verb", "GrafVerb"), pas("pres", "Boolean", "LONGINT", "INTEGER"),
    pas("pbig", "Pair", "LONGINT"), pas("pbyteres", "Byte", "LONGINT"), pas("pdbl", None, "double", "Byte"), pas("pdblres", "double"), pas("pext", "extended80", "extended80", "Boolean"),
    pas("pquad", "Quad", "Quad"), pas("pnone", None), pas("parr", None, "Buf8", "INTEGER"),
    fn("bigres", "Pair", "LONGINT", "INTEGER"), fn("ext10", None, "extended80", "LONGINT"), fn("ext12", None, "extended96"),
    fn("vari", "LONGINT", "char*", "..."), fn("fixed", "LONGINT", "LONGINT", "LONGINT"), fn("varibig", "Pair", "LONGINT", "..."),
    fn("small", None, "Boolean", "INTEGER", "Byte"), fn("aggr", None, "Word", "Six", "Quad"), fn("dbl", None, "double", "float"),
    fn("carr", None, "Buf8", "Byte"),
    fn("rbool", "Boolean"), fn("rword", "Word"), fn("rquad", "Quad"), fn("rfloat", "float"), fn("rptr", "void*"),
    fn("rdouble", "double"), fn("rext", "extended80"), fn("rvoid", None),
    # not emitted, each with a GUESS row: register-based, inline, Executor-only, carbon: only, an 8-byte C scalar
    {"function": {"name": "regfn", "callconv": "C", "returnreg": "D0", "args": REG}},
    {"function": {"name": "inl", "return": "INTEGER", "inline": "*(INTEGER *)0x220"}},
    {"only-for": "Executor", "function": {"name": "xonly", "callconv": "C", "args": [{"name": "x", "type": "LONGINT"}]}},
    {"function": {"name": "carbononly", "carbon": "only", "args": [{"name": "x", "type": "LONGINT"}]}},
    fn("wide", "int64_t"), fn("widearg", None, "uint64_t"),
    # one name declared twice: the first usable entry wins and there is one row; an Executor register entry before
    # a stack declaration does not hide it
    pas("dup", None, "LONGINT"), pas("dup", None, "INTEGER"),
    {"only-for": "Executor", "function": {"name": "dup2", "args": REG, "returnreg": "D0"}}, pas("dup2", None, "INTEGER"),
    pas("pcbi", None, "LONGINT", "FilterUPP"),
]
EMITTED_NOT = ("regfn", "inl", "xonly", "carbononly", "wide", "widearg")


def rules(case, imps):
    """RT 5-5 to 5-7 (C), IM I-90 and I-91 (Pascal slots) and the entry filters, on the synthetic functions in ENTRIES."""
    v = lambda name: [(s["offset"], s["slot"], s["voff"], s["size"], s["kind"], s["ptr"]) for s in imps[name]["slots"]]
    r = lambda name: (imps[name]["conv"], imps[name]["result"], imps[name]["rsize"], imps[name]["roff"], imps[name]["rslot"], imps[name]["rvoff"],
                      imps[name]["rptr"], imps[name]["arg_bytes"], imps[name]["pops"])
    # a >4-byte struct result: hidden pointer pushed last (offset 0), visible arguments shift up by 4
    case.assertEqual((imps["bigres"]["result"], imps["bigres"]["rsize"], imps["bigres"]["arg_bytes"], imps["bigres"]["pops"]), ("HIDDEN", 8, 12, 12))
    case.assertEqual(v("bigres"), [(4, 4, 0, 4, "INT", 0), (8, 4, 2, 2, "INT", 0)])
    # a 10-byte extended: 2 pad bytes after the image, so the next argument is at 12; 12-byte extended as is
    case.assertEqual(v("ext10"), [(0, 12, 0, 10, "EXTENDED", 0), (12, 4, 0, 4, "INT", 0)])
    case.assertEqual(v("ext12"), [(0, 12, 0, 12, "EXTENDED", 0)])
    # variadic: the callee pops only the return address
    case.assertEqual((imps["vari"]["variadic"], imps["vari"]["pops"], imps["vari"]["arg_bytes"]), (1, 0, 4))
    case.assertEqual((imps["fixed"]["variadic"], imps["fixed"]["pops"], imps["fixed"]["arg_bytes"]), (0, 8, 8))
    case.assertEqual((imps["varibig"]["result"], v("varibig")), ("HIDDEN", [(4, 4, 0, 4, "INT", 0)]))
    # C: 1- and 2-byte integers keep their value in the last bytes of the slot (RT 5-5), structs the image first
    case.assertEqual(v("small"), [(0, 4, 3, 1, "INT", 0), (4, 4, 2, 2, "INT", 0), (8, 4, 3, 1, "INT", 0)])
    case.assertEqual(v("aggr"), [(0, 4, 0, 2, "AGGREGATE", 0), (4, 8, 0, 6, "AGGREGATE", 0), (12, 4, 0, 4, "AGGREGATE", 0)])
    # double by value: its 8-byte image, no padding; float is a plain 4-byte slot; an array argument is a pointer
    case.assertEqual(v("dbl"), [(0, 8, 0, 8, "DOUBLE", 0), (8, 4, 0, 4, "FLOAT", 0)])
    case.assertEqual(v("carr"), [(0, 4, 0, 4, "INT", 0), (4, 4, 3, 1, "INT", 0)])
    # results: up to 4 bytes in D0 (a 2-byte struct in the low word), double and extended through the pointer
    for name, res, size in (("rbool", "D0", 1), ("rword", "D0", 2), ("rquad", "D0", 4), ("rfloat", "D0", 4), ("rptr", "D0", 4),
                            ("rdouble", "HIDDEN", 8), ("rext", "HIDDEN", 10), ("rvoid", "NONE", 0)):
        case.assertEqual((imps[name]["result"], imps[name]["rsize"]), (res, size), name)
    # Pascal (result space highest, parameters left to right so the last is lowest, callee pops the parameters only):
    # Boolean in the high-order byte of its word (value offset 0), Byte in the low-order byte (1), a one-byte
    # enumeration (GrafVerb) like Boolean, an unclassified one-byte typedef (Verb) like Byte
    case.assertEqual(v("pbool"), [(6, 2, 0, 1, "INT", 0), (4, 2, 0, 2, "INT", 0), (0, 4, 0, 4, "INT", 0)])
    case.assertEqual(r("pbool"), ("PASCAL", "NONE", 0, 0, 0, 0, 0, 8, 8))
    case.assertEqual(v("pbyte"), [(6, 2, 1, 1, "INT", 0), (4, 2, 0, 1, "INT", 0), (2, 2, 1, 1, "INT", 0), (0, 2, 0, 1, "INT", 0)])
    # a Boolean result takes a word above the parameters, value in its high-order byte; the caller pops it
    case.assertEqual(v("pres"), [(2, 4, 0, 4, "INT", 0), (0, 2, 0, 2, "INT", 0)])
    case.assertEqual(r("pres"), ("PASCAL", "STACK", 1, 6, 2, 0, 0, 8, 6))
    # a record over 4 bytes goes by pointer (by_pointer 1), one of 4 bytes by value
    case.assertEqual(r("pbyteres"), ("PASCAL", "STACK", 1, 4, 2, 1, 0, 6, 4))  # a Byte result: value in the low-order byte of its word
    case.assertEqual(r("pbig"), ("PASCAL", "STACK", 8, 4, 4, 0, 1, 8, 4))
    case.assertEqual(r("pquad"), ("PASCAL", "STACK", 4, 4, 4, 0, 0, 8, 4))
    # SINGLE and DOUBLE go by a pointer to a value converted to EXTENDED (2), EXTENDED itself by pointer (1)
    case.assertEqual(r("pdblres"), ("PASCAL", "STACK", 8, 0, 4, 0, 2, 4, 0))
    case.assertEqual(v("pdbl"), [(2, 4, 0, 8, "DOUBLE", 2), (0, 2, 1, 1, "INT", 0)])
    case.assertEqual(v("pext"), [(2, 4, 0, 10, "EXTENDED", 1), (0, 2, 0, 1, "INT", 0)])
    case.assertEqual(r("pext"), ("PASCAL", "STACK", 10, 6, 4, 0, 1, 10, 6))
    case.assertEqual(r("pnone"), ("PASCAL", "NONE", 0, 0, 0, 0, 0, 0, 0))
    # an array argument is a pointer to its 8 bytes
    case.assertEqual(v("parr"), [(2, 4, 0, 8, "INT", 1), (0, 2, 0, 2, "INT", 0)])
    # entry filters: dropped entries are absent, one row per name, a usable declaration after an Executor entry is found
    for n in EMITTED_NOT:
        case.assertNotIn(n, imps)
    case.assertEqual((imps["dup"]["rows"], imps["dup"]["arg_bytes"]), (1, 4))
    case.assertEqual((imps["dup2"]["rows"], imps["dup2"]["arg_bytes"]), (1, 2))
    case.assertEqual((imps["pcbi"]["cbmask"], imps["pnone"]["cbmask"]), (2, 0))


def generate(tmp, entries):
    """Run gen on synthetic entries; returns the parsed marshal table and the output directory."""
    d = tempfile.mkdtemp(dir=tmp)
    base.write(os.path.join(d, "T.yaml"), json.dumps(entries))  # JSON is YAML
    rc, _, err = base.run(d, os.path.join(d, "out"))
    assert rc == 0, err
    with open(os.path.join(d, "out", "classic_cfm68k_marshal.h")) as f:
        return parse(f.read()), os.path.join(d, "out")


class Marshal(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp(prefix="m68k-cfm68k-test-")
        cls.imps, cls.out = generate(cls.tmp, ENTRIES)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp)

    def read(self, name):
        with open(os.path.join(self.out, name)) as f:
            return f.read()

    def test_rules(self):
        rules(self, self.imps)

    def test_stub_index_follows_the_sorted_names(self):
        self.assertEqual([i["index"] for i in self.imps.values()], list(range(len(self.imps))))
        self.assertEqual(sorted(self.imps), list(self.imps))

    def test_every_dropped_entry_has_a_guess_row_with_its_reason(self):
        guess = {ln.split("\t")[1]: ln.split("\t") for ln in self.read("GUESS.tsv").splitlines()[1:] if ln.startswith("cfm68k")}
        for name, why in (("regfn", "register-based"), ("inl", "inline in 68K code"), ("xonly", "declared only for Executor in Multiversal"), ("carbononly", "carbon: only"),
                          ("wide", "RT 5-3 lists no 8-byte scalar"), ("widearg", "RT 5-3 lists no 8-byte scalar")):
            self.assertIn(why, guess[name][3], name)
            self.assertEqual(guess[name][2], "T.yaml")
        self.assertEqual(sorted(guess), sorted(EMITTED_NOT))  # nothing else is dropped, and dup2's Executor entry is not a drop

    def test_one_byte_enumeration_is_a_guess_kind(self):
        rows = [ln.split("\t") for ln in self.read("GUESS.tsv").splitlines()[1:]]
        self.assertIn(["pascal-enum1", "GrafVerb", "T.yaml"], [r[:3] for r in rows])
        self.assertIn(["pascal-byte1", "Verb", "T.yaml"], [r[:3] for r in rows])

    def test_stub_vector_is_two_longs(self):
        cc = shutil.which("cc")
        if not cc:
            self.skipTest("no C compiler")
        src = os.path.join(self.tmp, "vec.c")
        base.write(src, '#include <stddef.h>\n#include "%s/classic_cfm68k_marshal.h"\n'
                   '_Static_assert(sizeof(struct classic_cfm68k_vector) == CLASSIC_CFM68K_VECTOR_SIZE, "size");\n'
                   '_Static_assert(offsetof(struct classic_cfm68k_vector, a5) == 4, "a5");\n'
                   '_Static_assert(CLASSIC_CFM68K_VECTOR_SIZE == 8, "8");\n' % self.out)
        r = subprocess.run([cc, "-fsyntax-only", "-Wall", "-Werror", src], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)

    def test_real_defs_emit_the_variadic_import(self):
        out = os.path.join(self.tmp, "real")
        rc, _, err = base.run(base.DEFS, out)
        self.assertEqual(rc, 0, err)
        with open(os.path.join(out, "classic_cfm68k_marshal.h")) as f:
            imps = parse(f.read())
        c = imps["CallUniversalProc"]  # the one Multiversal function with a `...` argument
        self.assertEqual((c["conv"], c["variadic"], c["pops"], c["result"], c["rsize"], c["arg_bytes"]), ("C", 1, 0, "D0", 4, 8))
        self.assertEqual([s["offset"] for s in c["slots"]], [0, 4])
        # pascal Boolean GetNextEvent(INTEGER eventMask, EventRecord *theEvent): the pointer is lowest, the Boolean result sits
        # above the parameters in a 2-byte slot (value in its high-order byte), and the callee pops the 6 parameter bytes
        g = imps["GetNextEvent"]
        self.assertEqual((g["conv"], [(s["offset"], s["slot"]) for s in g["slots"]], g["result"], g["roff"], g["rslot"], g["rvoff"], g["arg_bytes"], g["pops"]),
                         ("PASCAL", [(4, 2), (0, 4)], "STACK", 6, 2, 0, 8, 6))
        n = imps["NavGetFile"]  # no trap word: still an import by name; 8 parameters, OSErr result above them
        self.assertEqual((n["conv"], n["result"], n["roff"], n["arg_bytes"], n["pops"], n["cbmask"]), ("PASCAL", "STACK", 32, 34, 32, 0x38))
        self.assertEqual((imps["ModalDialog"]["cbmask"], imps["TrackControl"]["cbmask"], c["cbmask"]), (0x1, 0x4, 0x1))
        slots = lambda name: [(s["offset"], s["slot"], s["voff"], s["size"]) for s in imps[name]["slots"]]
        # pascal NewRoutineDescriptor(ProcPtr, ProcInfoType, ISAType): the isa is an unsigned char, a word with the value in its
        # low-order byte, where classic_mm.c reads it (GUESS M6)
        self.assertEqual(slots("NewRoutineDescriptor"), [(6, 4, 0, 4), (2, 4, 0, 4), (0, 2, 1, 1)])
        # TrapType = (OSTrap, ToolTrap) is an enumeration (IM: Operating System Utilities, Summary of the Trap Manager): the
        # high-order byte, though Multiversal spells it SignedByte
        self.assertEqual(slots("NGetTrapAddress")[-1], (0, 2, 0, 1))
        self.assertEqual(slots("NSetTrapAddress")[-1], (0, 2, 0, 1))
        # a row names its library by its file (G1b-8): Navigation.yaml's are NavigationLib's, the others InterfaceLib's
        self.assertEqual({i["library"] for i in imps.values()}, {"InterfaceLib", "NavigationLib"})
        self.assertEqual({n for n, i in imps.items() if i["library"] == "NavigationLib"},
                         {e["body"]["name"] for e in base.gen.load(base.DEFS)[0]
                          if e["kind"] == "function" and e["file"] == "Navigation.yaml"} & set(imps))
        self.assertEqual((n["library"], imps["NavLoad"]["library"], imps["TickCount"]["library"]),
                         ("NavigationLib", "NavigationLib", "InterfaceLib"))
        self.assertGreater(len(imps), 1000)

    def test_mutations_fail_the_rules(self):
        """Each mutant must break at least one expectation of rules()."""
        real = dict(slot=cfm68k.slot, marshal_c=cfm68k.marshal_c, marshal_pascal=cfm68k.marshal_pascal, classify=cfm68k.classify,
                    skip_reason=cfm68k.skip_reason, imports=cfm68k.imports, tslot=layout.Types.slot)

        def after(name, change):
            def wrapped(ty, sig):
                r = real[name](ty, sig)
                change(r)
                return r
            return wrapped

        def left_to_right_offsets(r):  # offsets in declaration order, as if pushed left to right at the bottom
            off = 0
            for i, s in enumerate(r["slots"]):
                r["slots"][i] = s[:3] + (off,) + s[4:]
                off += s[4]

        def tslot(change):
            return lambda self, t: change(self, t, real["tslot"](self, t))

        def classify_arrays_by_size(ty, t):
            return ("INT", ty.size(t)) if ty.resolve(t)[0].endswith("]") else real["classify"](ty, t)

        def every_entry(entries, ty, guessed):  # no one-row-per-name grouping
            rows = []
            for e in entries:
                if e["kind"] == "function" and not real["skip_reason"](e):
                    try:
                        rows.append(dict(cfm68k.marshal(ty, e["body"]), name=e["body"]["name"], file=e["file"]))
                    except cfm68k.Open:
                        pass
            return sorted(rows, key=lambda r: r["name"])

        def last_usable(entries, ty, guessed):  # the last usable entry of a name instead of the first
            return real["imports"]([e for e in entries if e["kind"] != "function"] + list(reversed([e for e in entries if e["kind"] == "function"])), ty, guessed)

        mutants = (
            (cfm68k, "slot", lambda kind, size: (real["slot"](kind, size)[0], 0)),  # C small integers padded after
            (cfm68k, "slot", lambda kind, size: (size, 0) if kind == "EXTENDED" else real["slot"](kind, size)),  # unpadded extended
            (cfm68k, "ALIGN", 2),
            (cfm68k, "marshal_c", after("marshal_c", lambda r: r.update(pops=r["bytes"]))),  # variadic callee pops arguments
            (cfm68k, "marshal_c", after("marshal_c", lambda r: r.update(result="D0"))),  # no hidden pointer
            (cfm68k, "classify", classify_arrays_by_size),
            (cfm68k, "is_callback", lambda ty, t: False),
            (layout.Types, "slot", tslot(lambda self, t, s: (2, 1, 0) if self.one_byte_kind(t) == "boolean" else s)),  # Boolean in the low byte
            (layout.Types, "slot", tslot(lambda self, t, s: (2, 0, 0) if self.one_byte_kind(t) == "other" else s)),  # an unnamed byte in the high byte
            (layout.Types, "slot", tslot(lambda self, t, s: (2, 1, 0) if self.one_byte_kind(t) == "enum" else s)),  # an enumeration in the low byte
            (layout.Types, "slot", tslot(lambda self, t, s: (4, 0, 0) if s[2] == 1 else s)),  # records by value
            (layout.Types, "slot", tslot(lambda self, t, s: (8, 0, 0) if s[2] == 2 else s)),  # double by value
            (layout.Types, "slot", tslot(lambda self, t, s: (4, 0, 0) if t.endswith("]") or t == "Buf8" else s)),  # arrays by value
            (cfm68k, "marshal_pascal", after("marshal_pascal", lambda r: r.update(pops=r["bytes"]))),  # callee pops the result
            (cfm68k, "marshal_pascal", after("marshal_pascal", left_to_right_offsets)),
            (cfm68k, "marshal_pascal", after("marshal_pascal", lambda r: r.update(roff=0))),  # result space lowest
            (cfm68k, "marshal_pascal", after("marshal_pascal", lambda r: r.update(rvoff=0))),  # result value offset forgotten
            (cfm68k, "imports", last_usable),
            (cfm68k, "skip_reason", lambda e: None if e["body"].get("inline") else real["skip_reason"](e)),  # inline entries emitted
            (cfm68k, "skip_reason", lambda e: None if e["filt"][0] == "executor" else real["skip_reason"](e)),  # Executor entries emitted
            (cfm68k, "imports", every_entry))
        for obj, attr, mutant in mutants:
            orig = getattr(obj, attr)
            setattr(obj, attr, mutant)
            try:
                imps, _ = generate(self.tmp, ENTRIES)
            except (KeyError, AssertionError):  # the mutant broke generation itself: also a kill
                continue
            finally:
                setattr(obj, attr, orig)
            with self.assertRaises((AssertionError, KeyError), msg="%s %s survived" % (attr, mutant)):  # a missing import is a kill
                rules(self, imps)


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0]], verbosity=0)
