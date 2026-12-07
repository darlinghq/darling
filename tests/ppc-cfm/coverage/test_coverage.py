#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Tests of coverage.py on synthetic inputs. COVERAGE_PY names the copy of coverage.py to test
(test_mutants.py points it at a mutated one)."""
import importlib.util
import os
import re
import sys
import tempfile
import unittest

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("coverage_under_test", os.environ.get("COVERAGE_PY", os.path.join(HERE, "coverage.py")))
cov = importlib.util.module_from_spec(spec)
sys.modules["coverage_under_test"] = cov
spec.loader.exec_module(cov)

def write_file(path, text):
    with open(path, "w") as fh:
        fh.write(text)


class NmAndDeps(unittest.TestCase):
    def test_nm(self):
        got = cov.parse_nm("00003180 T _AEProcessAppleEvent\n0000aaa0 S _kData\n         U _undefined\nT _bare\n"
                           "libfoo.a(x.o):\n0000 t _local_text\n         I _memcpy (indirect for __platform_memmove)\n")
        self.assertEqual(got, {"AEProcessAppleEvent": "code", "kData": "data", "bare": "code", "local_text": "code",
                               "memcpy": "alias"})
        # not symbols: a non-hex first field, a kind that is not a letter, a bare underscore
        self.assertEqual(cov.parse_nm("zz T _a\n0000 1 _b\n0000 T _\n0000 TT _c\nI _d (indirect\nI _e (alias for _f)\n"), {})
        with self.assertRaises(ValueError):
            cov.parse_nm("0000 T _x\n\nlib (for architecture x86_64):\n0000 T _y\n")

    def test_deps(self):
        text = ("HIToolbox:\n\t/S/L/F/HIToolbox.framework/Versions/A/HIToolbox (compatibility version 1.0.0, current version 1.0)\n"
                "\t/usr/lib/libSystem.B.dylib (compatibility version 1.0.0, current version 1281.0.0, reexport)\n")
        self.assertEqual(cov.parse_deps(text), ["/S/L/F/HIToolbox.framework/Versions/A/HIToolbox", "/usr/lib/libSystem.B.dylib"])
        self.assertEqual(cov.parse_deps("/not/indented (compatibility version 1.0.0)\n"), [])

    def test_manifest_and_reach(self):
        with tempfile.TemporaryDirectory() as d:
            def w(name, text):
                write_file(os.path.join(d, name), text)

            dep = "\t/x/%s (compatibility version 1.0.0, current version 1.0.0)\n"
            w("a.nm", "T _fa\n")
            w("a.deps", "a:\n" + dep % "A" + dep % "B")
            w("b.nm", "T _fb\n")
            w("b.deps", "b:\n" + dep % "B" + dep % "C" + dep % "Unlisted")
            w("c.nm", "T _fc\nD _dc\n")
            w("c.deps", "c:\n" + dep % "C" + dep % "A")  # a cycle back to A
            w("m.tsv", "# a comment\n\nA\ta.nm\ta.deps\tppc\t1\nB\tb.nm\tb.deps\ti386\t1\nC\tc.nm\tc.deps\ti386\t0\n")
            images = cov.load_images(os.path.join(d, "m.tsv"))
            self.assertEqual([images[i].basis for i in "ABC"], ["ppc", "i386-proxy", "i386"])
            self.assertIs(images["A"].ppc_slice, True)
            self.assertEqual(cov.reach_set(images, "A"), {"A", "B", "C"})
            self.assertEqual(cov.reach_set(images, "C"), {"A", "B", "C"})
            self.assertEqual(images["C"].exports, {"fc": "code", "dc": "data"})
            self.assertEqual(cov.missing_deps(images, ["B"]), ["Unlisted"])
            self.assertEqual(cov.missing_deps(images, ["C"]), ["Unlisted"])
            self.assertEqual(cov.missing_deps({"A": images["A"]}, ["A"]), ["B"])
            for what, text in (("columns", "A\ta.nm\ta.deps\tppc\n"), ("duplicate", "A\ta.nm\ta.deps\tppc\t1\nA\ta.nm\ta.deps\tppc\t1\n"),
                               ("self line", "B\ta.nm\ta.deps\ti386\t1\n")):
                w("bad.tsv", text)
                with self.assertRaises(ValueError, msg=what) as cm:
                    cov.load_images(os.path.join(d, "bad.tsv"))
                self.assertIn("bad.tsv:%d:" % (2 if what == "duplicate" else 1), str(cm.exception))
            w("empty.deps", "")
            w("bad.tsv", "A\ta.nm\tempty.deps\ti386\t1\n")
            with self.assertRaises(ValueError):
                cov.load_images(os.path.join(d, "bad.tsv"))

    def test_reach_follows_dependencies_only_as_far_as_they_go(self):
        images = {"X": cov.Image("X", {}, ["/p/Y"], "i386", 0), "Y": cov.Image("Y", {}, [], "i386", 0),
                  "Z": cov.Image("Z", {}, ["/p/X"], "i386", 0)}
        self.assertEqual(cov.reach_set(images, "X"), {"X", "Y"})  # Z depends on X, not the other way
        self.assertEqual(cov.reach_set(images, "Z"), {"X", "Y", "Z"})


class HeaderText(unittest.TestCase):
    def test_thirty_two_bit_view_of_the_conditions(self):
        text, macros = cov.preprocess("""
#ifndef __LP64__
int a32;
#else
int a64;
#endif
#ifdef __LP64__
int b64;
#else
int b32;
#endif
#if !defined(__LP64__)
int c32;
#endif
#if defined(__LP64__) && __LP64__
int d64;
#elif defined(__ppc__)
int e_elif;
#endif
#if SOMETHING_UNKNOWN
int f_unknown;
#else
int f_unknown_else;
#endif
#if defined(__LP64__) && (
int g_unevaluable;
#endif
#if !defined(__LP64__)
int h32;
#elif SOMETHING
int h_elif_after_taken;
#else
int h_else_after_taken;
#endif
#if SOMETHING
int l_x;
#elif !defined(__LP64__)
int l_elif32;
#else
int l_else;
#endif
#if defined(__LP64__) || SOMETHING
int m_depends;
#else
int m_else;
#endif
#if __has_feature(x) && !defined(__LP64__)
int n_function_like;
#endif
#if 0
int i_dead;
#else
int i_alive;
#endif
#ifdef __LP64__
int j64;
#elif SOMETHING
int j_elif;
#else
int j_else;
#endif
#ifdef SOMETHING_ELSE
#if defined(__LP64__)
int k_nested64;
#endif
int k_outer;
#endif
""")
        got = set(re.findall(r"int (\w+);", text))
        self.assertEqual(got, {"a32", "b32", "c32", "e_elif", "f_unknown", "f_unknown_else", "g_unevaluable", "h32",
                               "i_alive", "j_elif", "j_else", "k_outer", "l_x", "l_elif32",
                               "m_depends", "m_else", "n_function_like"})

    def test_macros_comments_and_continuations(self):
        text, macros = cov.preprocess("#define Fn(a, b) \\\n   ((a) + (b))\n#define Plain 1\n/* int hidden; */ int shown; // int gone;\n"
                                      'char *s = "http://x"; int after;\n')
        self.assertEqual(macros, ["Fn"])
        self.assertIn("int shown;", text)
        self.assertIn("int after;", text)
        self.assertNotIn("hidden", text)
        self.assertNotIn("gone", text)
        self.assertIn("http://x", text)

    def test_chunks(self):
        got = cov.chunks("""
extern "C" {
int Declared(int a);
static inline int Inline(int a) { if (a) { return 1; } return 0; }
typedef struct { int x; int y; } Pair;
enum { kOne = 1, kTwo };
int AfterBodies(void);
}
@interface Foo : NSObject
- (void)method;
@end
int AfterObjC(void)
""")
        self.assertEqual(got, ["int Declared(int a)", "static inline int Inline(int a)", "typedef struct {} Pair",
                               "enum {}", "int AfterBodies(void)", "@interface Foo : NSObject\n- (void)method",
                               "int AfterObjC(void)"])


if __name__ == "__main__":
    unittest.main()
