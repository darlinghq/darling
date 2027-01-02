#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Tests of coverage.py on synthetic inputs. COVERAGE_PY names the copy of coverage.py to test
(test_mutants.py points it at a mutated one)."""
import contextlib
import importlib.util
import io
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

# coverage.py finds cfm_adapters.inc beside the tree it is in; a mutant is a copy elsewhere, so the tests name it
TREE_ADAPTERS = os.path.join(HERE, "..", "..", "..", "src", "frameworks", "Carbon", "LaunchCFMApp", "cfm_adapters.inc")


def write_file(path, text):
    with open(path, "w") as fh:
        fh.write(text)


HEADER = """
#include <stdlib.h>
typedef void (*CFRunLoopObserverCallBack)(void *observer, int activity, void *info);
typedef CFRunLoopObserverCallBack MyObserverCallBack;
typedef MyObserverCallBack MyOtherCallBack;
typedef CALLBACK_API( void , NavEventProcPtr )(int a, void *b);
typedef STACK_UPP_TYPE(NavEventProcPtr) NavEventUPP;
typedef struct OpaqueThing *ThingRef;
typedef OSErr (*EventHandlerProcPtr)(void *call, void *event, void *data);
typedef EventHandlerProcPtr EventHandlerUPP;

/* qsort takes a raw comparator */
extern void qsort(void *base, size_t n, size_t w, int (*compar)(const void *, const void *));
extern int atexit(void (*func)(void));
EXTERN_API( OSStatus ) InstallEventHandler(void *target, EventHandlerUPP handler, int n) AVAILABLE_MAC_OS_X_VERSION_10_0_AND_LATER;
void ObserverCreate(int flags, MyOtherCallBack callout, int order);
void ObserverPointer(MyOtherCallBack *outCallout, int order);
void NamelessProto(MyObserverCallBack);
int Plain(int a, const char *b);
/* a function pointer typedef used before it is declared is not known to this reader: it is declared first here */
extern EventHandlerUPP NewEventHandlerUPP(EventHandlerProcPtr userRoutine);
extern void DisposeEventHandlerUPP(EventHandlerUPP userUPP);
#define NewNavEventUPP(userRoutine) (NavEventUPP)(userRoutine)
#define DisposeNavEventUPP(userUPP)
static inline int InlineOne(MyObserverCallBack cb) { return cb != 0; }
int AfterInline(int x);
extern const int kSomeConstant;
CF_EXPORT const void *kCFSomethingCallBacks;
extern int gCounter[4];
#ifndef __LP64__
int Only32Bit(int a);
#else
int Only64Bit(int a);
#endif
#ifdef __LP64__
int Also64Bit(int a);
#endif
#if !defined(__LP64__)
int AlsoOnly32(int a);
#endif
#if defined(__LP64__) && __LP64__
int ThirdSixtyFour(int a);
#elif defined(__ppc__)
int ElseIfBranch(int a);
#endif
#if SOMETHING_UNKNOWN
int UnknownBranch(int a);
#else
int UnknownElse(int a);
#endif
"""


def index(text=HEADER, owner="Test"):
    ix = cov.HeaderIndex()
    ix.scan(text, owner)
    return ix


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


class Headers(unittest.TestCase):
    def test_raw_function_pointer_parameters_are_flagged(self):
        ix = index()
        self.assertEqual(ix.callback_params("qsort"), [(3, "raw")])
        self.assertEqual(ix.callback_params("atexit"), [(0, "raw")])

    def test_typedef_chains_resolve_to_a_function_pointer(self):
        ix = index()
        self.assertTrue(ix.is_fp("MyOtherCallBack"))
        self.assertEqual(ix.callback_params("ObserverCreate"), [(1, "MyOtherCallBack")])
        self.assertEqual(ix.callback_params("NamelessProto"), [(0, "MyObserverCallBack")])
        self.assertEqual(ix.callback_params("InlineOne"), [(0, "MyObserverCallBack")])

    def test_upp_typedef_parameters_are_left_to_the_upp_bridge(self):
        ix = index()
        self.assertTrue(ix.is_fp("EventHandlerUPP"))  # the typedef is a function pointer ...
        self.assertEqual(ix.callback_params("InstallEventHandler"), [])  # ... but New<X>UPP covers it
        self.assertEqual(ix.callback_params("NewEventHandlerUPP"), [(0, "EventHandlerProcPtr")])

    def test_pointer_to_a_function_pointer_typedef_and_plain_parameters_are_not_flagged(self):
        ix = index()
        self.assertEqual(ix.callback_params("ObserverPointer"), [])
        self.assertEqual(ix.callback_params("Plain"), [])
        self.assertEqual(ix.callback_params("missing"), [])

    def test_declared_upp_names_include_macros(self):
        ix = index()
        self.assertEqual(ix.upp_names(), ["NewEventHandlerUPP", "NewNavEventUPP"])
        self.assertEqual(ix.decls["NewNavEventUPP"].kind, "macro")
        self.assertIn("DisposeNavEventUPP", ix.decls)
        self.assertEqual(ix.decls["NewEventHandlerUPP"].kind, "func")

    def test_functions_data_and_attribute_macros(self):
        ix = index()
        for name in ("qsort", "InstallEventHandler", "ObserverCreate", "Plain", "InlineOne", "AfterInline"):
            self.assertEqual(ix.decls[name].kind, "func", name)
        for name in ("kSomeConstant", "kCFSomethingCallBacks", "gCounter"):
            self.assertEqual(ix.decls[name].kind, "data", name)
        self.assertNotIn("EXTERN_API", ix.decls)
        self.assertNotIn("AVAILABLE_MAC_OS_X_VERSION_10_0_AND_LATER", ix.decls)

    def test_thirty_two_bit_view(self):
        ix = index()
        for name in ("Only32Bit", "AlsoOnly32", "ElseIfBranch", "UnknownBranch", "UnknownElse"):
            self.assertIn(name, ix.decls, name)
        for name in ("Only64Bit", "Also64Bit", "ThirdSixtyFour"):
            self.assertNotIn(name, ix.decls, name)

    def test_owner(self):
        o = cov.owner_of_header
        self.assertEqual(o("/r/src/frameworks/Carbon/HIToolbox/include/HIToolbox/Menus.h"), "HIToolbox")
        self.assertEqual(o("/r/src/frameworks/ApplicationServices/QD/include/QD/QD.h"), "QD")
        self.assertEqual(o("/r/framework-include/AE/AE.h"), "AE")
        self.assertEqual(o("/r/basic-headers/MacTypes.h"), "basic-headers")
        self.assertEqual(o("/r/Developer/MacOSX.sdk/usr/include/stdlib.h"), "sdk-usr-include")
        self.assertEqual(o("/r/MacOSX.sdk/System/Library/Frameworks/ATS.framework/Headers/ATS.h"), "ATS")
        self.assertEqual(o("/r/MacOSX.sdk/System/Library/Frameworks/QD.framework/Versions/A/Headers/QD.h"), "QD")

    def test_attribute_macros_and_functions_that_return_function_pointers(self):
        ix = index("""
extern OSStatus API_AVAILABLE(macos(10.0)) WithAvailability(int a);
extern void __attribute__((noreturn)) WithAttribute(int a);
CF_EXPORT CFTypeRef CF_RETURNS_RETAINED Retained(int a) CF_AVAILABLE(10_0);
DISPATCH_EXPORT DISPATCH_SWIFT_UNAVAILABLE("Use DispatchQueue.async(self:execute:)") void dispatch_async_f(void *context, void (*work)(void *));
void (*signal(int sig, void (*handler)(int)))(int);
int PointerToPointer(int (**out)(void));
int Bounded(const void *DISPATCH_SIZED_BY(*size) *buffer, unsigned long *size, void (*done)(void));
DISPATCH_EXPORT DISPATCH_SWIFT_NAME(DispatchQueue.sync(self:execute:)) void dispatch_sync(void *queue);
DISPATCH_EXPORT DISPATCH_LINUX_UNAVAILABLE() int DarwinOnly(void (*work)(void));
extern SPI_AVAILABLE(macos(12.0)) int Private(int *__counted_by(*count) list, int *count, void (*done)(void));
""")
        for name in ("WithAvailability", "WithAttribute", "Retained", "signal", "PointerToPointer"):
            self.assertEqual(ix.decls[name].kind, "func", name)
        for name in ("API_AVAILABLE", "__attribute__", "CF_AVAILABLE", "DISPATCH_SWIFT_UNAVAILABLE", "DISPATCH_SWIFT_NAME", "SPI_AVAILABLE"):
            self.assertNotIn(name, ix.decls)
        self.assertEqual(ix.callback_params("signal"), [(1, "raw")])
        self.assertEqual(ix.callback_params("PointerToPointer"), [])
        self.assertEqual(ix.callback_params("dispatch_async_f"), [(1, "raw")])
        self.assertEqual(ix.callback_params("Bounded"), [(2, "raw")])
        self.assertEqual(ix.callback_params("Private"), [(2, "raw")])
        self.assertEqual(ix.callback_params("DarwinOnly"), [(0, "raw")])

    def test_scan_tree_follows_links_and_stops_at_loops(self):
        with tempfile.TemporaryDirectory() as d:
            os.makedirs(os.path.join(d, "real", "include", "Real"))
            write_file(os.path.join(d, "real", "include", "Real", "Real.h"), "int RealFunc(int a);\n")
            os.symlink("..", os.path.join(d, "real", "include", "Real", "loop"))
            os.makedirs(os.path.join(d, "framework-include"))
            os.symlink("../real/include/Real", os.path.join(d, "framework-include", "Linked"))
            os.symlink("nowhere.h", os.path.join(d, "framework-include", "broken.h"))
            ix, calls = cov.HeaderIndex(), []
            scan = ix.scan
            ix.scan = lambda text, owner: (calls.append(owner), scan(text, owner))
            ix.scan_tree(os.path.join(d, "framework-include"), cov.owner_of_header)
            self.assertEqual(calls, ["Linked"])  # once, not once more for every turn of the loop link
            self.assertEqual(ix.decls["RealFunc"].owners, {"Linked"})
            with self.assertRaises(FileNotFoundError):
                ix.scan_tree(os.path.join(d, "missing"), cov.owner_of_header)

    def test_scan_tree(self):
        with tempfile.TemporaryDirectory() as d:
            os.makedirs(os.path.join(d, "Foo", "include", "Foo"))
            write_file(os.path.join(d, "Foo", "include", "Foo", "Foo.h"), "int FooFunc(int a);\n")
            ix = cov.HeaderIndex()
            ix.scan_tree(d, cov.owner_of_header)
            self.assertEqual(ix.decls["FooFunc"].owners, {"Foo"})


# ---------------------------------------------------------------------------------- join and report
def image(ident, names, deps=(), ppc=1, data=()):
    ex = {n: "code" for n in names}
    ex.update({n: "data" for n in data})
    return cov.Image(ident, ex, ["/x/" + d for d in deps], "i386", ppc)


def tsv(*rows):
    head = "\t".join(cov.Import.FIELDS)
    return head + "\n" + "".join("\t".join(r) + "\n" for r in rows)


def row(f, lib, sym, cls="2", lib_weak="0", sym_weak="0"):
    return [f, "0", lib, lib_weak, "0x00000000", "0x00000000", sym, cls, sym_weak]


UPP_HEADERS = HEADER + """
int Foo(int a); int OwnedByTb(int a); int GapFn(int a); int DepFn(int a);
int AtsFn(int a); int OutsideFn(int a); int Twice(int a); int WeakGone(int a);
"""


def make_cov(adapters=None):
    images = {
        "TB": image("TB", ["Foo", "OwnedByTb", "Twice", "qsort", "NewEventHandlerUPP"], deps=["DEP", "Gone"]),
        "DEP": image("DEP", ["DepFn", "Twice"], ppc=1),
        "ATS": image("ATS", ["AtsFn", "AtsFn2"], ppc=0),
        "OTHER": image("OTHER", ["OutsideFn"], ppc=1),
    }
    groups = {"LibTB": ["TB"], "LibATS": ["ATS"]}
    return cov.Coverage(images, index(UPP_HEADERS), groups, adapters)


def classify(c, lib, sym, **kw):
    return c.classify(cov.Import(row("s", lib, sym, **kw)))


class Join(unittest.TestCase):
    def test_statuses(self):
        c = make_cov()
        self.assertEqual(classify(c, "LibTB", "Foo").status, "PRESENT_PPC")
        self.assertEqual(classify(c, "LibTB", "DepFn").status, "PRESENT_PPC")  # found through a dependency
        r = classify(c, "LibATS", "AtsFn")
        self.assertEqual((r.status, r.needs), ("PRESENT_I386_ONLY(ATS)", {("F", "ATS")}))
        r = classify(c, "LibTB", "OutsideFn")  # defined, but not in the group's reach set
        self.assertEqual((r.status, r.needs), ("PRESENT_OUTSIDE_GROUP(OTHER)", {("map", "OTHER")}))
        r = classify(c, "LibTB", "GapFn")
        self.assertEqual((r.status, r.needs, r.owner), ("DECLARED_NOT_EXPORTED", {("gap", "Test")}, "Test"))
        self.assertEqual(classify(c, "LibTB", "Nowhere").status, "NOT_DECLARED")
        self.assertEqual(classify(c, "NameRegistryLib", "Foo").status, "NO_LIBRARY")

    def test_group_images_must_be_in_the_manifest(self):
        c = make_cov()
        with self.assertRaises(ValueError):
            cov.Coverage(c.images, c.index, {"LibX": ["TB", "NoSuchImage"]})

    def test_presence_prefers_a_ppc_slice(self):
        images = {"P": image("P", ["Both"], ppc=1), "N": image("N", ["Both", "OnlyN"], ppc=0),
                  "Z": image("Z", ["Out"], ppc=1), "A": image("A", ["Out", "OutN"], ppc=0), "G": image("G", [], deps=["P", "N"])}
        c = cov.Coverage(images, index(), {"Lib": ["G"]})
        self.assertEqual(c.presence("Lib", "Both")[0], "PRESENT_PPC")  # one defining image with a ppc slice is enough
        self.assertEqual(c.presence("Lib", "OnlyN"), ("PRESENT_I386_ONLY", ["N"]))
        self.assertEqual(c.presence("Lib", "Out"), ("PRESENT_OUTSIDE_GROUP", ["Z"]))  # not the alphabetically first image
        self.assertEqual(c.presence("Lib", "OutN"), ("PRESENT_I386_ONLY", ["A"]))

    def test_a_symbol_reached_through_two_images_is_listed_as_ambiguous(self):
        c = make_cov()
        self.assertEqual(classify(c, "LibTB", "Twice").ambiguous, ("DEP", "TB"))
        self.assertEqual(classify(c, "LibTB", "Foo").ambiguous, ())

    def test_bridges(self):
        c = make_cov()
        r = classify(c, "LibTB", "NewEventHandlerUPP")
        self.assertEqual((r.status, r.needs), ("BRIDGE(C2)", {("bridge", "C2")}))
        self.assertEqual(classify(c, "LibTB", "NewNavEventUPP").status, "BRIDGE(C2)")  # macro only, no export
        self.assertEqual(classify(c, "LibTB", "DisposeNavEventUPP").status, "BRIDGE(C2)")
        self.assertEqual(classify(c, "LibTB", "NewNotDeclaredUPP").status, "NOT_DECLARED")
        self.assertEqual(classify(c, "LibTB", "NewHandle").status, "NOT_DECLARED")
        self.assertEqual(classify(c, "LibTB", "qd", cls="1").status, "BRIDGE(E1)")
        self.assertEqual(classify(c, "LibTB", "qd", cls="2").status, "NOT_DECLARED")
        for name in cov.PORT_WRAPPERS:
            r = c.classify(cov.Import(row("s", "LibTB", name)), uses_qd=True)
            self.assertEqual((r.status, r.needs), ("BRIDGE(E3)", {("bridge", "E3")}), name)
            self.assertEqual(c.classify(cov.Import(row("s", "LibTB", name))).status, "NOT_DECLARED", name)

    def test_the_port_wrappers_are_those_of_the_bridge_table(self):
        src = os.path.join(HERE, "..", "..", "..", "src", "frameworks", "Carbon", "LaunchCFMApp", "cfm_bridge.c")
        with open(src) as f:
            text = f.read()
        bodies = re.findall(r"static const char \*(\w+)\([^)]*\)\s*\{(.*?)\n\}", text, re.S)
        port_fns = {fn for fn, body in bodies if "change_port" in body}
        rows = re.findall(r'\{\s*"(\w+)"\s*,\s*"(\w+)"\s*,\s*(\w+)\s*\}', text)
        self.assertEqual(port_fns, {"set_port", "set_gworld", "set_port_window_port", "set_port_dialog_port"})
        self.assertEqual(sorted({name for _, name, fn in rows if fn in port_fns}), sorted(cov.PORT_WRAPPERS))
        self.assertNotIn("QDSwapPort", cov.PORT_WRAPPERS)  # Darling has none, so nothing is wrapped

    def test_the_port_wrappers_go_with_an_application_that_imports_qd(self):
        c = make_cov()
        imports = cov.read_imports(tsv(row("with.pef", "LibTB", "qd", cls="1"), row("with.pef", "LibTB", "SetPort"),
                                       row("without.pef", "LibTB", "SetPort")))
        got = {f: [r.status for _, r in res] for f, res in cov.analyse(c, imports).items()}
        self.assertEqual(got, {"with.pef": ["BRIDGE(E1)", "BRIDGE(E3)"], "without.pef": ["NOT_DECLARED"]})
        as_code = cov.read_imports(tsv(row("code.pef", "LibTB", "qd", cls="2"), row("code.pef", "LibTB", "SetPort")))
        self.assertEqual([r.status for _, r in cov.analyse(c, as_code)["code.pef"]], ["NOT_DECLARED", "NOT_DECLARED"])

    def test_a_present_function_that_takes_a_raw_callback_needs_the_adapter(self):
        c = make_cov()
        r = classify(c, "LibTB", "qsort")
        self.assertEqual((r.status, r.needs), ("PRESENT_PPC", {("bridge", "C4")}))

    def test_an_adapted_parameter_counts_as_covered(self):
        r = classify(make_cov({("LibTB", "qsort"): 3}), "LibTB", "qsort")
        self.assertEqual((r.status, r.needs), ("PRESENT_PPC", set()))
        imports = cov.read_imports(tsv(row("s.pef", "LibTB", "qsort")))
        c = make_cov({("LibTB", "qsort"): 3})
        self.assertEqual(cov.verdict(cov.analyse(c, imports)["s.pef"]), "IN")

    def test_an_adapter_covers_its_own_library_and_parameter_only(self):
        for adapters in ({("LibATS", "qsort"): 3}, {("LibTB", "qsort"): 2}, {("LibTB", "atexit"): 0}, {}):
            r = classify(make_cov(adapters), "LibTB", "qsort")
            self.assertEqual((r.status, r.needs), ("PRESENT_PPC", {("bridge", "C4")}), adapters)

    def test_an_adapter_does_not_cover_the_other_callback_of_a_function(self):
        c = make_cov({("LibTB", "TwoCallbacks"): 1})
        c.index.add("TwoCallbacks", "func", "Test", [(1, "raw"), (3, "raw")])
        c.images["TB"].exports["TwoCallbacks"] = "code"
        r = classify(c, "LibTB", "TwoCallbacks")
        self.assertEqual(r.needs, {("bridge", "C4")})
        c.adapters[("LibTB", "TwoCallbacks")] = 3
        self.assertEqual(classify(c, "LibTB", "TwoCallbacks").needs, {("bridge", "C4")})

    def test_an_adapter_does_not_make_an_i386_only_image_ready(self):
        for adapters, need in (({("LibATS", "qsort"): 3}, set()), ({}, {("bridge", "C4")})):
            c = make_cov(adapters)
            c.images["ATS"].exports["qsort"] = "code"
            r = classify(c, "LibATS", "qsort")
            self.assertEqual((r.status, r.needs), ("PRESENT_I386_ONLY(ATS)", {("F", "ATS")} | need), adapters)

    def test_weak_imports_are_tolerated_unless_they_are_present(self):
        c = make_cov()
        for kw in ({"sym_weak": "1"}, {"lib_weak": "1"}):
            r = classify(c, "LibTB", "Nowhere", **kw)
            self.assertEqual((r.status, r.inner, r.needs), ("WEAK_OK", "NOT_DECLARED", set()), kw)
            r = classify(c, "LibATS", "AtsFn", **kw)
            self.assertEqual((r.status, r.inner, r.needs), ("WEAK_OK", "PRESENT_I386_ONLY(ATS)", set()), kw)
        self.assertEqual(classify(c, "NoSuchLib", "Foo", lib_weak="1").status, "WEAK_OK")
        self.assertEqual(classify(c, "LibTB", "Foo", sym_weak="1").status, "PRESENT_PPC")  # a weak feature that switches on

    def test_verdicts(self):
        c = make_cov()

        def v(*rows):
            res = [(i, c.classify(i)) for i in (cov.Import(r) for r in rows)]
            return cov.verdict(res)

        self.assertEqual(v(row("s", "LibTB", "Foo")), "IN")
        self.assertEqual(v(row("s", "LibTB", "Foo"), row("s", "LibTB", "Nowhere", sym_weak="1")), "IN")
        self.assertEqual(v(row("s", "LibTB", "Foo"), row("s", "LibATS", "AtsFn")), "IN-pending-F(ATS)")
        self.assertEqual(v(row("s", "LibTB", "NewEventHandlerUPP"), row("s", "LibATS", "AtsFn"), row("s", "LibTB", "GapFn")),
                         "IN-pending-F(ATS)+bridge(C2)+gap(Test)")
        self.assertEqual(v(row("s", "LibTB", "Foo"), row("s", "LibTB", "Nowhere")), "OUT")
        self.assertEqual(v(row("s", "NameRegistryLib", "Foo"), row("s", "LibATS", "AtsFn")), "OUT")
        self.assertEqual(v(row("s", "NameRegistryLib", "Foo", lib_weak="1")), "IN")

    def test_import_reader(self):
        got = cov.read_imports(tsv(row("a.pef", "LibTB", "Foo"), row("a.pef", "LibTB", "Bar", lib_weak="1")))
        self.assertEqual([(i.symbol, i.weak, i.cls) for i in got], [("Foo", False, 2), ("Bar", True, 2)])
        for bad in ("nonsense\n", tsv(row("a", "L", "S", cls="9")), tsv(row("a", "L", "S", cls="12")), tsv(row("a", "L", "S", lib_weak="01")), "\t".join(cov.Import.FIELDS) + "\nshort\tline\n"):
            with self.assertRaises(ValueError):
                cov.read_imports(bad)

    def test_report(self):
        c = make_cov()
        imports = cov.read_imports(tsv(
            row("a.pef", "LibTB", "Foo"), row("a.pef", "LibATS", "AtsFn"), row("a.pef", "LibTB", "qd", cls="1"),
            row("b.pef", "LibATS", "AtsFn"), row("b.pef", "LibATS", "AtsFn2"), row("b.pef", "LibTB", "Nowhere"),
            row("b.pef", "LibTB", "qsort"),
            row("c.pef", "LibTB", "Foo"), row("c.pef", "LibTB", "WeakGone", sym_weak="1"),
            row("c.pef", "LibTB", "Foo", sym_weak="1"), row("c.pef", "NoSuchLib", "Foo", lib_weak="1")))
        text = cov.report(c, cov.analyse(c, imports), top=10)
        lines = text.splitlines()
        table = {l.split("\t")[0]: l.split("\t") for l in lines if l.startswith(("a.pef\t", "b.pef\t", "c.pef\t"))}
        self.assertEqual(table["a.pef"][1:4], ["3", "3", "0"])
        self.assertEqual(table["a.pef"][-1], "IN-pending-F(ATS)+bridge(E1)")
        self.assertEqual(table["b.pef"][-1], "OUT")
        self.assertEqual(table["c.pef"][1:4], ["4", "1", "3"])
        self.assertEqual(table["c.pef"][-1], "IN")
        self.assertIn("  a.pef: qd BRIDGE(E1)", lines)
        self.assertIn("  b.pef: qsort", lines)
        self.assertIn("  c.pef: Foo", lines)  # the weak import that is present
        self.assertIn("  c.pef: NoSuchLib", lines)
        self.assertIn("  a.pef: none", lines)
        # by framework, then by the number of samples; the weak miss is not listed
        miss = lines[lines.index("framework\tsymbol\tstatus\tsamples") + 1:]
        self.assertEqual(miss, ["(undeclared)\tNowhere\tNOT_DECLARED\t1", "ATS\tAtsFn\tPRESENT_I386_ONLY\t2",
                                "ATS\tAtsFn2\tPRESENT_I386_ONLY\t1"])
        self.assertIn("with no manifest entry (their exports are not counted): Gone", text)
        self.assertIn("Presence, not behaviour", text)
        self.assertIn("i386-proxy", text)

    def test_the_report_ranks_by_the_number_of_samples_before_it_cuts(self):
        c = make_cov()
        imports = cov.read_imports(tsv(row("a.pef", "LibATS", "AtsFn"), row("b.pef", "LibATS", "AtsFn"),
                                       row("b.pef", "LibATS", "AtsFn2"), row("b.pef", "LibTB", "Nowhere")))
        text = cov.report(c, cov.analyse(c, imports), top=1)
        self.assertIn("ATS\tAtsFn\tPRESENT_I386_ONLY\t2", text)
        self.assertNotIn("Nowhere", text)
        self.assertIn("(2 more)", text)

    def test_emit_upp_names(self):
        self.assertEqual(cov.emit_upp_names(index()), '"NewEventHandlerUPP",\n"NewNavEventUPP",\n')
        with self.assertRaises(ValueError):
            cov.emit_upp_names(index("int Plain(int a);\n"))


class CallbackTable(unittest.TestCase):
    def test_emit_callback_params(self):
        text = cov.emit_callback_params(index())
        rows = [l for l in text.splitlines() if l.startswith("{")]
        self.assertEqual(rows, ['{ "InlineOne", 0x1u },', '{ "NamelessProto", 0x1u },', '{ "ObserverCreate", 0x2u },',
                                '{ "atexit", 0x1u },', '{ "qsort", 0x8u },'])
        self.assertTrue(text.startswith("/* SPDX-License-Identifier: GPL-3.0-only */"))

    def test_an_objective_c_property_behind_a_macro_is_not_a_function(self):
        ix = index("typedef void (*getter)(void);\nNS_ASSUME_NONNULL_BEGIN\n"
                   "@property (nonatomic, readonly, getter=isOn) BOOL on;\nvoid Real(getter g);\n")
        self.assertEqual(re.findall(r'^\{ "(\w+)"', cov.emit_callback_params(ix), flags=re.M), ["Real"])

    def test_the_rows_are_in_byte_order_for_the_search_in_c(self):
        ix = index("void Zeta(void (*f)(void));\nvoid alpha(void (*f)(void));\nvoid Alpha(void (*f)(void));\n")
        self.assertEqual(re.findall(r'^\{ "(\w+)"', cov.emit_callback_params(ix), flags=re.M), ["Alpha", "Zeta", "alpha"])

    def test_every_callback_parameter_of_a_function_is_one_bit(self):
        ix = index("void Two(void (*a)(void), int b, void (*c)(void));\nvoid High(int a0, int a1, int a2, int a3, int a4, int a5, "
                   "int a6, int a7, int a8, int a9, int a10, int a11, int a12, int a13, int a14, int a15, int a16, int a17, "
                   "int a18, int a19, int a20, int a21, int a22, int a23, int a24, int a25, int a26, int a27, int a28, int a29, "
                   "int a30, void (*a31)(void));\n")
        self.assertIn('{ "Two", 0x5u },', cov.emit_callback_params(ix))
        self.assertIn('{ "High", 0x80000000u },', cov.emit_callback_params(ix))
        with self.assertRaises(ValueError):
            cov.emit_callback_params(index("void Far(int a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7, int a8, "
                "int a9, int a10, int a11, int a12, int a13, int a14, int a15, int a16, int a17, int a18, int a19, int a20, "
                "int a21, int a22, int a23, int a24, int a25, int a26, int a27, int a28, int a29, int a30, int a31, "
                "void (*a32)(void));\n"))

    def test_the_new_upp_functions_are_left_to_their_bridge(self):
        self.assertNotIn("NewEventHandlerUPP", cov.emit_callback_params(index()))

    def test_the_launchers_own_headers_are_not_an_import_library(self):
        ix = index("void Plain(void (*f)(void));\n", owner="LaunchCFMApp")
        ix.scan("void Both(void (*f)(void));\n", "LaunchCFMApp")
        ix.scan("void Both(void (*f)(void));\n", "Carbon")
        rows = re.findall(r'^\{ "(\w+)"', cov.emit_callback_params(ix), flags=re.M)
        self.assertEqual(rows, ["Both"])

    def test_private_protocol_headers_are_not_an_import_library(self):
        ix = index("void Spawn(void (*f)(void));\n", owner="RunnerProtocol")
        ix.scan("void Public(void (*f)(void));\n", "WebKit")
        rows = re.findall(r'^\{ "(\w+)"', cov.emit_callback_params(ix), flags=re.M)
        self.assertEqual(rows, ["Public"])

    def test_no_callback_at_all_is_an_error(self):
        with self.assertRaises(ValueError):
            cov.emit_callback_params(index("int Plain(int a);\n"))

    def test_load_adapters(self):
        text = "/* comment: CFM_ADAPT(Not, aRow, 1, X) */\nCFM_ADAPT(StdCLib, qsort, 3, CFM_ADAPT_PLAIN)\n" \
               "CFM_ADAPT(ThreadsLib, NewThread, 1, CFM_ADAPT_PLAIN)\n"
        self.assertEqual(cov.load_adapters(text), {("StdCLib", "qsort"): 3, ("ThreadsLib", "NewThread"): 1})
        with self.assertRaises(ValueError):
            cov.load_adapters("CFM_ADAPT(StdCLib, qsort, 3, A)\nCFM_ADAPT(StdCLib, qsort, 2, A)\n")
        with self.assertRaises(ValueError):
            cov.load_adapters("/* nothing */\n")

    @unittest.skipIf("COVERAGE_PY" in os.environ, "a mutant is a copy, and finds nothing beside it")
    def test_coverage_py_reads_the_adapters_of_its_tree_by_default(self):
        self.assertEqual(os.path.realpath(cov.ADAPTERS_INC), os.path.realpath(TREE_ADAPTERS))

    def test_the_adapters_of_the_tree_are_the_ones_check_adapt_expects(self):
        with open(TREE_ADAPTERS) as fh:
            self.assertEqual(cov.load_adapters(fh.read()), {
                ("StdCLib", "qsort"): 3, ("StdCLib", "bsearch"): 4, ("StdCLib", "atexit"): 0, ("StdCLib", "signal"): 1,
                ("CarbonLib", "MPCreateTask"): 0, ("ThreadsLib", "NewThread"): 1,
                ("CarbonLib", "NewThread"): 1,
                ("ThreadsLib", "SetThreadScheduler"): 0, ("ThreadsLib", "SetThreadSwitcher"): 1,
                ("ThreadsLib", "SetThreadTerminator"): 1, ("CarbonLib", "SetThreadScheduler"): 0,
                ("CarbonLib", "SetThreadSwitcher"): 1, ("CarbonLib", "SetThreadTerminator"): 1,
                ("CarbonLib", "ATSFontApplyFunction"): 0, ("CarbonLib", "ATSFontFamilyApplyFunction"): 0,
                ("CarbonLib", "SetPortCustomXFerProc"): 1,
                ("CarbonLib", "LMSetLvl2DT"): 0, ("CarbonLib", "MPRemoteCallCFM"): 0,
                ("MPLibrary", "MPCreateTask"): 0, ("MPLibrary", "MPRemoteCall"): 0, ("MPLibrary", "MPRemoteCallCFM"): 0,
                ("NSLPPCLib", "NSLNewThread"): 1})


class CommandLine(unittest.TestCase):
    def run_main(self, *args):
        out, err = io.StringIO(), io.StringIO()
        args = list(args) if "--adapters" in args else list(args) + ["--adapters", TREE_ADAPTERS]
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            try:
                rc = cov.main(args)
            except SystemExit as e:
                rc = e.code
        return rc, out.getvalue(), err.getvalue()

    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        d = self.dir.name
        ids = sorted({i for g in cov.GROUPS.values() for i in g})
        write_file(os.path.join(d, "m.tsv"), "".join("%s\t%s.nm\t%s.deps\ti386\t1\n" % (i, i, i) for i in ids))
        for i in ids:
            write_file(os.path.join(d, i + ".nm"), "T _Foo\n" if i == "HIToolbox" else "")
            write_file(os.path.join(d, i + ".deps"), "%s:\n\t/x/%s (compatibility version 1.0.0)\n" % (i, i))
        write_file(os.path.join(d, "imports.tsv"), tsv(row("a.pef", "CarbonLib", "Foo"), row("a.pef", "CarbonLib", "Bar")))
        os.makedirs(os.path.join(d, "hdr", "Foo", "include", "Foo"))
        write_file(os.path.join(d, "hdr", "Foo", "include", "Foo", "Foo.h"), "int Foo(int a);\nint Bar(int a);\n"
                   "extern void *NewFooUPP(void *proc);\n")

    def tearDown(self):
        self.dir.cleanup()

    def path(self, *p):
        return os.path.join(self.dir.name, *p)

    def test_report(self):
        rc, out, err = self.run_main("--manifest", self.path("m.tsv"), "--imports", self.path("imports.tsv"),
                                     "--headers", self.path("hdr"))
        self.assertEqual((rc, err), (0, ""))
        self.assertIn("a.pef\t2\t2\t0\t1\t0\t0\t0\t1\t0\t0\t0\tIN-pending-gap(Foo)", out)

    def test_the_report_counts_an_adapted_parameter_as_covered(self):
        write_file(os.path.join(self.dir.name, "hdr", "Foo", "include", "Foo", "Foo.h"), "int Foo(int a);\n"
                   "int Bar(int a, void (*cb)(void));\n")
        write_file(self.path("a.inc"), "CFM_ADAPT(CarbonLib, Bar, 1, CFM_ADAPT_PLAIN)\n")
        write_file(self.path("none.inc"), "CFM_ADAPT(CarbonLib, Baz, 1, CFM_ADAPT_PLAIN)\n")
        write_file(self.path("imports.tsv"), tsv(row("a.pef", "CarbonLib", "Bar")))
        write_file(self.path("HIToolbox.nm"), "T _Bar\n")
        args = ["--manifest", self.path("m.tsv"), "--imports", self.path("imports.tsv"), "--headers", self.path("hdr")]
        rc, out, err = self.run_main(*args, "--adapters", self.path("none.inc"))
        self.assertEqual((rc, err), (0, ""))
        self.assertIn("IN-pending-bridge(C4)", out)
        self.assertIn("a.pef: Bar", out)
        rc, out, err = self.run_main(*args, "--adapters", self.path("a.inc"))
        self.assertEqual((rc, err), (0, ""))
        self.assertIn("\tIN\n", out)
        self.assertIn("a.pef: none", out)

    def test_a_missing_or_empty_adapters_file_is_an_error(self):
        args = ["--manifest", self.path("m.tsv"), "--imports", self.path("imports.tsv"), "--headers", self.path("hdr")]
        rc, out, err = self.run_main(*args, "--adapters", self.path("absent.inc"))
        self.assertEqual((rc, out), (2, ""))
        write_file(self.path("empty.inc"), "")
        rc, out, err = self.run_main(*args, "--adapters", self.path("empty.inc"))
        self.assertEqual((rc, out), (2, ""))
        self.assertIn("no CFM_ADAPT rows", err)

    def test_emit_callback_params(self):
        write_file(os.path.join(self.dir.name, "hdr", "Foo", "include", "Foo", "Foo.h"), "int Bar(int a, void (*cb)(void));\n")
        rc, out, err = self.run_main("--emit-callback-params", self.path("cb.inc"), "--headers", self.path("hdr"))
        self.assertEqual((rc, out, err), (0, "", ""))
        with open(self.path("cb.inc")) as fh:
            self.assertIn('{ "Bar", 0x2u },\n', fh.read())

    def test_a_header_file_is_a_root(self):
        write_file(self.path("one.h"), "int Bar(int a, void (*cb)(void));\n")
        rc, out, err = self.run_main("--emit-callback-params", self.path("cb.inc"), "--headers", self.path("one.h"))
        self.assertEqual((rc, out, err), (0, "", ""))
        rc, out, err = self.run_main("--emit-callback-params", self.path("cb.inc"), "--headers", self.path("one.c"))
        self.assertEqual(rc, 2)

    def test_emit_upp_names(self):
        rc, out, err = self.run_main("--emit-upp-names", self.path("upp.inc"), "--headers", self.path("hdr"))
        self.assertEqual((rc, out), (0, ""))
        with open(self.path("upp.inc")) as fh:
            self.assertEqual(fh.read(), '"NewFooUPP",\n')

    def test_bad_inputs_fail_loudly(self):
        base = ["--manifest", self.path("m.tsv"), "--imports", self.path("imports.tsv")]
        os.makedirs(self.path("empty"))
        os.makedirs(self.path("plain", "include", "P"))
        write_file(self.path("plain", "include", "P", "P.h"), "int Plain(int a);\n")
        for what, args in (("missing header root", base + ["--headers", self.path("nowhere")]),
                           ("no headers", base), ("empty header root", base + ["--headers", self.path("empty")]),
                           ("missing manifest", ["--manifest", self.path("nowhere"), "--imports", self.path("imports.tsv"),
                                                 "--headers", self.path("hdr")]),
                           ("no upp names", ["--emit-upp-names", self.path("x.inc"), "--headers", self.path("plain")])):
            rc, out, err = self.run_main(*args)
            self.assertEqual((rc, out, "coverage.py:" in err), (2, "", True), what)
        self.assertFalse(os.path.exists(self.path("x.inc")))
        write_file(self.path("keep.inc"), '"Old",\n')
        self.run_main("--emit-upp-names", self.path("keep.inc"), "--headers", self.path("plain"))
        with open(self.path("keep.inc")) as fh:
            self.assertEqual(fh.read(), '"Old",\n')
        write_file(self.path("again.tsv"), tsv(row("a.pef", "CarbonLib", "Foo")))
        rc, out, err = self.run_main(*base, "--imports", self.path("again.tsv"), "--headers", self.path("hdr"))
        self.assertEqual((rc, out, "a.pef" in err), (2, "", True))
        for top in ("0", "-1", "x"):
            self.assertEqual(self.run_main(*base, "--headers", self.path("hdr"), "--top", top)[0], 2, top)


if __name__ == "__main__":
    unittest.main()
