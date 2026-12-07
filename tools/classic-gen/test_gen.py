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
               "selector ret ret_size ret_pushed ret_reg").split()
ARG_FIELDS = "name type size pushed reg".split()
TOKEN = re.compile(r'"[^"]*"|NULL|-?0x[0-9A-Fa-f]+|-?\d+')


def row(line, fields):
    toks = [t.strip('"') if t.startswith('"') else (None if t == "NULL" else int(t, 0)) for t in TOKEN.findall(line)]
    return dict(zip(fields, toks))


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
        cls.args = [row(ln, ARG_FIELDS) for ln in re.findall(r'^  \{"\w*", "[^"]*", .*$', text, re.M)]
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
        seen = {(a["type"], a["size"], a["pushed"]) for a in self.args}
        self.assertIn(("Boolean", 1, 2), seen)  # 1-byte values are pushed as words
        self.assertIn(("INTEGER", 2, 2), seen)
        self.assertIn(("LONGINT", 4, 4), seen)
        self.assertIn(("Str255", 4, 4), seen)  # an array argument decays to a pointer
        self.assertEqual((self.trap("GetOSEvent")["ret_size"], self.trap("GetOSEvent")["ret_pushed"]), (1, 2))

    def test_selector_dispatcher(self):
        t = self.trap("TempNewHandle")
        self.assertEqual((t["word"], t["dispatcher"], t["selector"]), (0xA88F, "OSDispatch", 29))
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
            self.assertEqual((self.trap(name)["word"], self.trap(name)["dispatcher"], self.trap(name)["selector"]), (word, None, -1), name)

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
        self.assertEqual(len(guess), 36)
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
        self.assertIn('{"x", "INTEGER", 2, 2, NULL}', text)
        self.assertRegex(text, r'\{"F", 0xA0F0, 240, 0, 2, 1, 0, 0x0, 0x0, 0, 1, NULL, -1, "INTEGER", 2, 2, NULL\}')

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


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0]], verbosity=0)
