#!/usr/bin/env python3
"""Self-test for gen.py against the pinned Multiversal defs.

usage: test_gen.py [DEFS_DIR]   (default: ../../src/external/multiversal/defs)
Exit 77 (ctest SKIP) when PyYAML or the defs are missing. Set TMPDIR to keep scratch off tmpfs.
Run it under the build lock with the memory cap, like any other build step:
  flock -w 900 /tmp/agent-locks/darling-build.lock bash -c 'ulimit -v 4000000; python3 -I tools/classic-gen/test_gen.py'
"""
import contextlib
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
DEFS = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(HERE, "..", "..", "src", "external", "multiversal", "defs")
try:
    import yaml  # noqa: F401
except ImportError:
    print("PyYAML missing, skipping")
    sys.exit(77)
if not os.path.isdir(DEFS):
    print("Multiversal defs missing (git submodule update --init src/external/multiversal), skipping")
    sys.exit(77)
sys.path.insert(0, HERE)
import gen  # noqa: E402
import layout  # noqa: E402

TRAP_FIELDS = ("name word index toolbox reg_conv xonly status flags_set flags_mask first_arg nargs dispatcher "
               "selector has_selector ret ret_size ret_pushed ret_value_offset ret_by_pointer ret_reg").split()
ARG_FIELDS = "name type size pushed value_offset by_pointer reg".split()
TOKEN = re.compile(r'"[^"]*"|NULL|-?0x[0-9A-Fa-f]+|-?\d+')


def row(line, fields):
    toks = [t.strip('"') if t.startswith('"') else (None if t == "NULL" else int(t, 0)) for t in TOKEN.findall(line)]
    return dict(zip(fields, toks))


def args_of(text):
    """The classic_args table of a classic_traps.h text."""
    table = text[text.index("classic_args[] = {"):text.index("  {0}")]
    return [row(ln, ARG_FIELDS) for ln in table.splitlines()[1:]]


def write(path, text):
    with open(path, "w") as f:
        f.write(text)


def run(defs, out, *extra):
    """Run gen.main; returns (rc, stdout, stderr), where rc is the SystemExit message for sys.exit(str)."""
    o, e = io.StringIO(), io.StringIO()
    with contextlib.redirect_stdout(o), contextlib.redirect_stderr(e):
        try:
            rc = gen.main(["--defs", defs, "--out", out, *extra])
        except SystemExit as ex:
            rc = ex.code
    return rc, o.getvalue(), e.getvalue()


class GenTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp(prefix="m68k-gen-test-")
        cls.out = os.path.join(cls.tmp, "out")
        rc, cls.stdout, err = run(DEFS, cls.out)
        assert rc == 0, err
        text = cls.read("classic_traps.h")
        cls.args = args_of(text)
        cls.traps = {}
        for ln in re.findall(r'^  \{"\w+", 0x[0-9A-F]{4}, .*$', text, re.M):
            r = row(ln, TRAP_FIELDS)
            cls.traps.setdefault(r["name"], []).append(r)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp)

    @classmethod
    def read(cls, name, out=None):
        with open(os.path.join(out or cls.out, name)) as f:
            return f.read()

    def trap(self, name):
        rows = self.traps[name]
        self.assertEqual(len(rows), 1, name)
        return rows[0]

    def targs(self, name):
        t = self.trap(name)
        return self.args[t["first_arg"]:t["first_arg"] + t["nargs"]]

    def synth(self, entries, *extra):
        d = tempfile.mkdtemp(dir=self.tmp)
        write(os.path.join(d, "T.yaml"), json.dumps(entries))  # JSON is YAML
        return run(d, os.path.join(d, "out"), *extra), d

    def test_newhandle_is_os_register_trap(self):
        t = self.trap("NewHandle")
        self.assertEqual((t["word"], t["toolbox"], t["reg_conv"], t["xonly"], t["ret_reg"]), (0xA122, 0, 1, 0, "A0"))
        a = self.targs("NewHandle")
        self.assertEqual((len(a), a[0]["name"], a[0]["type"], a[0]["reg"]), (1, "size", "Size", "D0"))  # TrapBit flags are not arguments
        for name, word, bits in (("NewHandleClear", 0xA322, 0x200), ("NewHandleSys", 0xA522, 0x400), ("NewHandleSysClear", 0xA722, 0x600)):
            v = self.trap(name)
            self.assertEqual((v["word"], v["flags_set"], v["flags_mask"], v["nargs"]), (word, bits, 0x600, 1), name)

    def test_drawstring_is_toolbox_pascal(self):
        t = self.trap("DrawString")
        self.assertEqual((t["word"], t["toolbox"], t["reg_conv"]), (0xA884, 1, 0))
        self.assertEqual((self.targs("DrawString")[0]["size"], self.targs("DrawString")[0]["pushed"]), (4, 4))

    def test_toolbox_index_is_ten_bits(self):
        self.assertEqual(self.trap("GetResource")["index"], 0x1A0)  # 0xA9A0 & 0x3FF
        self.assertEqual(self.trap("DebugStr")["index"], 0x3FF)  # 0xABFF: above 0x1FF
        self.assertEqual(self.trap("NewHandle")["index"], 0x22)  # OS traps use the low 8 bits

    def test_pascal_sizes(self):
        seen = {(a["type"], a["size"], a["pushed"]) for a in self.args if a["type"]}
        self.assertIn(("Boolean", 1, 2), seen)  # 1-byte values are pushed as words
        self.assertIn(("INTEGER", 2, 2), seen)
        self.assertIn(("LONGINT", 4, 4), seen)
        self.assertIn(("Str255", 256, 4), seen)  # a larger array is passed by pointer
        self.assertEqual((self.trap("GetOSEvent")["ret_size"], self.trap("GetOSEvent")["ret_pushed"]), (1, 2))

    def test_pascal_slots_on_real_traps(self):
        slot = lambda a: (a["size"], a["pushed"], a["value_offset"], a["by_pointer"])
        self.assertEqual(slot(self.targs("ShowHide")[1]), (1, 2, 0, 0))  # Boolean: bit 0 of the high-order byte
        t = self.trap("StillDown")  # a Boolean result is the same
        self.assertEqual((t["ret_size"], t["ret_pushed"], t["ret_value_offset"], t["ret_by_pointer"]), (1, 2, 0, 0))
        self.assertEqual(slot(self.targs("PtInRect")[0]), (4, 4, 0, 0))  # Point: 4 bytes, by value
        self.assertEqual(slot(self.targs("PtInRect")[1]), (4, 4, 0, 0))  # Rect*: a pointer is the value
        self.assertEqual(slot(next(a for a in self.args if a["type"] == "Str255")), (256, 4, 0, 1))
        # a signed byte is pushed as a byte: the high-order byte of its word (layout.py)
        self.assertIn(("SignedByte", 1, 2, 0, 0), {(a["type"], *slot(a)) for a in self.args})
        # ISAType is an unsigned char (PowerPC System Software, Summary of the Mixed Mode Manager), so a word with the value in
        # the low-order byte, where classic_mm.c reads it (GUESS M6)
        self.assertEqual(slot(self.targs("NewRoutineDescriptor")[2]), (1, 2, 1, 0))
        # GrafVerb and DateForm are Pascal enumerations (IM I-153, I-504) that Multiversal spells as SignedByte
        for name, typ in (("StdRect", "GrafVerb"), ("IUDateString", "DateForm")):
            self.assertEqual(slot(next(a for a in self.targs(name) if a["type"] == typ)), (1, 2, 0, 0), name)

    def test_pascal_slots_of_every_kind_of_value(self):
        td = lambda n, ty: {"typedef": {"name": n, "type": ty}}
        rec = lambda n, *ms: {"struct": {"name": n, "members": [{"name": "m%d" % i, "type": m} for i, m in enumerate(ms)]}}
        types = ["Boolean", "Flag", "char", "Byte", "SignedByte", "uint8_t", "UInt8", "SInt8", "TrapType", "INTEGER", "LONGINT", "void*", "double", "float",
                 "Rec6", "Rec4", "Rec2", "Ext", "Byte[3]", "Verb", "Verb2", "GrafVerb", "DateDelta", "Extended", "comp"]
        entries = [td("Boolean", "int8_t"), td("Flag", "Boolean"), td("Verb", "int8_t"), td("Verb2", "Verb"), td("RegVerb", "int8_t"), td("Byte", "uint8_t"),
                   td("UInt8", "uint8_t"), td("SInt8", "int8_t"), td("TrapType", "SignedByte"),
                   td("GrafVerb", "SignedByte"), td("DateDelta", "char"), td("Extended", "double"), rec("comp_t", "LONGINT", "LONGINT"),
                   td("comp", "comp_t"),
                   td("SignedByte", "int8_t"), rec("Rec6", "INTEGER", "LONGINT"), rec("Rec4", "INTEGER", "INTEGER"),
                   rec("Rec2", "Byte", "Byte"), rec("Ext", "INTEGER", "LONGINT", "LONGINT", "INTEGER"),
                   {"function": {"name": "Take", "trap": 0xA9F0, "return": "double",
                                 "args": [{"name": "a%d" % i, "type": ty} for i, ty in enumerate(types)]}},
                   {"function": {"name": "TakeInRegisters", "trap": 0xA0F1, "returnreg": "D0", "return": "RegVerb",
                                 "args": [{"name": "v", "type": "RegVerb", "register": "D1"}]}}]
        (rc, _, err), d = self.synth(entries)
        self.assertEqual(rc, 0, err)
        text = self.read("classic_traps.h", os.path.join(d, "out"))
        got = {a["type"]: (a["pushed"], a["value_offset"], a["by_pointer"]) for a in args_of(text)}
        self.assertEqual(got, {"Boolean": (2, 0, 0), "Flag": (2, 0, 0), "char": (2, 1, 0), "Byte": (2, 1, 0), "SignedByte": (2, 0, 0),
                               "uint8_t": (2, 1, 0), "UInt8": (2, 1, 0), "SInt8": (2, 0, 0), "TrapType": (2, 0, 0), "INTEGER": (2, 0, 0), "LONGINT": (4, 0, 0), "void*": (4, 0, 0),
                               "double": (4, 0, 2), "float": (4, 0, 2), "Extended": (4, 0, 1), "comp": (4, 0, 2),
                               "GrafVerb": (2, 0, 0), "DateDelta": (2, 1, 0), "Rec6": (4, 0, 1), "Rec4": (4, 0, 0), "Rec2": (2, 0, 0),
                               "Ext": (4, 0, 1), "Byte[3]": (4, 0, 0), "Verb": (2, 0, 0), "Verb2": (2, 0, 0), "RegVerb": (2, 0, 0)})
        t = re.search(r'^  \{"Take", .*$', text, re.M).group(0)
        self.assertEqual({k: row(t, TRAP_FIELDS)[k] for k in ("ret_size", "ret_pushed", "ret_value_offset", "ret_by_pointer")},
                         {"ret_size": 8, "ret_pushed": 4, "ret_value_offset": 0, "ret_by_pointer": 2})  # a double result is a pointer too
        self.assertIn("#define CLASSIC_PASCAL_ENUM1_OFFSET 0", text)
        self.assertIn("#define CLASSIC_PASCAL_BYTE1_OFFSET 1", text)
        # IM enumerations (GrafVerb) and unsigned one-byte types IM does not describe (UInt8) are listed once per type, only for
        # Pascal traps; a plain uint8_t, an IM-named byte (DateDelta is a char) and a register-only type are not
        guess = [ln.split("\t")[:2] for ln in self.read("GUESS.tsv", os.path.join(d, "out")).splitlines()[1:] if not ln.startswith("cfm68k")]
        self.assertEqual(sorted(guess), [["pascal-byte1", "UInt8"],
                                         ["pascal-enum1", "GrafVerb"], ["pascal-enum1", "TrapType"]])

    def test_selector_dispatcher(self):
        t = self.trap("TempNewHandle")
        self.assertEqual((t["word"], t["dispatcher"], t["selector"]), (0xA88F, "OSDispatch", 29))
        self.assertEqual((t["has_selector"], self.trap("NewHandle")["has_selector"], self.trap("NewHandle")["selector"]), (1, 0, 0))
        self.assertIn('{"OSDispatch", 0xA88F, "StackW"}', self.read("classic_traps.h"))

    def test_trap_side_entry_wins_over_caller_glue(self):
        a = self.targs("FlushEvents")  # the not-for: executor entry is Pascal; the trap takes D0 halves
        self.assertEqual((self.trap("FlushEvents")["reg_conv"], [x["reg"] for x in a]), (1, ["D0LowWord", "D0HighWord"]))
        for name in ("OSEventAvail", "GetOSEvent"):
            self.assertEqual((self.trap(name)["ret_reg"], self.trap(name)["xonly"]), ("D0Minus1Boolean", 0), name)

    def test_opaque_executor_stub_rows_keep_types_but_no_registers(self):
        t = self.trap("LoadSeg")  # no non-Executor declaration: word and name only
        self.assertEqual((t["word"], t["xonly"], t["reg_conv"], t["nargs"], t["ret"]), (0xA9F0, 1, 2, 0, None))
        for name, word, types, ret, mask in (("PostEvent", 0xA02F, ["INTEGER", "LONGINT"], "OSErr", 0),
                                             ("ADBOp", 0xA07C, ["Ptr", "ProcPtr", "Ptr", "INTEGER"], "OSErr", 0),
                                             ("UpperString", 0xA054, ["StringPtr", "Boolean"], None, 0),
                                             ("RelString", 0xA050, ["ConstStringPtr"] * 2 + ["Boolean"] * 2, "INTEGER", 0x600),
                                             ("EqualString", 0xA03C, ["ConstStringPtr"] * 2 + ["Boolean"] * 2, "Boolean", 0x600)):
            t = self.trap(name)
            self.assertEqual((t["word"], t["xonly"], t["reg_conv"], t["ret"], t["ret_reg"], t["flags_mask"]), (word, 1, 2, ret, None, mask), name)
            self.assertEqual(([a["type"] for a in self.targs(name)], {a["reg"] for a in self.targs(name)}), (types, {None}), name)

    def test_trapbits_selector_is_in_the_word(self):
        for name, word in (("Gestalt", 0xA1AD), ("NewGestalt", 0xA3AD), ("ReplaceGestalt", 0xA5AD)):
            self.assertEqual((self.trap(name)["word"], self.trap(name)["dispatcher"], self.trap(name)["has_selector"]), (word, None, 0), name)

    def test_file_trap_variants(self):
        self.assertEqual((self.trap("PBReadSync")["word"], self.trap("PBReadAsync")["word"]), (0xA002, 0xA402))
        self.assertEqual((self.trap("PBReadAsync")["flags_set"], self.trap("PBReadSync")["flags_set"]), (0x400, 0))
        w = self.trap("PBOpenWDAsync")
        self.assertEqual((w["word"], w["dispatcher"], w["selector"], w["nargs"]), (0xA660, "FSDispatch", 1, 1))
        self.assertNotIn("PBOpen", self.traps)  # the base name is replaced by its Sync and Async variants

    def test_ticks_lowmem_from_osevent_and_sorted(self):
        text = self.read("classic_lowmem.h")
        self.assertIn('{"Ticks", "ULONGINT", 0x16A, 4, "OSEvent.yaml"}', text)
        addrs = [int(a, 16) for a in re.findall(r'^  \{"\w+", "[^"]*", 0x([0-9A-F]+),', text, re.M)]
        self.assertGreater(len(addrs), 200)  # all files, not just LowMem.yaml
        self.assertEqual(addrs, sorted(addrs))
        self.assertIn('"ROM85"', text)  # a "don't know where" comment is not a guess

    def test_extra_defs_extend_system_tables(self):
        d = tempfile.mkdtemp(dir=self.tmp)
        extra = os.path.join(d, "extra.yaml")
        write(extra, "- lowmem: {name: ExtraGlobal, type: LONGINT, address: 0x0F00, comment: public table}\n")
        out = os.path.join(d, "out")
        rc, _, err = run(DEFS, out, "--extra-defs", extra)
        self.assertEqual(rc, 0, err)
        text = self.read("classic_lowmem.h", out)
        self.assertIn('{"ExtraGlobal", "LONGINT", 0xF00, 4, "extra.yaml"}', text)

    def test_memerror_is_the_0x220_read(self):
        self.assertIn('{"MemError", "OSErr", "*(INTEGER *)0x0220", 544, 2}', self.read("classic_traps.h"))

    def test_guessed_entries_are_listed_not_emitted(self):
        guess = {ln.split("\t")[1]: ln.split("\t")[3] for ln in self.read("GUESS.tsv").splitlines()[1:]}
        lowmem, traps = self.read("classic_lowmem.h"), self.read("classic_traps.h")
        for name, why in (("nilhandle", "MADEUP"), ("JFLUSH", "guess"), ("lastlowglobal", "MadeUp"), ("WDCBsPtr", "idunno"),
                          ("trapvectors", "WHOKNOWS"), ("SCSIFlags", "uknown"), ("JUnknown574", "Unknown"),
                          ("FinaleUnknown1", "Unknown"), ("DirectorUnknown4", "Unknown"), ("JHideCursor", "Private.a"),
                          ("ScriptRunStatus", "Not sure"), ("FindScriptRun", "excluded type ScriptRunStatus")):
            self.assertIn(why, guess[name], name)
            self.assertNotIn('"%s"' % name, lowmem + traps)
        for real in ("envMachUnknown", "kAEUnknownSource", "AESizeOfParam"):  # real API with a stray note nearby
            self.assertNotIn(real, guess)
        self.assertEqual((self.trap("AESizeOfParam")["dispatcher"], self.trap("AESizeOfParam")["selector"]), ("Pack8", 0x829))
        kinds = [ln.split("\t")[0] for ln in self.read("GUESS.tsv").splitlines()[1:]]
        self.assertEqual((kinds.count("pascal-enum1"), kinds.count("pascal-byte1")), (8, 2))  # used by Pascal traps (ISAType) and imports (UInt8)
        self.assertIn("GrafVerb", guess)
        self.assertIn("DateForm", guess)
        self.assertNotIn("DateDelta", guess)  # a char: IM's Byte rule applies
        self.assertIn("IM does not describe", guess["ISAType"])
        self.assertEqual(len(kinds) - 8 - 2 - kinds.count("funptr") - kinds.count("cfm68k"), 36)
        self.assertEqual(sum("Private.a" in why for why in guess.values()), 14)

    def test_layouts_match_yaml_size(self):
        rows = re.findall(r'^  \{"\w+", \d, (\d+), (-?\d+)\},$', self.read("classic_layouts.h"), re.M)
        checked = [r for r in rows if r[1] != "-1"]
        self.assertGreater(len(checked), 150)
        self.assertEqual([r for r in checked if r[0] != r[1]], [])

    def test_procinfo(self):
        text = self.read("classic_procinfo.h")
        self.assertIn('{"ModalFilterUPP", 0x00000FD0}', text)  # Boolean result, three pointer arguments
        self.assertIn('{"ControlActionUPP", 0x000002C0}', text)  # no result, ControlHandle + INTEGER
        # kRegisterBased, OSErr result in D0, ParmBlkPtr in A0, DCtlPtr in A1 (IM: Mixed Mode Manager)
        self.assertIn('{"DriverUPP", 0x00179822}', text)
        self.assertIn('{"SecondaryInterruptHandler2", 0x000003F1}', text)  # kCStackBased, 4-byte result

    def test_procinfo_register_result_other_than_d0(self):
        (rc, _, err), d = self.synth([{"funptr": {"name": "RegUPP", "return": "void*", "returnreg": "A0",
                                                  "args": [{"name": "x", "type": "INTEGER", "register": "D1"}]}}])
        self.assertEqual(rc, 0, err)
        # kind 2 | 4-byte result (3 << 4) | result register A0 = 4 << 6 | INTEGER in D1: (2 | 1 << 2) << 11
        self.assertIn('{"RegUPP", 0x00003132}', self.read("classic_procinfo.h", os.path.join(d, "out")))

    def test_opaque_row_does_not_inherit_registers_from_caller_glue(self):
        glue = {"function": {"name": "F", "return": "INTEGER", "returnreg": "D0",
                             "args": [{"name": "x", "type": "INTEGER", "register": "D1"}]}}
        stub = {"only-for": "Executor", "function": {"name": "F", "executor_raw": True, "trap": 0xA0F0}}
        (rc, _, err), d = self.synth([glue, stub])
        self.assertEqual(rc, 0, err)
        text = self.read("classic_traps.h", os.path.join(d, "out"))
        self.assertIn('{"x", "INTEGER", 2, 2, 0, 0, NULL}', text)
        self.assertRegex(text, r'\{"F", 0xA0F0, 240, 0, 2, 1, 0, 0x0, 0x0, 0, 1, NULL, 0x0U, 0, "INTEGER", 2, 2, 0, 0, NULL\}')

    def compile_headers(self, out, *body):
        """Build a C program that includes the four generated headers, with the host compiler and -Wall -Werror."""
        cc = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        if not cc:
            self.skipTest("no host C compiler")
        src, exe = os.path.join(out, "check.c"), os.path.join(out, "check")
        write(src, "\n".join(['#include "classic_%s.h"' % h for h in ("traps", "lowmem", "layouts", "procinfo")] + [
            "#include <string.h>", "int main(void) {", *body, "return sizeof classic_traps + sizeof classic_args + sizeof classic_inlines"
            " + sizeof classic_dispatchers + sizeof classic_lowmems + sizeof classic_layouts + sizeof classic_procinfos == 0; }"]))
        proc = subprocess.run([cc, "-Wall", "-Werror", "-Wextra", "-Wno-unused-parameter", "-I", out, src, "-o", exe],
                              capture_output=True, text=True)
        self.assertEqual(proc.returncode, 0, proc.stderr)
        return subprocess.run([exe]).returncode

    def test_generated_headers_compile_with_wall_werror(self):
        self.assertEqual(self.compile_headers(self.out), 0)

    def test_selectors_above_int_max_are_emitted_unchanged(self):
        disp = {"dispatcher": {"name": "Big", "trap": 0xA8FD, "selector-location": "StackL"}}
        fn = lambda n, sel: {"function": {"name": n, "dispatcher": "Big", "selector": sel, "args": []}}
        (rc, _, err), d = self.synth([disp, fn("Hi", 0xD0000000), fn("Edge", 0x80000000), fn("Lo", 0x7FFFFFFF), fn("Zero", 0)])
        self.assertEqual(rc, 0, err)
        out = os.path.join(d, "out")
        text = self.read("classic_traps.h", out)
        for name, sel in (("Hi", 0xD0000000), ("Edge", 0x80000000), ("Lo", 0x7FFFFFFF), ("Zero", 0)):
            r = row(re.search(r'^  \{"%s", .*$' % name, text, re.M).group(0), TRAP_FIELDS)
            self.assertEqual((r["selector"], r["has_selector"]), (sel, 1), name)
        checks = ['for (unsigned i = 0; i < sizeof classic_traps / sizeof classic_traps[0]; i++)',
                  '  if (!strcmp(classic_traps[i].name, "Hi") && (long long)classic_traps[i].selector == 0xD0000000LL && classic_traps[i].has_selector) return 0;',
                  "return 3;"]
        self.assertEqual(self.compile_headers(out, *checks), 0)  # the program itself returns 0 only when Hi is found unchanged

    def test_sizes_must_fit_the_header_columns(self):
        with self.assertRaisesRegex(ValueError, "does not fit an unsigned short"):
            self.synth([{"lowmem": {"name": "big", "type": "Byte[70000]", "address": 256}}])

    def test_does_not_exist_only_counts_for_the_entry_itself(self):
        td = lambda n, c: {"typedef": {"name": n, "type": "INTEGER", "comment": c}}
        (rc, _, err), d = self.synth([td("Mine", "Mine does not exist on 7.1"), td("Other", "Note: Elsewhere does not exist")])
        self.assertEqual(rc, 0, err)
        guess = self.read("GUESS.tsv", os.path.join(d, "out"))
        self.assertIn("Mine\tT.yaml\tcomment or name mentions 'does not exist'", guess)
        self.assertNotIn("Other", guess)

    def test_constant_evaluator_is_arithmetic_only(self):
        c = layout.Types([]).const
        self.assertEqual((c("(1 << 3) | 2"), c("-1 & 0xFF"), c("~0"), c("3 * 4 - 2")), (10, 255, -1, 10))
        for bad in ("().__class__", "2**2**99", "1<<10**9", "1 << 100", "0xFFFFFFFFFFFFFFFF * 0xFFFFFFFFFFFFFFFF", "1 << (1 << 40)", "__import__('os')", "unknown_name", "'macs'", "2 ** 3"):
            with self.assertRaises(ValueError, msg=bad):
                c(bad)

    def test_procinfo_size_code_follows_the_pascal_slot(self):
        up = {"funptr": {"name": "SlotUPP", "args": [{"name": "a", "type": "Byte[2]"}, {"name": "b", "type": "Byte[40]"},
                                                      {"name": "c", "type": "double"}]}}
        (rc, _, err), d = self.synth([up])
        self.assertEqual(rc, 0, err)
        # 2-byte array by value: code 2 at bit 6; larger array and double by pointer: code 3 at bits 8 and 10
        self.assertIn('{"SlotUPP", 0x00000F80}', self.read("classic_procinfo.h", os.path.join(d, "out")))

    def test_procinfo_c_convention_and_inexpressible_arguments(self):
        rec = lambda n, *ms: {"struct": {"name": n, "members": [{"name": "m%d" % i, "type": m} for i, m in enumerate(ms)]}}
        funptr = lambda n, ret, *types, **kw: {"funptr": dict(name=n, args=[{"type": ty} for ty in types], **kw,
                                                              **({"return": ret} if ret else {}))}
        (rc, _, err), d = self.synth([
            rec("Rec8", "LONGINT", "LONGINT"),
            funptr("CArray", None, "Byte[2]", callconv="C"),  # C: an array argument decays to a pointer, code 3
            funptr("PascalArray", None, "Byte[2]"),  # Pascal: 2 bytes by value, code 2
            funptr("CByte", "Byte", "Byte", "INTEGER", "LONGINT", callconv="C"),  # 1, 2 and 4 bytes: codes 1, 2, 3
            funptr("CRec8", None, "Rec8", callconv="C"),  # 8 bytes by value cannot be described
            funptr("PascalOdd", None, "Byte[3]")])  # nor can 3 bytes by value
        self.assertEqual(rc, 0, err)
        out = os.path.join(d, "out")
        table = self.read("classic_procinfo.h", out)
        self.assertEqual(re.findall(r'\{"(\w+)", (0x[0-9A-F]+)\}', table),
                         [("CArray", "0x000000C1"), ("PascalArray", "0x00000080"), ("CByte", "0x00000E51")])
        guess = self.read("GUESS.tsv", out)
        self.assertIn("CRec8\tT.yaml\tprocInfo cannot describe it: Rec8 is 8 bytes by value", guess)
        self.assertIn("PascalOdd\tT.yaml\tprocInfo cannot describe it: Byte[3] is 3 bytes by value", guess)

    def test_typedef_cycle_is_an_error(self):
        td = lambda n, ty: {"typedef": {"name": n, "type": ty}}
        with self.assertRaisesRegex(ValueError, "typedef cycle"):
            self.synth([td("A", "B"), td("B", "A"), {"function": {"name": "F", "trap": 0xA9F0, "args": [{"name": "x", "type": "A"}]}}])

    def test_mac68k_layout_rules(self):
        byte, long_ = {"name": "a", "type": "Byte"}, {"name": "b", "type": "LONGINT"}
        entries = [
            {"struct": {"name": "Odd", "members": [byte, dict(byte, name="b"), dict(byte, name="c")], "size": 4}},
            {"struct": {"name": "ByteLong", "members": [byte, long_], "size": 6}},
            {"struct": {"name": "ByteLongPower", "align": "power", "members": [byte, long_], "size": 8}},
            {"struct": {"name": "PowerByteArray", "align": "power", "members": [byte, {"name": "b", "type": "Byte[3]"}], "size": 4}},
            {"struct": {"name": "PowerShortArray", "align": "power", "members": [byte, {"name": "b", "type": "INTEGER[3]"}], "size": 8}},
            {"union": {"name": "U", "members": [{"name": "a", "type": "Byte[3]"}, {"name": "b", "type": "INTEGER"}], "size": 4}},
            {"enum": {"values": [{"name": "kZero"}, {"name": "kOne"}, {"name": "kTwo"}]}},  # implicit values count up
            {"struct": {"name": "ImplicitLength", "members": [{"name": "a", "type": "Byte[kTwo]"}], "size": 2}},
            {"common": {"name": "C", "members": [byte]}},
            {"struct": {"name": "Nested", "members": [{"common": "C"}, {"name": "u", "union": [
                {"name": "i", "type": "INTEGER"}, {"name": "l", "type": "LONGINT"}]}], "size": 6}},
        ]
        (rc, _, err), d = self.synth(entries)
        self.assertEqual(rc, 0, err)
        got = re.findall(r'\{"(\w+)", \d, (\d+), \d+\}', self.read("classic_layouts.h", os.path.join(d, "out")))
        self.assertEqual(sorted(got), [("ByteLong", "6"), ("ByteLongPower", "8"), ("ImplicitLength", "2"), ("Nested", "6"), ("Odd", "4"),
                                       ("PowerByteArray", "4"), ("PowerShortArray", "8"), ("U", "4")])

    def test_unknown_array_length_is_an_error(self):
        with self.assertRaisesRegex(ValueError, "unknown array length 'nope'"):
            self.synth([{"struct": {"name": "S", "members": [{"name": "a", "type": "Byte[nope]"}]}}])

    def test_overlapping_lowmem_fails_but_aliases_and_guesses_do_not(self):
        lm = lambda n, ty, addr, **kw: {"lowmem": dict(name=n, type=ty, address=addr, **kw)}
        (rc, _, err), _ = self.synth([lm("a", "LONGINT", 256), lm("b", "INTEGER", 258)])
        self.assertEqual(rc, 1)
        self.assertIn("b (0x102) overlaps a", err)
        (rc, _, err), _ = self.synth([lm("a", "LONGINT", 256), lm("alias", "LONGINT", 256)])  # MacPgm and heapcheck
        self.assertEqual(rc, 0, err)
        (rc, _, err), _ = self.synth([lm("a", "LONGINT", 256), lm("public", "INTEGER", 258, **{"allow-overlap": True})])
        self.assertEqual(rc, 0, err)
        (rc, _, err), _ = self.synth([lm("a", "LONGINT", 256), lm("g", "INTEGER", 258, comment="a guess")])
        self.assertEqual(rc, 0, err)

    def test_mapping_hook(self):
        m = os.path.join(self.tmp, "map.tsv")
        for text, msg in (("NoSuchTrap\tabsent\n", "names no trap"), ("NewHandle absent\n", "expected name<TAB>status"),
                          ("NewHandle\tabsent\nNewHandle\ttodo\n", "mapped twice"), ("NewHandle\tunmapped\n", "is not one of"),
                          ("NewHandle\tmaybe\n", "is not one of")):
            write(m, text)
            rc, _, _ = run(DEFS, os.path.join(self.tmp, "mapped"), "--mapping", m)
            self.assertIn(msg, str(rc), text)
        write(m, "# comment\n\nNewHandle\tabsent\n")
        self.assertEqual(run(DEFS, os.path.join(self.tmp, "mapped"), "--mapping", m)[0], 0)
        self.assertRegex(self.read("classic_traps.h", os.path.join(self.tmp, "mapped")), r'\{"NewHandle", 0xA122, 34, 0, 1, 0, 1,')
    def glue(self, mapping_text):
        """Run the generator with a mapping and --glue; returns (rc, glue text or '', stderr)."""
        m = os.path.join(self.tmp, "glue-map.tsv")
        write(m, mapping_text)
        g = os.path.join(self.tmp, "glue.c")
        if os.path.exists(g):
            os.remove(g)
        rc, _, err = run(DEFS, os.path.join(self.tmp, "glue-out"), "--mapping", m, "--glue", g)
        if not os.path.exists(g):
            return rc, "", err
        with open(g) as f:
            return rc, f.read(), err

    def test_glue_selector_dispatched_traps(self):
        """A dispatched trap's row is the dispatcher's word plus where its selector is and what it is (Multiversal's selector-location): D0L
        for QDExtensions, D0W, and StackW, where the selector word sits above the return address and the trap pops it with its arguments."""
        rc, text, err = self.glue("LockPixels\tdarling\nSmallFract2Fix\tdarling\nGetGWorld\tdarling\n")
        self.assertEqual(rc, 0, err)
        self.assertIn('{"LockPixels", 0xAB1D, 0x0BFF, cg_LockPixels, 0, 2, 0, 0xFFFFFFFFU, 0x40001U, 0, 0},', text)
        self.assertIn('{"GetGWorld", 0xAB1D, 0x0BFF, cg_GetGWorld, 0, 2, 0, 0xFFFFFFFFU, 0x80005U, 0, 0},', text)
        self.assertIn('{"SmallFract2Fix", 0xA82E, 0x0BFF, cg_SmallFract2Fix, 0, 4, 2, 0xFFFFU, 0x2U, 0, 0},', text)
        body = text.split("cg_SmallFract2Fix(")[1].split("}")[0]  # selector (2), argument (2), result (4) above the return address
        self.assertIn("classic_get16(sp + 6)", body)
        self.assertIn("classic_put32(sp + 8, ", body)
        self.assertIn("cg_rts(e, r, 4);", body)
        self.assertIn("cg_rts(e, r, 4);", text.split("cg_LockPixels(")[1].split("}")[0])  # D0L: the handle, 4 bytes, no selector on the stack
        rc, _, err = self.glue("LockPixels\tdarling\nUnlockPixels\tdarling\nGetGWorld\tdarling\nSetGWorld\tdarling\t\tptrs=none\n")
        self.assertEqual(rc, 0, err)
        for sel in ("0x40001U", "0x40002U"):  # one row for each selector of the same word
            rc, text, err = self.glue("LockPixels\tdarling\nUnlockPixels\tdarling\n")
            self.assertEqual(rc, 0, err)
            self.assertIn(sel, text)

    def test_appearance_dispatch_selectors(self):
        """_AppearanceDispatch ($AA74) takes its selector as a word in D0; the numbers are those of the 68K inlines of Universal Interfaces."""
        extra = os.path.join(HERE, "appearance-dispatch.yaml")
        m = os.path.join(self.tmp, "appearance-map.tsv")
        write(m, "SetThemePen\tdarling\nDrawThemePrimaryGroup\tdarling\nRegisterAppearanceClient\tdarling\n"
              "DrawThemeMenuTitle\tdarling\t\tprocs=inTitleProc\nPlayThemeSound\ttodo\n")
        g = os.path.join(self.tmp, "appearance-glue.c")
        rc, _, err = run(DEFS, os.path.join(self.tmp, "appearance-out"), "--extra-defs", extra, "--mapping", m, "--glue", g)
        self.assertEqual(rc, 0, err)
        with open(g) as f:
            text = f.read()
        for name, sel in (("SetThemePen", 0x01), ("DrawThemePrimaryGroup", 0x0C), ("RegisterAppearanceClient", 0x15),
                          ("DrawThemeMenuTitle", 0x19)):
            self.assertIn('{"%s", 0xAA74, 0x0BFF, cg_%s, 0, 1, 0, 0xFFFFU, 0x%XU, 0, 0},' % (name, name, sel), text)
        self.assertNotIn("cg_PlayThemeSound", text)

    def test_glue_screen_hint_marks_a_trap_that_leaves_the_screen_alone(self):
        """screen=none sets the last field of the trap's row, and any other value is refused."""
        rc, text, err = self.glue("ReserveEntry\tdarling\t\tscreen=none\nGetResource\tdarling\n")
        self.assertEqual(rc, 0, err)
        self.assertIn('{"ReserveEntry", 0xAA3E, 0x0BFF, cg_ReserveEntry, 0, 0, 0, 0x0U, 0x0U, 1, 0},', text)
        self.assertIn('{"GetResource", 0xA9A0, 0x0BFF, cg_GetResource, 0, 0, 0, 0x0U, 0x0U, 0, 0},', text)
        rc, _, err = self.glue("ReserveEntry\tdarling\t\tscreen=all\n")
        self.assertIn("screen=all: the only value is none", str(rc) + err)

    def test_glue_idle_hint_marks_a_trap_that_only_asks(self):
        """idle=neutral sets the last field of the trap's row, and any other value is refused."""
        rc, text, err = self.glue("ReserveEntry\tdarling\t\tidle=neutral\nGetResource\tdarling\n")
        self.assertEqual(rc, 0, err)
        self.assertIn('{"ReserveEntry", 0xAA3E, 0x0BFF, cg_ReserveEntry, 0, 0, 0, 0x0U, 0x0U, 0, 1},', text)
        self.assertIn('{"GetResource", 0xA9A0, 0x0BFF, cg_GetResource, 0, 0, 0, 0x0U, 0x0U, 0, 0},', text)
        rc, _, err = self.glue("ReserveEntry\tdarling\t\tidle=yes\n")
        self.assertIn("idle=yes: the only value is neutral", str(rc) + err)

    def test_glue_offsets_follow_the_pascal_frame(self):
        rc, text, err = self.glue("GetResource\tdarling\nCheckItem\tdarling\nSetItemIcon\tdarling\nGetPixel\tdarling\n")
        self.assertEqual(rc, 0, err)
        fn = lambda n: text[text.index("static void cg_%s(" % n):].split("\n}\n")[0]
        # GetResource(type: ResType, id: INTEGER) returns Handle: [return][id][type][result]
        r = fn("GetResource")
        self.assertIn("classic_get32(sp + 6)", r)
        self.assertIn("classic_get16(sp + 4)", r)
        self.assertIn("classic_put32(sp + 10,", r)
        self.assertIn("cg_rts(e, r, 6);", r)
        # CheckItem(menu, item, checked: Boolean): the Boolean is the high byte (offset 4), the item at 6, the menu at 8
        c = fn("CheckItem")
        self.assertIn("sp[4]", c)
        self.assertIn("classic_get16(sp + 6)", c)
        self.assertIn("classic_get32(sp + 8)", c)
        self.assertIn("sp[5]", fn("SetItemIcon"))  # a Byte is the low byte of its word
        self.assertIn("classic_put16(sp + 8, (uint16_t)((uint8_t)res << 8));", fn("GetPixel"))  # the result slot is above h and v

    def test_glue_register_traps(self):
        rc, text, err = self.glue("NewHandle\tdarling\nGetHandleSize\tdarling\nGestalt\tdarling\n")
        self.assertEqual(rc, 0, err)
        self.assertIn("cg_set_a(r, 0, cg_guest(e, res));", text)  # returnreg A0
        self.assertIn("(uint32_t)(int32_t)MemError()", text)      # ReturnMemErr<D0>
        self.assertIn("if (err) cg_set_d(r, 0,", text)            # ReturnMemErrConditional<D0>
        self.assertIn("cg_set_a(r, 0, (uint32_t)out1);", text)    # Out<A0>
        self.assertIn('{"NewHandle", 0xA122, 0x0EFF,', text)
        self.assertIn('{"Gestalt", 0xA1AD, 0x0EFF,', text)

    def test_device_manager_immediate_bit_is_the_plain_call(self):
        """_Control, _Status and _KillIO with the IMMED modifier (0xA204, 0xA205, 0xA206) are the calls without it: bit 9 is outside the row's mask,
        while the other traps of the group keep it (0xA200 is _HOpen, not _Open)."""
        rc, text, err = self.glue("".join("%s\tdarling\tx\tfn=classic_%s ptrs=ioNamePtr\n" % (n, n) for n in ("PBControlSync", "PBStatusSync", "PBKillIOSync", "PBControlAsync")))
        self.assertEqual(rc, 0, err)
        self.assertIn('{"PBControlSync", 0xA004, 0x0CFF,', text)
        self.assertIn('{"PBStatusSync", 0xA005, 0x0CFF,', text)
        self.assertIn('{"PBKillIOSync", 0xA006, 0x0CFF,', text)
        self.assertIn('{"PBControlAsync", 0xA404, 0x0CFF,', text)

    def test_os_trap_bit_8_is_outside_the_row_mask(self):
        """Bit 8 of an Operating System trap word only says whether the caller gets A0 back (IM: Operating System Utilities, Trap Manager), so
        _PurgeSpace issued as 0xA162 and as 0xA062 is the same trap; a Toolbox trap keeps bit 8 and drops the auto-pop bit."""
        rc, text, err = self.glue("PurgeSpace\tdarling\tx\tfn=classic_PurgeSpace\nPurgeSpaceSys\tdarling\tx\tfn=classic_PurgeSpaceSys\nInitFonts\tdarling\tx\tfn=classic_InitFonts\n")
        self.assertEqual(rc, 0, err)
        self.assertIn('{"PurgeSpace", 0xA062, 0x0EFF,', text)
        self.assertIn('{"PurgeSpaceSys", 0xA462, 0x0EFF,', text)
        self.assertIn('{"InitFonts", 0xA8FE, 0x0BFF,', text)

    def test_mocks_stand_in_for_every_function_the_glue_calls(self):
        """--mocks writes a weak host-test definition, with the glue's own prototype, of each Darling function the glue declares."""
        m = os.path.join(self.tmp, "mock-map.tsv")
        write(m, "NewHandle\tdarling\nBitTst\tdarling\nBitSet\tdarling\nHiWord\tdarling\nGetResource\tdarling\n")
        g, k = os.path.join(self.tmp, "mock-glue.c"), os.path.join(self.tmp, "mock-mocks.c")
        rc, _, err = run(DEFS, os.path.join(self.tmp, "mock-out"), "--mapping", m, "--glue", g, "--mocks", k)
        self.assertEqual(rc, 0, err)
        glue, mocks = self.read("mock-glue.c", self.tmp), self.read("mock-mocks.c", self.tmp)
        protos = re.findall(r"^extern (.*?)\((.*)\);$", glue, re.M)
        self.assertGreaterEqual(len(protos), 5)
        for head, params in protos:  # every function the glue declares has a weak definition of the same result and parameter types
            self.assertIn("__attribute__((weak)) " + head + "(", mocks)
            self.assertEqual(len(re.findall(r"\b" + re.escape(head.split()[-1].lstrip("*")) + r"\(", mocks)), 1, head)
        self.assertIn("__attribute__((weak)) uint8_t BitTst(void *a0, int32_t a1)", mocks)
        self.assertIn('mock_rec("BitTst", 2, v);', mocks)
        self.assertIn("return (uint8_t)classic_mock_ret;", mocks)
        self.assertIn("return (void *)classic_mock_ret;", mocks)  # a pointer result
        self.assertIn("__attribute__((weak)) int16_t MemError(void)", mocks)
        self.assertIn("void BitSet(void *a0, int32_t a1)", mocks)
        self.assertNotIn("return", mocks.split("void BitSet(void *a0, int32_t a1)")[1].split("}")[0])  # no result from a procedure
        cc = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        if cc:  # the stand-ins compile warning-free
            r = subprocess.run([cc, "-std=c11", "-Wall", "-Wextra", "-Wpedantic", "-Wconversion", "-Wno-sign-conversion", "-Werror", "-c",
                                os.path.join(self.tmp, "mock-mocks.c"), "-o", os.path.join(self.tmp, "mock-mocks.o")], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)

    def test_late_bound_glue_finds_carbon_functions_at_run_time(self):
        """--late-bind: a Darling function of Carbon is called through a pointer classic_glue_import finds on first use; the classic
        layer's own functions stay direct, and their rows are marked as needing a 68k launch."""
        m = os.path.join(self.tmp, "late-map.tsv")
        write(m, "NewHandle\tdarling\tx\tfn=classic_NewHandle\nGetResource\tdarling\nBitTst\tdarling\n")
        g = os.path.join(self.tmp, "late-glue.c")
        rc, _, err = run(DEFS, os.path.join(self.tmp, "late-out"), "--mapping", m, "--glue", g, "--late-bind")
        self.assertEqual(rc, 0, err)
        glue = self.read("late-glue.c", self.tmp)
        self.assertIn("extern void (*classic_glue_import(const char *name))(void);", glue)
        self.assertIn('p = (void *(*)(int32_t, int16_t))classic_glue_import("GetResource");', glue)
        self.assertIn("#define GetResource classic_late_GetResource", glue)
        self.assertIn("extern void *classic_NewHandle(int32_t);", glue)  # the classic layer's own function is linked
        self.assertNotIn("classic_late_classic_NewHandle", glue)
        self.assertIn('{"NewHandle", 0xA122, 0x0EFF, cg_NewHandle, 1, 0, 0, 0x0U, 0x0U, 0, 0},', glue)
        self.assertIn('{"GetResource", 0xA9A0, 0x0BFF, cg_GetResource, 0, 0, 0, 0x0U, 0x0U, 0, 0},', glue)
        cc = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        if cc:
            r = subprocess.run([cc, "-std=c11", "-Wall", "-Wextra", "-Wpedantic", "-Wconversion", "-Wno-sign-conversion", "-Werror", "-c",
                                "-I", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "src", "frameworks", "Carbon", "Classic"),
                                g, "-o", os.path.join(self.tmp, "late-glue.o")], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)

    APPEARANCE = os.path.join(HERE, "appearance-101.yaml")

    def imports(self, entries=None, name="x"):
        """Runs the generator with a second --defs (the committed file, or the given entries) and the glue; returns (rc, err, out dir)."""
        out = os.path.join(self.tmp, "imp-" + name)
        path = self.APPEARANCE
        if entries is not None:
            path = os.path.join(self.tmp, "appearance-%s.yaml" % name)
            write(path, json.dumps(entries))  # JSON is YAML
        rc, _, err = run(DEFS, out, "--defs", path, "--glue", os.path.join(out, "g.c"), "--late-bind",
                         "--check", os.path.join(out, "chk.c"), "--check-header", "HIToolbox/Appearance.h")
        return rc, err, out

    def test_the_30_appearance_imports_get_typed_wrappers_and_frames(self):
        rc, err, out = self.imports()
        self.assertEqual(rc, 0, err)
        text = self.read("classic_appearance_imports.h", out)
        rows = re.findall(r'^\t\{"AppearanceLib", "(\w+)", 0x([0-9A-F]{8})U, 0, classic_appimp_\1\},$', text, re.M)
        self.assertEqual(len(rows), 30)
        self.assertIn("enum { CLASSIC_APPEARANCE_IMPORT_COUNT = 30 };", text)
        info = {n: int(p, 16) for n, p in rows}
        self.assertEqual(info["RegisterAppearanceClient"], 0x30)  # OSStatus (void): a 4-byte result and no parameter
        self.assertEqual(info["IsThemeInColor"], 0x190)  # Boolean (SInt16, Boolean): the result is one byte, the parameters 2 + 2
        self.assertEqual(info["SetThemeWindowBackground"], 0x6F0)  # (WindowRef, SInt16, Boolean): 4 + 2 + 2
        self.assertEqual(info["DrawThemeMenuItem"], 0x3EABF0)  # two Rect pointers, two SInt16, two UInt16, a UPP and a UInt32
        # the true types: an out pointer and a region are guest addresses, a Boolean is a byte, the callback a native thunk
        self.assertIn("static uint8_t classic_late_IsThemeInColor(int16_t a0, uint8_t a1)", text)
        self.assertIn("return (uint32_t)IsThemeInColor((int16_t)args[0], (uint8_t)args[1]);", text)
        self.assertIn("return (uint32_t)GetThemeMenuBarHeight(cg_ptr(e, args[0]));", text)
        self.assertIn("return (uint32_t)DrawThemeFocusRegion(cg_ptr(e, args[0]), (uint8_t)args[1]);", text)
        self.assertIn("cb_bind_MenuItemDrawingUPP(e, args[6]), (uint32_t)args[7]);", text)
        self.assertIn("classic_cb_invoke(s, 0x000036C0u", text)  # MenuItemDrawingUPP: (const Rect *, SInt16, Boolean, SInt32), a Pascal procedure
        self.assertIn("(void)args;", text.split("classic_appimp_RegisterAppearanceClient(")[1].split("}")[0])
        # the ppc check compares each wrapper with Darling's prototype by the declaration's own spellings (the pointers are void * above)
        chk = self.read("chk.c", out)
        self.assertIn('_Static_assert(__builtin_types_compatible_p(__typeof__(GetThemeMenuBarHeight), OSStatus(SInt16 *)), "GetThemeMenuBarHeight differs '
                      'from its HIToolbox prototype");', chk)
        self.assertIn('_Static_assert(__builtin_types_compatible_p(MenuItemDrawingUPP, void (*)(const Rect *, SInt16, Boolean, SInt32)), '
                      '"MenuItemDrawingUPP differs from its HIToolbox typedef");', chk)
        self.assertIn("__typeof__(DrawThemeMenuItem), OSStatus(const Rect *, const Rect *, SInt16, SInt16, ThemeMenuState, ThemeMenuItemType, "
                      "MenuItemDrawingUPP, UInt32))", chk)
        cc = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        if cc:  # the header compiles warning-free (the callback pools hold function pointers as data pointers, as the glue's do)
            src = os.path.join(out, "use.c")
            write(src, '#include "classic_appearance_imports.h"\nint main(void) { return CLASSIC_APPEARANCE_IMPORT_COUNT != 30; }\n')
            r = subprocess.run([cc, "-std=c11", "-Wall", "-Wextra", "-Wconversion", "-Wno-sign-conversion", "-Werror", "-I", out,
                                "-I", os.path.join(HERE, "..", "..", "src", "frameworks", "Carbon", "Classic"), "-c", src, "-o", src + ".o"],
                               capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)

    def test_the_imports_do_not_reach_the_cfm68k_marshal_header(self):
        """The 30 are rows of classic_appearance_imports.h only: the PPC-hosted bridge's table is byte-identical with and without them."""
        rc, err, out = self.imports()
        self.assertEqual(rc, 0, err)
        plain = self.read("classic_cfm68k_marshal.h")
        self.assertEqual(self.read("classic_cfm68k_marshal.h", out), plain)
        self.assertNotIn("DrawThemeFocusRect", plain)
        self.assertNotIn("classic_appearance_imports.h", [f for f in os.listdir(self.out)])  # nor is the header written without the file

    def test_an_import_declaration_is_checked(self):
        fn = lambda **kw: {"function": dict({"name": "Frob", "return": "OSStatus", "args": [{"name": "a", "type": "SInt16"}]}, **kw),
                           "library": "AppearanceLib"}
        for why, entry, msg in (
                ("no library", {"function": fn()["function"]}, "no library: key"),
                ("variadic", fn(args=[{"type": "..."}]), "variadic import declaration is not supported"),
                ("unknown type", fn(args=[{"name": "a", "type": "NoSuchType"}]), "NoSuchType"),
                ("record by value", fn(args=[{"name": "a", "type": "Rect"}]), "not supported")):
            rc, err, _ = self.imports([entry], why.replace(" ", "-"))
            self.assertIn(msg, str(rc) + err, why)
            self.assertNotEqual(rc, 0, why)
        body = fn()["function"]
        for why, entry, msg in (
                ("misspelled kind", {"fucntion": body, "library": "AppearanceLib"}, "names no kind"),
                ("guess comment", {"function": dict(body, comment="made up"), "library": "AppearanceLib"}, "would be dropped"),
                ("no frame", {"function": body, "library": "AppearanceLib", "only-for": "Executor"}, "Frob: no frame: declared only for Executor")):
            rc, err, _ = self.imports([entry], why.replace(" ", "-"))
            self.assertIn(msg, str(rc) + err, why)
            self.assertNotEqual(rc, 0, why)
        rc, err, out = self.imports([fn()], "ok")
        self.assertEqual(rc, 0, err)
        self.assertIn("static int32_t classic_late_Frob(int16_t a0)", self.read("classic_appearance_imports.h", out))
        rc, _, err = run(DEFS, os.path.join(self.tmp, "imp-noglue"), "--defs", self.APPEARANCE)
        self.assertIn("give --glue", str(rc) + err)

    NAV_FOO = {"library": "NavigationLib", "function": {
        "name": "NavFoo", "return": "OSErr", "callconv": "C", "native": "classic_nav.h",
        "args": [{"name": "loc", "type": "const void *"}, {"name": "event", "type": "NavEventUPP"},
                 {"name": "opts", "type": "NavDialogOptions *"},
                 {"name": "mode", "type": "SInt16"}, {"name": "type", "type": "OSType"}]}}
    NAV_H = ("#include <stdint.h>\n#include \"classic_glue.h\"\n"
             "int16_t classic_nav_NavFoo(const struct classic_glue_env *e, uint32_t loc, uint32_t event, uint32_t opts, int16_t mode, int32_t type);\n")
    CLASSIC = os.path.join(HERE, "..", "..", "src", "frameworks", "Carbon", "Classic")

    def nav(self, entries, name="x", appearance=True, header="classic_nav.h", extra=()):
        """Runs the generator with the third --defs, navigation-<name>.yaml (the header prefix is the file name up to the dash)."""
        out = os.path.join(self.tmp, "nav-" + name)
        os.makedirs(out, exist_ok=True)
        path = os.path.join(out, "navigation-%s.yaml" % name)
        write(path, json.dumps(entries))
        defs = ["--defs", self.APPEARANCE] if appearance else []
        rc, _, err = run(DEFS, os.path.join(out, "gen"), *defs, "--defs", path, "--glue", os.path.join(out, "g.c"), "--late-bind",
                         "--check", os.path.join(out, "chk.c"), "--check-header", header, *extra)
        return rc, err, os.path.join(out, "gen"), out

    def syntax(self, src, include):
        cc = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        if not cc:
            self.skipTest("no host C compiler")
        return subprocess.run([cc, "-std=c11", "-Wall", "-Wextra", "-Wconversion", "-Wno-sign-conversion", "-Werror", "-fsyntax-only",
                               "-I", include, "-I", self.CLASSIC, src], capture_output=True, text=True)

    def test_a_native_c_import_has_its_own_header_and_a_callee_pops_figure(self):
        rc, err, gen_out, out = self.nav([self.NAV_FOO])
        self.assertEqual(rc, 0, err)
        text = self.read("classic_navigation_imports.h", gen_out)
        # C: the callee pops every slot: 4 + 4 + 4 + a 2-byte SInt16 in a 4-byte slot + 4
        rows = re.findall(r'^\t\{"NavigationLib", "NavFoo", 0x([0-9A-F]{8})U, (\d+), classic_appimp_NavFoo\},$', text, re.M)
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0][1], "20")
        self.assertEqual(int(rows[0][0], 16) & 1, 1)  # procInfo kCStackBased
        self.assertIn("enum { CLASSIC_NAVIGATION_IMPORT_COUNT = 1 };", text)
        self.assertIn("struct classic_navigation_import {", text)
        self.assertIn('#include "classic_nav.h"', text)
        # the native routine is called with the environment, a guest address for the procedure pointer, no thunk, no Darling function
        self.assertIn("return (uint32_t)classic_nav_NavFoo(e, args[0], args[1], args[2], (int16_t)args[3], (int32_t)args[4]);", text)
        self.assertNotIn("cg_ptr", text.split("classic_appimp_NavFoo")[1].split("}")[0])  # a guest address, not a Darling-typed pointer
        self.assertNotIn("classic_late_NavFoo", text)
        self.assertNotIn("cb_bind_NavEventUPP", text)
        # the other import header is the one it was without the navigation file, and holds no navigation row
        app = self.read("classic_appearance_imports.h", gen_out)
        self.assertNotIn("NavFoo", app)
        self.assertIn("CLASSIC_APPEARANCE_IMPORT_COUNT = 30", app)
        self.assertEqual(len(re.findall(r'^\t\{"AppearanceLib", "\w+", 0x[0-9A-F]{8}U, 0, ', app, re.M)), 30)
        self.assertNotIn("Appearance", text)
        # the PPC-hosted bridge's table has none of it
        self.assertEqual(self.read("classic_cfm68k_marshal.h", gen_out), self.read("classic_cfm68k_marshal.h"))
        nav_h = os.path.join(out, "inc")
        os.makedirs(nav_h, exist_ok=True)
        write(os.path.join(nav_h, "classic_nav.h"), self.NAV_H)
        write(os.path.join(out, "use.c"), '#include "classic_navigation_imports.h"\nint main(void) { return CLASSIC_NAVIGATION_IMPORT_COUNT != 1; }\n')
        r = self.syntax(os.path.join(out, "use.c"), gen_out)
        self.assertNotEqual(r.returncode, 0)  # without classic_nav.h on the include path the header does not compile
        r = subprocess.run([shutil.which("cc") or "cc", "-std=c11", "-Wall", "-Wextra", "-Wconversion", "-Wno-sign-conversion", "-Werror", "-fsyntax-only",
                            "-I", gen_out, "-I", nav_h, "-I", self.CLASSIC, os.path.join(out, "use.c")], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)

    def test_the_ppc_check_of_a_native_import_compares_its_prototype(self):
        rc, err, gen_out, out = self.nav([self.NAV_FOO], "chk", appearance=False)
        self.assertEqual(rc, 0, err)
        with open(os.path.join(out, "chk.c")) as f:
            chk = f.read()
        self.assertIn("#include <classic_nav.h>", chk)
        self.assertIn('__builtin_types_compatible_p(__typeof__(classic_nav_NavFoo), int16_t(const struct classic_glue_env *, uint32_t, uint32_t, uint32_t, '
                      'int16_t, int32_t))', chk)
        inc = os.path.join(out, "inc")
        os.makedirs(inc, exist_ok=True)
        for why, header, ok in (("the header as the check expects it", self.NAV_H, True),
                                ("a name that is not in the header", self.NAV_H.replace("classic_nav_NavFoo", "classic_nav_NavBar"), False),
                                ("a type that differs", self.NAV_H.replace("int16_t mode", "int32_t mode"), False),
                                ("a procedure pointer that is not a guest address", self.NAV_H.replace("uint32_t event", "void *event"), False),
                                ("a record pointer that is not a guest address", self.NAV_H.replace("uint32_t opts", "void *opts"), False)):
            write(os.path.join(inc, "classic_nav.h"), header)
            r = self.syntax(os.path.join(out, "chk.c"), inc)
            self.assertEqual(r.returncode == 0, ok, "%s: %s" % (why, r.stderr))

    def test_an_empty_navigation_file_gives_a_header_with_no_rows(self):
        rc, err, gen_out, out = self.nav([], "empty")
        self.assertEqual(rc, 0, err)
        text = self.read("classic_navigation_imports.h", gen_out)
        self.assertIn("enum { CLASSIC_NAVIGATION_IMPORT_COUNT = 0 };", text)
        self.assertNotIn("classic_navigation_imports[]", text)
        write(os.path.join(out, "use.c"), '#include "classic_navigation_imports.h"\nint main(void) { return CLASSIC_NAVIGATION_IMPORT_COUNT; }\n')
        r = self.syntax(os.path.join(out, "use.c"), gen_out)
        self.assertEqual(r.returncode, 0, r.stderr)

    def test_a_native_c_import_is_checked(self):
        body = self.NAV_FOO["function"]
        mk = lambda **kw: dict(self.NAV_FOO, function=dict(body, **kw))
        for why, entry, msg in (
                ("variadic", mk(args=[{"type": "..."}]), "variadic import declaration is not supported"),
                ("a double argument", mk(args=[{"name": "d", "type": "double"}]), "at most 4-byte arguments"),
                ("a path as the header", mk(native="../classic_nav.h"), "is not a header file name"),
                ("a record result", mk(**{"return": "Rect"}), "")):
            rc, err, _, _ = self.nav([entry], why.replace(" ", "-"))
            self.assertNotEqual(rc, 0, why)
            self.assertIn(msg, str(rc) + err, why)

    def test_two_import_files_cannot_share_a_header_prefix(self):
        out = os.path.join(self.tmp, "nav-dup")
        os.makedirs(out, exist_ok=True)
        a, b = os.path.join(out, "navigation-10.yaml"), os.path.join(out, "navigation-11.yaml")
        write(a, "[]")
        write(b, "[]")
        rc, _, err = run(DEFS, os.path.join(out, "gen"), "--defs", a, "--defs", b, "--glue", os.path.join(out, "g.c"))
        self.assertIn("the same header prefix", str(rc) + err)
        rc, _, err = run(DEFS, os.path.join(out, "gen2"), "--defs", os.path.join(out, "navigation-none.yaml"), "--glue", os.path.join(out, "g.c"))
        self.assertIn("import declaration file not found", str(rc) + err)

    def test_glue_event_manager_register_conventions(self):
        # IM Toolbox Essentials 2-93, 2-97, 2-98, 2-105: FlushEvents D0 = mask (low) and stop mask (high); GetOSEvent and
        # OSEventAvail D0 = mask, A0 = record, D0 out = 0 for an event and -1 for a null event; PostEvent A0 = code, D0 = message
        rc, text, err = self.glue("FlushEvents\tdarling\nGetOSEvent\tdarling\nOSEventAvail\tdarling\nPostEvent\tdarling\t\tregs=A0,D0\n")
        self.assertEqual(rc, 0, err)
        fn = lambda n: text[text.index("static void cg_%s(" % n):].split("\n}\n")[0]
        f = fn("FlushEvents")
        self.assertIn("int16_t arg0 = (int16_t)(cg_d(r, 0) & 0xFFFFu);", f)
        self.assertIn("int16_t arg1 = (int16_t)(cg_d(r, 0) >> 16);", f)
        self.assertIn("cg_set_d(r, 0, 0);", f)  # executor_extras ClearD0: nothing is left that stopped the search
        for n in ("GetOSEvent", "OSEventAvail"):
            g = fn(n)
            self.assertIn("int16_t arg0 = (int16_t)cg_d(r, 0);", g)
            self.assertIn("void *arg1 = cg_ptr(e, cg_a(r, 0));", g)
            self.assertIn("cg_set_d(r, 0, res ? 0 : 0xFFFFFFFFu);", g)
            self.assertNotIn("cg_set_a(", g)  # A0 still holds the record on exit
        p = fn("PostEvent")
        self.assertIn("int16_t arg0 = (int16_t)cg_a(r, 0);", p)
        self.assertIn("int32_t arg1 = (int32_t)cg_d(r, 0);", p)
        self.assertIn("cg_set_d(r, 0, (uint32_t)res);", p)

    def test_glue_regs_hint_is_only_for_opaque_traps(self):
        for text, msg in (("PostEvent\tdarling\n", "no signature, not supported"),
                          ("PostEvent\tdarling\t\tregs=A0\n", "regs= must name one register"),
                          ("PostEvent\tdarling\t\tregs=A0,D8\n", "regs= must name one register"),
                          ("PostEvent\tdarling\t\tregs=A0,D0,D1\n", "regs= must name one register"),
                          ("NewHandle\tdarling\t\tregs=D0\n", "regs= is for a trap whose registers Multiversal does not give")):
            rc, _, err = self.glue(text)
            self.assertIn(msg, str(rc) + err, text)

    def test_glue_pascal_procedure_without_arguments_reads_no_frame(self):
        rc, text, err = self.glue("SystemTask\tdarling\nButton\tdarling\n")  # a procedure with no arguments, a function with none
        self.assertEqual(rc, 0, err)
        fn = lambda n: text[text.index("static void cg_%s(" % n):].split("\n}\n")[0]
        self.assertNotIn("cg_stack", fn("SystemTask"))  # no stack pointer, which nothing would use
        self.assertIn("cg_rts(e, r, 0);", fn("SystemTask"))
        self.assertIn("uint8_t *sp = cg_stack(e, r);", fn("Button"))  # the result slot is above the return address

    def test_glue_refuses_what_it_cannot_serve(self):
        PB = "PBWriteSync\tdarling\t\t"
        for text, msg in (("ModalDialog\tdarling\n", "argument fp is a procedure pointer (ModalFilterUPP): name it in procs="),
                          (PB[:-1] + "\n", "ParamBlockRec, which has data pointers: name the ones to translate in ptrs="),
                          (PB + "ptrs=ioRefNum\n", "ptrs= names ioRefNum, which no pointer argument's record has"),
                          (PB + "ptrs=ioNamePtr,nope\n", "names nope"),
                          (PB + "ptrs=\n", "ptrs= names no field"),
                          ("NewHandle\tdarling\t\tptrs=ioNamePtr\n", "which no pointer argument's record has"),
                          ("PBWriteSync\ttodo\t\tptrs=ioNamePtr\n", "hints only go with the darling status"),
                          (PB + "colour=red\n", "unknown hint 'colour'"),
                          (PB + "ptrs=ioNamePtr ptrs=ioBuffer\n", "hint 'ptrs' is given twice"),
                          (PB + "pb=ioParam\n", "unknown hint 'pb'"),
                          ("BlockMoveData\tdarling\t\tfn=Block-Move\n", "fn='Block-Move' is not a C identifier"),
                          ("FrameRect\tdarling\n", "")):
            rc, _, err = self.glue(text)
            if msg:
                self.assertIn(msg, str(rc) + err, text)
            else:
                self.assertEqual(rc, 0, err)

    def test_glue_refuses_a_record_result(self):
        fn = {"function": {"name": "WhereIs", "trap": 0xA9F9, "return": "Point", "args": []}}
        m = os.path.join(self.tmp, "rec-result.tsv")
        write(m, "WhereIs\tdarling\n")
        pt = {"struct": {"name": "Point", "members": [{"name": "v", "type": "int16_t"}, {"name": "h", "type": "int16_t"}], "size": 4}}
        (rc, _, err), _ = self.synth([fn, pt], "--mapping", m, "--glue", os.path.join(self.tmp, "rec-result.c"))
        self.assertIn("a record result is returned through a hidden pointer", str(rc) + err)

    def test_retrec_calls_the_function_that_returns_a_four_byte_record_the_way_the_abi_does(self):
        """retrec=4: Multiversal gives the result of SndSoundManagerVersion (NumVersion) as an integer, but Darling's function returns a record of
        4 bytes, which the compiler returns for that type (through a hidden pointer on PowerPC): the glue calls it with a record type of the same
        size and copies its bytes to the result slot."""
        rc, text, err = self.glue("SndSoundManagerVersion\tdarling\t\tretrec=4\n")
        self.assertEqual(rc, 0, err)
        self.assertIn("struct classic_rec4 { uint8_t b[4]; };", text)
        self.assertIn("extern struct classic_rec4 SndSoundManagerVersion(void);", text)
        body = text[text.index("static void cg_SndSoundManagerVersion("):].split("\n}\n")[0]
        self.assertIn("struct classic_rec4 res = SndSoundManagerVersion();", body)
        self.assertIn("classic_put32(sp + 4, classic_get32((const uint8_t *)&res));", body)

    def test_retrec_is_checked(self):
        rc, _, err = self.glue("SndSoundManagerVersion\tdarling\t\tretrec=8\n")
        self.assertIn("retrec=4 is for the Pascal function whose result is 4 bytes", str(rc) + err)
        rc, _, err = self.glue("SndDisposeChannel\tdarling\t\tptrs=none retrec=4\n")
        self.assertIn("retrec=4 is for the Pascal function whose result is 4 bytes", str(rc) + err)

    def test_glue_translates_only_the_named_fields(self):
        m = os.path.join(self.tmp, "ptrs.tsv")
        write(m, "PBHCreateSync\tdarling\t\tptrs=ioNamePtr\nPBHOpenSync\tdarling\t\tptrs=ioNamePtr,ioBuffer\nBlockMoveData\tdarling\t\tfn=BlockMove\n")
        g = os.path.join(self.tmp, "ptrs.c")
        rc, _, err = run(DEFS, os.path.join(self.tmp, "ptrs-out"), "--mapping", m, "--glue", g)
        self.assertEqual(rc, 0, err)
        with open(g) as f:
            glue = f.read()
        self.assertIn("{18}", glue)             # PBHCreateSync: ioNamePtr only
        self.assertIn("{18, 32}", glue)         # PBHOpenSync: ioNamePtr and ioBuffer, not qLink, ioCmdAddr or ioMisc
        for off in ("0, 8", "28"):
            self.assertNotIn(off + ",", glue.replace("{18, 32}", ""))
        self.assertIn("BlockMove(arg0, arg1, arg2);", glue[glue.index("cg_BlockMoveData"):])  # fn= calls the other function
        self.assertEqual(glue.count("extern void BlockMove("), 1)

    def test_sign_hint_drops_only_the_signedness_assertions_of_the_check(self):
        """sign=ok: a Darling function that spells a 2-byte integer or the result with the other signedness keeps the glue's bits; the check
        then asserts the sizes and kinds but not the signedness (and does not pass -1, which a UInt16 parameter would turn into 65535)."""
        def check(mapping):
            m = os.path.join(self.tmp, "sign-map.tsv")
            write(m, mapping)
            g, k = os.path.join(self.tmp, "sign-glue.c"), os.path.join(self.tmp, "sign-check.c")
            rc, _, err = run(DEFS, os.path.join(self.tmp, "sign-out"), "--mapping", m, "--glue", g, "--check", k)
            return rc, err, (self.read("sign-check.c", self.tmp) if os.path.exists(k) else "")
        rc, err, plain = check("DeleteMenuItem\tdarling\nMenuKey\tdarling\n")
        self.assertEqual(rc, 0, err)
        self.assertIn("signedness of the result", plain)
        self.assertIn("(int16_t)-1", plain)
        rc, err, relaxed = check("DeleteMenuItem\tdarling\t\tsign=ok\nMenuKey\tdarling\t\tsign=ok\n")
        self.assertEqual(rc, 0, err)
        self.assertNotIn("signedness", relaxed)
        self.assertNotIn("(int16_t)-1", relaxed)
        self.assertIn("kind of the result", relaxed)  # the rest of the check stays
        self.assertIn("size of the result", relaxed)
        rc, _, _ = check("MenuKey\tdarling\t\tsign=never\n")
        self.assertIn("sign=never", str(rc))

    def test_status_hint_takes_the_low_half_of_a_32_bit_status(self):
        """status=ok: a Darling function returning Carbon's 32-bit OSStatus serves a trap whose result is the 16-bit OSErr: the glue calls it as
        returning a 32-bit value and stores the low 16 bits in the result slot; it is refused for a result of another size."""
        rc, text, err = self.glue("SetDialogDefaultItem\tdarling\t\tptrs=none status=ok\n")
        self.assertEqual(rc, 0, err)
        body = text[text.index("static void cg_SetDialogDefaultItem("):].split("\n}\n")[0]
        self.assertIn("int32_t res = SetDialogDefaultItem(", body)
        self.assertIn("classic_put16(", body)
        rc, _, err = self.glue("NewHandle\tdarling\t\tstatus=ok\n")
        self.assertIn("status=ok is for a function whose result is a 2-byte OSErr", str(rc) + err)

    def test_handlers_an_application_keeps_have_a_larger_pool_of_thunks(self):
        """The Apple event and Drag Manager handlers an application installs stay registered, so their thunk pools hold more routines than
        the pools of the procedures a call only uses while it runs."""
        rc, text, err = self.glue("AEInstallEventHandler\tdarling\t\tprocs=hdlr\nModalDialog\tdarling\t\tprocs=fp\n")
        self.assertEqual(rc, 0, err)
        self.assertIn("static struct classic_cb_slot cbs_AEEventHandlerUPP[256];", text)
        self.assertIn("static struct classic_cb_slot cbs_ModalFilterUPP[8];", text)

    def test_ptrs_none_passes_a_record_whose_contents_the_callee_never_reads(self):
        rc, text, err = self.glue("SetZone\tdarling\t\tptrs=none fn=classic_SetZone\n")
        self.assertEqual(rc, 0, err)
        body = text[text.index("static void cg_SetZone("):].split("\n}\n")[0]
        self.assertIn("classic_SetZone(arg0);", body)
        self.assertNotIn("cg_pb_in", body)
        rc, _, err = self.glue("SetZone\tdarling\n")
        self.assertIn("Zone, which has data pointers: name the ones to translate in ptrs=", str(rc) + err)
        # with two arguments that point at records with data pointers, none would hide which one is meant
        rc, _, err = self.glue("SendBehind\tdarling\t\tptrs=none\n")
        self.assertIn("SendBehind: ptrs=none is ambiguous, 2 arguments point at records with data pointers (GrafPort, GrafPort)", str(rc) + err)
        # none named once for each of them says the callee reads through neither
        rc, text, err = self.glue("SendBehind\tdarling\t\tptrs=none,none\n")
        self.assertEqual(rc, 0, err)
        body = text[text.index("static void cg_SendBehind("):].split("\n}\n")[0]
        self.assertNotIn("cg_pb_in", body)

    def test_procs_hint_gives_a_procedure_pointer_argument_a_native_thunk(self):
        """procs=: an argument that is a procedure pointer (a UPP) is bound to a native thunk that calls the 68k routine back; the thunk's
        signature and its Mixed Mode procInfo come from the funptr the argument's type names."""
        rc, text, err = self.glue("ModalDialog\tdarling\t\tprocs=fp\nTrackControl\tdarling\t\tprocs=a ptrs=none\n"
                                  "DeviceLoop\tdarling\t\tprocs=arg1\n")
        self.assertEqual(rc, 0, err)
        body = text[text.index("static void cg_ModalDialog("):].split("\n}\n")[0]
        self.assertIn("void *arg0 = cb_bind_ModalFilterUPP(e, classic_get32(sp + 8));", body)  # the procedure pointer is the first, so the last stack slot
        self.assertIn("ModalDialog(arg0, arg1);", body)
        thunk = text[text.index("static uint8_t cbr_ModalFilterUPP("):].split("\n}\n")[0]
        # Boolean result (size code 1), three long parameters (3 at phases 6, 8 and 10): Pascal convention, 0xFD0
        self.assertIn("classic_cb_invoke(s, 0x00000FD0u, args, bufs, 2)", thunk)
        # the dialog is passed as the address it has; the event record and the item number as copies the 68k routine can reach
        self.assertIn("(struct classic_cb_buf){1, a1, 16, 0}", thunk)
        self.assertIn("(struct classic_cb_buf){2, a2, 2, 0}", thunk)
        self.assertNotIn("a0, ", thunk[thunk.index("bufs[0]"):])
        self.assertIn("classic_cb_invoke(s, 0x000002C0u, args, NULL, 0)", text)  # ControlActionUPP: two parameters, long then word, no result
        self.assertEqual(text.count("static void cbt_ControlActionUPP_"), 256)  # a pool of thunks per type
        device_loop = text[text.index("static void cg_DeviceLoop("):].split("\n}\n")[0]
        self.assertIn("void *arg1 = cb_bind_DeviceLoopDrawingUPP(e, classic_get32(sp + 12));", device_loop)
        self.assertIn("DeviceLoop(arg0, arg1, arg2, arg3);", device_loop)
        self.assertIn("classic_cb_invoke(s, 0x00003E80u, args, NULL, 0)", text)

    def test_procif_hint_binds_the_argument_only_when_the_type_argument_says_so(self):
        """procif=<arg>:<type argument>:<UPP>: SetDialogItem's item is a procedure for a userItem and a handle for the other types."""
        rc, text, err = self.glue("SetDialogItem\tdarling\t\tptrs=none procif=item:itype:UserItemUPP\n")
        self.assertEqual(rc, 0, err)
        body = text[text.index("static void cg_SetDialogItem("):].split("\n}\n")[0]
        self.assertIn("(arg2 & 0x7F) == 0 ? cb_bind_UserItemUPP(e, ", body)  # userItem is item type 0, with or without the disable bit
        self.assertIn(" : cg_ptr(e, ", body)  # any other type: the handle as it is
        self.assertIn("classic_cb_invoke(s, 0x000002C0u, args, NULL, 0)", text)  # UserItemUPP: DialogPtr and INTEGER, no result
        for spec, msg in (("item", "procif=item is not <argument>:<type argument>:<procedure pointer type>"),
                          ("item:itype:Handle", "is not <argument>:<type argument>:<procedure pointer type>"),
                          ("item:later:UserItemUPP", "needs the earlier integer argument later"),
                          ("itemno:itype:UserItemUPP", "procif= names itemno, which is not a pointer argument")):
            rc, _, err = self.glue("SetDialogItem\tdarling\t\tptrs=none procif=%s\n" % spec)
            self.assertIn(msg, str(rc) + err, spec)

    def test_procraw_hint_also_gives_the_68k_value(self):
        """procraw=<arg>: a function of the classic layer gets the 68k value of a procif argument besides the thunk."""
        rc, text, err = self.glue("SetDialogItem\tdarling\t\tfn=classic_SetDialogItem ptrs=none procif=item:itype:UserItemUPP procraw=item\n")
        self.assertEqual(rc, 0, err)
        body = text[text.index("static void cg_SetDialogItem("):].split("\n}\n")[0]
        self.assertIn("classic_SetDialogItem(arg0, arg1, arg2, arg3, arg4, classic_get32(sp + 8));", body)
        for hints in ("fn=classic_SetDialogItem procraw=item", "procif=item:itype:UserItemUPP procraw=item"):
            rc, _, err = self.glue("SetDialogItem\tdarling\t\tptrs=none %s\n" % hints)
            self.assertIn("procraw= names a procif= argument", str(rc) + err, hints)

    def test_procout_hint_gives_back_the_68k_routine_of_a_user_item(self):
        """procout=<arg>:<type argument>:<UPP>: GetDialogItem stores the thunk SetDialogItem got for a userItem; the 68k side gets the routine."""
        rc, text, err = self.glue("GetDialogItem\tdarling\t\tptrs=none procout=item:itype:UserItemUPP\nSetDialogItem\tdarling\t\tptrs=none procif=item:itype:UserItemUPP\n")
        self.assertEqual(rc, 0, err)
        body = text[text.index("static void cg_GetDialogItem("):].split("\n}\n")[0]
        self.assertIn("& 0x7F) == 0)", body)  # userItem is item type 0, with or without the disable bit
        self.assertIn("cb_unbind_UserItemUPP(e, ", body)
        # itype is read through arg2, the host pointer the glue already made of it: cg_ptr takes a guest address, not that pointer
        self.assertIn("void *arg2 = cg_ptr(e, classic_get32(sp + 12));", body)
        self.assertIn("if (arg3 && arg2 && (classic_get16(arg2) & 0x7F) == 0)", body)
        self.assertNotRegex(body, r"cg_ptr\(e, arg\d+\)")
        self.assertIn("classic_cb_unbind(cbs_UserItemUPP, cbp_UserItemUPP, ", text)
        for spec, msg in (("item", "procout=item is not <argument>:<type argument>:<procedure pointer type>"),
                          ("item:itemno:UserItemUPP", "needs the earlier pointer argument itemno"),
                          ("item:later:UserItemUPP", "needs the earlier pointer argument later"),
                          ("itemno:itype:UserItemUPP", "procout= names itemno, which is not a pointer argument")):
            rc, _, err = self.glue("GetDialogItem\tdarling\t\tptrs=none procout=%s\n" % spec)
            self.assertIn(msg, str(rc) + err, spec)

    def test_procret_hint_turns_a_returned_thunk_back_into_the_68k_routine(self):
        """procret=ok: GetControlAction returns what SetControlAction was given, which is a thunk; the 68k side gets the routine."""
        rc, text, err = self.glue("GetControlAction\tdarling\t\tptrs=none procret=ok\nSetControlAction\tdarling\t\tprocs=a ptrs=none\n")
        self.assertEqual(rc, 0, err)
        body = text[text.index("static void cg_GetControlAction("):].split("\n}\n")[0]
        self.assertIn("classic_put32(sp + 8, cb_unbind_ControlActionUPP(e, res));", body)
        self.assertIn("classic_cb_unbind(cbs_ControlActionUPP, cbp_ControlActionUPP, 256, e, thunk)", text)
        rc, _, err = self.glue("NewHandle\tdarling\t\tprocret=ok fn=classic_NewHandle\n")
        self.assertIn("procret=ok needs a result that is a procedure pointer", str(rc) + err)

    def test_procref_hint_turns_a_stored_thunk_back_into_the_68k_routine(self):
        """procref=<arg>: AEGetEventHandler stores the thunk AEInstallEventHandler bound; the 68k side gets the routine."""
        rc, text, err = self.glue("AEGetEventHandler\tdarling\t\tprocref=hdlr\nAEInstallEventHandler\tdarling\t\tprocs=hdlr\n")
        self.assertEqual(rc, 0, err)
        body = text[text.index("static void cg_AEGetEventHandler("):].split("\n}\n")[0]
        self.assertIn("if (arg2 && res == 0)", body)
        self.assertIn("classic_put32(arg2, cb_unbind_AEEventHandlerUPP(e, ", body)
        rc, _, err = self.glue("AEGetEventHandler\tdarling\t\tprocref=refcon\n")
        self.assertIn("procref=refcon is not a pointer to a procedure pointer", str(rc) + err)

    def test_a_bare_procptr_reaches_a_classic_function_as_an_integer(self):
        rc, text, err = self.glue("DragGrayRgn\tdarling\t\tfn=classic_DragGrayRgn procs=proc\n")
        self.assertEqual(rc, 0, err)
        self.assertRegex(text, r"extern int32_t classic_DragGrayRgn\(.*, uint32_t\);")
        rc, _, err = self.glue("DragGrayRgn\tdarling\t\tfn=classic_DragGrayRgn\n")
        self.assertIn("argument proc is a procedure pointer (ProcPtr): name it in procs=", str(rc) + err)
        rc, _, err = self.glue("DragGrayRgn\tdarling\t\tprocs=proc\n")
        self.assertIn("only a function of the classic layer can be given the 68k routine", str(rc) + err)

    def test_procs_hint_is_required_and_checked(self):
        rc, _, err = self.glue("ModalDialog\tdarling\n")
        self.assertIn("ModalDialog: argument fp is a procedure pointer (ModalFilterUPP): name it in procs=", str(rc) + err)
        rc, _, err = self.glue("ModalDialog\tdarling\t\tprocs=fp,item\n")
        self.assertIn("procs= names item, which is not a procedure pointer", str(rc) + err)
        rc, _, err = self.glue("ModalDialog\tdarling\t\tprocs=fp,nothing\n")
        self.assertIn("procs= names nothing, which is not an argument", str(rc) + err)

    def test_selector_rows_hold_only_the_bits_the_dispatcher_looks_at(self):
        """_SoundDispatch looks at the low 24 bits of D0 (selector-location D0<0xFFFFFF>); the selectors of Multiversal's definitions carry the
        number of parameter words above them (0x04200008 for SndPlayDoubleBuffer, which a program may also write 0x00200008). The glue's row
        holds the selector masked as the dispatcher compares it, so both spellings find the routine."""
        rc, text, err = self.glue("SndPlayDoubleBuffer\tdarling\t\tptrs=none procrec=paramp:dbhDoubleBack\nSndChannelStatus\tdarling\t\tptrs=none\n")
        self.assertEqual(rc, 0, err)
        self.assertIn('{"SndPlayDoubleBuffer", 0xA800, 0x0BFF, cg_SndPlayDoubleBuffer, 0, 3, 0, 0xFFFFFFU, 0x200008U, 0, 0},', text)
        self.assertIn('{"SndChannelStatus", 0xA800, 0x0BFF, cg_SndChannelStatus, 0, 3, 0, 0xFFFFFFU, 0x100008U, 0, 0},', text)

    def test_procrec_hint_gives_a_procedure_pointer_member_of_a_record_a_native_thunk(self):
        """procrec=: the argument points at a record with a procedure pointer member (the double-back routine of a SndDoubleBufferHeader): for
        the call the member holds a native thunk that calls the 68k routine, and afterwards it has the 68k routine again."""
        rc, text, err = self.glue("SndPlayDoubleBuffer\tdarling\t\tptrs=none procrec=paramp:dbhDoubleBack\n")
        self.assertEqual(rc, 0, err)
        body = text[text.index("static void cg_SndPlayDoubleBuffer("):].split("\n}\n")[0]
        self.assertIn("arg1_proc = classic_get32((uint8_t *)arg1 + 20);", body)  # after four shorts, a Fixed and two buffer pointers
        self.assertIn("classic_put32((uint8_t *)arg1 + 20, cg_guest(e, cb_bind_SndDoubleBackUPP(e, arg1_proc)));", body)
        self.assertIn("SndPlayDoubleBuffer(arg0, arg1);", body)
        self.assertLess(body.index("SndPlayDoubleBuffer(arg0, arg1);"), body.index("classic_put32((uint8_t *)arg1 + 20, arg1_proc);"))
        # a pointer to a record that is the head of a longer block (SndDoubleBuffer ends in Byte[1]) is passed as the address it has, not as a copy
        thunk = text[text.index("static void cbr_SndDoubleBackUPP("):].split("\n}\n")[0]
        self.assertIn("classic_cb_invoke(s, 0x000003C0u, args, NULL, 0)", thunk)

    def test_procrec_hint_is_checked(self):
        rc, _, err = self.glue("SndPlayDoubleBuffer\tdarling\t\tptrs=none procrec=nothing:dbhDoubleBack\n")
        self.assertIn("procrec= names nothing, which is not an argument", str(rc) + err)
        rc, _, err = self.glue("SndPlayDoubleBuffer\tdarling\t\tptrs=none procrec=paramp:dbhNumChannels\n")
        self.assertIn("is not a procedure pointer", str(rc) + err)
        rc, _, err = self.glue("SndPlayDoubleBuffer\tdarling\t\tptrs=none procrec=paramp:nothing\n")
        self.assertIn("has no member nothing", str(rc) + err)
        rc, _, err = self.glue("SndPlayDoubleBuffer\tdarling\t\tptrs=none procrec=chanp:dbhDoubleBack\n")
        self.assertIn("procrec=", str(rc) + err)

    def test_glue_reads_an_array_argument_as_the_pointer_to_the_callers_copy(self):
        """A Pascal argument of more than 4 bytes (StandardGetFile's SFTypeList, 16 bytes) is passed as the 4-byte pointer to the caller's copy (IM
        volume I, Using Assembly Language): the slot is a long, and the glue hands the callee the pointer, translated for the 68k's address space.
        Standard File's selectors are the word on top of the stack (Pack3), popped with the arguments; the Point is the integer of its memory
        image, and the three procedure pointers get thunks."""
        rc, text, err = self.glue("StandardGetFile\tdarling\t\tfn=classic_sf_StandardGetFile procs=filef\n"
                                  "SFGetFile\tdarling\t\tfn=classic_sf_SFGetFile procs=filef,dh\n"
                                  "StandardPutFile\tdarling\t\tfn=classic_sf_StandardPutFile\n")
        self.assertEqual(rc, 0, err)
        self.assertIn('{"StandardGetFile", 0xA9EA, 0x0BFF, cg_StandardGetFile, 1, 4, 2, 0xFFFFU, 0x6U, 0, 0},', text)
        self.assertIn('{"SFGetFile", 0xA9EA, 0x0BFF, cg_SFGetFile, 1, 4, 2, 0xFFFFU, 0x2U, 0, 0},', text)
        body = text[text.index("static void cg_StandardGetFile("):].split("\n}\n")[0]
        self.assertIn("void *arg0 = cb_bind_FileFilterUPP(e, classic_get32(sp + 16));", body)  # the selector (2) is on top of the four slots
        self.assertIn("int16_t arg1 = (int16_t)classic_get16(sp + 14);", body)
        self.assertIn("void *arg2 = cg_ptr(e, classic_get32(sp + 10));", body)  # the type list: a pointer, not 16 bytes of values
        self.assertIn("void *arg3 = cg_ptr(e, classic_get32(sp + 6));", body)
        self.assertIn("cg_rts(e, r, 16);", body)  # the 4 + 2 + 4 + 4 bytes of arguments and the selector word
        body = text[text.index("static void cg_SFGetFile("):].split("\n}\n")[0]
        self.assertIn("uint32_t arg0 = (uint32_t)classic_get32(sp + 28);", body)  # the Point
        self.assertIn("void *arg5 = cb_bind_DlgHookUPP(e, classic_get32(sp + 10));", body)
        self.assertIn("cg_rts(e, r, 28);", body)
        self.assertIn("static uint8_t cbr_FileFilterUPP(", text)  # Boolean FileFilterProc(CInfoPBPtr)
        self.assertIn("static int16_t cbr_DlgHookUPP(", text)  # INTEGER DlgHookProc(INTEGER item, DialogPtr)

    def test_fn24_makes_a_second_glue_function_and_table_for_24_bit_applications(self):
        """fn24=: the trap of an application with 24-bit addressing calls another function, through the glue's second table; the
        32-bit glue is the same as without the hint."""
        rc, text, err = self.glue("HLock\tdarling\t\tfn24=classic24_HLock\nGetResource\tdarling\t\tfn=classic_GetResource fn24=classic24_GetResource\n"
                                  "BitTst\tdarling\n")
        self.assertEqual(rc, 0, err)
        self.assertIn("static void cg_HLock(", text)
        self.assertIn("static void cg24_HLock(", text)
        self.assertIn("HLock(arg0);", text[text.index("static void cg_HLock("):].split("\n}\n")[0])
        self.assertIn("classic24_HLock(arg0);", text[text.index("static void cg24_HLock("):].split("\n}\n")[0])
        self.assertIn("classic24_GetResource(", text[text.index("static void cg24_GetResource("):].split("\n}\n")[0])
        self.assertIn("classic_GetResource(", text[text.index("static void cg_GetResource("):].split("\n}\n")[0])
        table24 = text[text.index("const struct classic_glue classic_glue_table24[] = {"):]
        self.assertIn('{"HLock", 0xA029, 0x0EFF, cg24_HLock, 1, 0, 0, 0x0U, 0x0U, 0, 0},', table24)
        self.assertIn('{"GetResource", 0xA9A0, 0x0BFF, cg24_GetResource, 1, 0, 0, 0x0U, 0x0U, 0, 0},', table24)
        self.assertNotIn("BitTst", table24)  # a trap with no fn24 is not in the second table
        self.assertIn("const size_t classic_glue_count24 = 2;", table24)
        self.assertIn('{"BitTst", 0xA85D, 0x0BFF, cg_BitTst, 0, 0, 0, 0x0U, 0x0U, 0, 0},', text)
        rc, text, err = self.glue("BitTst\tdarling\n")
        self.assertIn("const size_t classic_glue_count24 = 0;", text)  # none: an empty table
        rc, _, err = self.glue("HLock\tdarling\t\tfn24=Not-C\n")
        self.assertIn("fn24='Not-C' is not a C identifier", str(rc) + err)

    def test_two_traps_with_one_trap_word_are_an_error(self):
        rc, _, err = self.glue("NewHandle\tdarling\nNewPtr\tdarling\n")
        self.assertEqual(rc, 0, err)  # different slots
        fn = lambda n: {"function": {"name": n, "trap": 0xA9F9, "args": []}}
        m = os.path.join(self.tmp, "same-word.tsv")
        write(m, "One\tdarling\nTwo\tdarling\n")
        (rc, _, err), d = self.synth([fn("One"), fn("Two")], "--mapping", m, "--glue", os.path.join(self.tmp, "same.c"))
        self.assertIn("same trap word", str(rc) + err)

    def test_check_asserts_what_the_glue_assumes_of_darlings_headers(self):
        m = os.path.join(self.tmp, "ptrs.tsv")
        write(m, "PBHCreateSync\tdarling\t\tptrs=ioNamePtr\nPBHOpenSync\tdarling\t\tptrs=ioNamePtr,ioBuffer\nBlockMoveData\tdarling\t\tfn=BlockMove\n"
                 "SetItemIcon\tdarling\nGetResource\tdarling\nNewHandle\tdarling\n")
        g, c = os.path.join(self.tmp, "ptrs.c"), os.path.join(self.tmp, "ptrs-check.c")
        rc, _, err = run(DEFS, os.path.join(self.tmp, "ptrs-out"), "--mapping", m, "--glue", g, "--check", c,
                         "--check-header", "CarbonCore/Files.h")
        self.assertEqual(rc, 0, err)
        with open(c) as k:
            check = k.read()
        self.assertIn("#include <CarbonCore/Files.h>", check)
        self.assertIn('_Static_assert(__builtin_offsetof(HParamBlockRec, ioParam.ioBuffer) == 32,', check)
        self.assertIn('_Static_assert(__builtin_offsetof(HParamBlockRec, ioParam.ioNamePtr) == 18,', check)
        self.assertIn('_Static_assert(sizeof(HParamBlockRec) >= 122,', check)
        self.assertIn("(void)GetResource(0, (int16_t)-1);", check)               # the id is a 2-byte INTEGER: signed
        self.assertIn("(void)SetItemIcon(0, 0, (uint8_t)0xFF);", check)          # a Byte: unsigned
        self.assertNotIn("(void)GetResource((int", check)                        # a 4-byte argument has no signedness check
        self.assertIn("sizeof(NewHandle(arg0)) == sizeof(void *)", check)
        self.assertIn('"-Wsign-conversion"', check)
        self.assertIn("BlockMove(arg0, arg1, arg2);", check)                      # fn=: the check calls what the glue calls

    def test_nav_info_offsets_of_the_68k_record_are_the_ones_classic_nav_h_says(self):
        """The 68k side of NavFileOrFolderInfo (Multiversal, 2-byte packing) against the NAVINFO_GUEST_* constants of classic_nav.h; the Darling side is
        asserted by the ppc check (classic_nav_check.c)."""
        ty = layout.Types(gen.load(DEFS)[0])
        kind, body = ty.records["NavFileOrFolderInfo"]
        top = {m["name"]: off for m, _, _, off in ty.places(kind, body, False)}
        union = [m for m in body["members"] if m["name"] == "fileAndFolder"][0]["union"]
        folder = [m for m in union if m["name"] == "folderInfo"][0]["struct"]
        got = {m["name"]: top["fileAndFolder"] + off for m, _, _, off in ty.places("struct", {"members": folder}, False)}
        with open(os.path.join(self.CLASSIC, "classic_nav.h")) as f:
            consts = {k: int(v) for k, v in re.findall(r"\b(NAVINFO_\w+) = (\d+)", f.read())}
        self.assertEqual(ty.size("NavFileOrFolderInfo"), consts["NAVINFO_GUEST_SIZE"])
        for member, name in (("readable", "READABLE"), ("writeable", "WRITEABLE"), ("numberOfFiles", "COUNT"), ("finderDInfo", "DINFO"),
                             ("finderDXInfo", "DXINFO"), ("folderType", "FTYPE"), ("folderCreator", "FCREATOR")):
            self.assertEqual(got[member], consts["NAVINFO_GUEST_" + name], member)
        self.assertEqual(ty.size("DInfo"), consts["NAVINFO_FINDER_INFO"])
        self.assertEqual(ty.size("DXInfo"), consts["NAVINFO_FINDER_INFO"])

    def test_ctype_and_pointer_fields(self):
        ty = layout.Types(gen.load(DEFS)[0])
        self.assertEqual([ty.ctype(t) for t in ("INTEGER", "Boolean", "Byte", "SignedByte", "Point", "Handle", "OSType", "ULONGINT")],
                         ["int16_t", "uint8_t", "uint8_t", "int8_t", "uint32_t", "void *", "int32_t", "uint32_t"])
        for t in ("Rect", "ProcPtr", "double"):
            with self.assertRaisesRegex(ValueError, "no glue"):
                ty.ctype(t)
        self.assertIn((18, "fileParam.ioNamePtr"), ty.pointer_fields("HParamBlockRec"))
        self.assertIn((32, "ioParam.ioBuffer"), ty.pointer_fields("HParamBlockRec"))
        self.assertEqual(ty.pointer_fields("Rect"), [])

    def test_pointer_fields_refuse_arrays_with_pointers(self):
        e = lambda n, members: {"struct": {"name": n, "members": members}}
        ents = [e("P", [{"name": "p", "type": "Ptr"}]), e("A", [{"name": "ps", "type": "P[2]"}]),
                e("B", [{"name": "ps", "type": "Ptr[2]"}]), e("C", [{"name": "ints", "type": "INTEGER[2]"}, {"name": "p", "type": "P"}]),
                {"typedef": {"name": "Ptr", "type": "char*"}}, {"typedef": {"name": "INTEGER", "type": "int16_t"}}]
        d = tempfile.mkdtemp(dir=self.tmp)
        write(os.path.join(d, "T.yaml"), json.dumps(ents))
        ty = layout.Types(gen.load(d)[0])
        for rec in ("A", "B"):
            with self.assertRaisesRegex(ValueError, "array of pointers or of records with pointers"):
                ty.pointer_fields(rec)
        self.assertEqual(ty.pointer_fields("C"), [(4, "p.p")])

    def test_per_module_counts_are_printed(self):
        self.assertRegex(self.stdout, r"MemoryMgr\.yaml +traps=\d+ +lowmem=\d+ +structs=\d+ +funptrs=\d+")

    def test_mutated_yaml_size_fails(self):
        mut = os.path.join(self.tmp, "defs")
        shutil.copytree(DEFS, mut)
        p = os.path.join(mut, "MacTypes.yaml")
        with open(p) as f:
            text = f.read()
        text2 = re.sub(r"(name: Rect\n(?:.*\n)*?    size: )8\n", r"\g<1>9\n", text, count=1)
        self.assertNotEqual(text, text2)
        write(p, text2)
        rc, _, err = run(mut, os.path.join(self.tmp, "mut-out"))
        self.assertNotEqual(rc, 0)
        self.assertIn("Rect: computed size 8, YAML size 9", err)

    def test_classic_guess_tsv_ids_are_unique(self):
        path = os.path.join(self.CLASSIC, "GUESS.tsv")
        with open(path, encoding="utf-8") as f:
            lines = f.read().splitlines()
        self.assertTrue(lines and lines[0].startswith("id\t"))
        seen = set()
        dups = []
        for lineno, ln in enumerate(lines[1:], 2):
            if not ln.strip() or ln.startswith("#"):
                continue
            raw_id = ln.split("\t", 1)[0]
            gid = raw_id.strip()
            self.assertTrue(gid and gid == raw_id, f"{path}:{lineno}: malformed id {raw_id!r}")
            if gid in seen:
                dups.append((lineno, gid))
            seen.add(gid)
        self.assertEqual(dups, [], f"duplicate GUESS.tsv ids: {dups}")


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0]], verbosity=0)
