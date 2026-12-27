#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers
"""stubgen ingest: .tbd reading, symbol kinds, the G-17 kinds TSV and what must fail loudly. Exit 77 without PyYAML."""
import json
import os
import shutil
import subprocess
import sys
import tempfile

try:
    import yaml  # noqa: F401
except ImportError:
    sys.exit(77)

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(root, "tools", "stubgen"))
import classify  # noqa: E402
import stubgen  # noqa: E402
from tbd import Fail  # noqa: E402

TBD = """--- !tapi-tbd
tbd-version:     4
targets:         [ x86_64-macos, arm64-macos ]
install-name:    '/System/Library/PrivateFrameworks/Synth.framework/Versions/A/Synth'
current-version: 12.5
compatibility-version: 1
exports:
  - targets:         [ x86_64-macos, arm64-macos ]
    symbols:         [ _synthFunction, '$ld$hide$os10.5$_synthFunction', '$ld$previous$/x$1$1.0$$_kSynthKey', _kSynthKey, _kSynthFlag ]
    weak-symbols:    [ _synthWeak ]
    objc-classes:    [ Foo, Bar, Baz, Qux, Quux, Lost ]
%s...
"""
HEAD = "# probe: G-17\n# columns: library\ttbd_name\tkind\tsuperclass\tother_image\tdocument\n"
LIBS = "# columns: library\tpath\tstate\tnames\n"


def tbd_ingest(extra="", kinds=None, libs="Synth.dylib\t/x\tcomplete\t9\n", text=TBD):
    with tempfile.TemporaryDirectory() as d:
        path = os.path.join(d, "Synth.tbd")
        open(path, "w").write(text % extra)
        if kinds:
            open(os.path.join(d, "k.tsv"), "w").write(kinds)
            if libs is not None:
                open(os.path.join(d, "k.libs.tsv"), "w").write(LIBS + libs)
        return stubgen.ingest(path, None if kinds is None else os.path.join(d, "k.tsv"))


def fails(want, *args, **kw):
    try:
        tbd_ingest(*args, **kw)
    except Fail as e:
        assert want in str(e), e
        return
    raise AssertionError("no failure for " + want)


FAKE_DEMANGLE = """#!/bin/sh
while read -r l; do
	case "$l" in
	*yySi_SdtF) echo "Synth.f(Swift.Int, Swift.Double) -> ()" ;;
	*) echo "$l" ;;
	esac
done
"""
SWIFT = "_$s5Synth1fyySi_SdtF, _$s5Synth3FooVMn, _$s5Synth1fyySi_SdtFTu, _$s5Synth1fyySi_SdtFTQ0_"


def swift_ingest(demangler, json_dir=None, names=SWIFT):
    """ingest with PATH holding only a swift-demangle stub (or nothing)."""
    with tempfile.TemporaryDirectory() as bindir, tempfile.TemporaryDirectory() as d:
        if demangler:
            exe = os.path.join(bindir, "swift-demangle")
            open(exe, "w").write(FAKE_DEMANGLE)
            os.chmod(exe, 0o755)
        path = os.path.join(d, "Synth.tbd")
        open(path, "w").write((TBD % "").replace("_kSynthKey,", names + ","))
        saved, os.environ["PATH"] = os.environ["PATH"], bindir
        try:
            return stubgen.ingest(path, None, json_dir)
        finally:
            os.environ["PATH"] = saved


def main():
    j = tbd_ingest()
    assert j["current_version"] == "12.5" and j["compat_version"] == "1", j  # versions stay strings
    assert j["functions"] == ["_synthFunction", "_synthWeak"] and j["weak"] == ["_synthWeak"]
    assert j["strings"] == ["_kSynthFlag", "_kSynthKey"] and j["doubtful"] == ["_kSynthFlag"], j
    assert j["ld_directives_dropped"] == 2 and j["probe"] == {}
    assert [c["superclass"] for c in j["classes"]] == ["NSObject"] * 6

    j = tbd_ingest(text=TBD.replace("_kSynthKey,", "_SynthVersionNumber, _SynthVersionString, _AMSupportGetLibraryVersionString,"))
    assert j["version_numbers"] == ["_SynthVersionNumber"] and j["version_strings"] == ["_SynthVersionString"], j
    assert "_SynthVersionNumber" not in j["functions"] + j["pointers"] + j["strings"], j
    assert "_AMSupportGetLibraryVersionString" in j["functions"], j

    # Swift names: async pointer records are pointer data, other data is a 64-byte blob, functions (and resume parts) keep an argspec
    j = swift_ingest(True)
    assert j["pointers"] == ["_$s5Synth1fyySi_SdtFTu"] and j["zero_blobs"] == ["_$s5Synth3FooVMn"], j
    assert j["swift_argspecs"] == [["_$s5Synth1fyySi_SdtF", "id"], ["_$s5Synth1fyySi_SdtFTQ0_", ""]], j
    text = stubgen.dump_json(j)
    assert '["z", "_$s5Synth3FooVMn"]' in text and '["a", "_$s5Synth1fyySi_SdtF", "id"]' in text, text
    assert swift_ingest(True, names="_synthFunction")["swift_argspecs"] == []
    # without swift-demangle the committed json must already carry every argspec
    with tempfile.TemporaryDirectory() as jd:
        open(os.path.join(jd, "Synth.jsonl"), "w").write(stubgen.dump_json(j))
        assert swift_ingest(False, jd)["swift_argspecs"] == j["swift_argspecs"]
        try:
            swift_ingest(False, jd, names=SWIFT + ", _$s5Synth1gyyF")
        except Fail as e:
            assert "swift-demangle is not on PATH" in str(e) and "_$s5Synth1gyyF" in str(e), e
        else:
            raise AssertionError("no failure for a Swift name without an argspec")
    try:
        swift_ingest(False)
    except Fail as e:
        assert "swift-demangle is not on PATH" in str(e), e
    else:
        raise AssertionError("no failure without swift-demangle")
    assert classify.classify("_$s5Synth1fyyF", "Synth") == ("func", False) and classify.classify("$S5Synth3FooVMn", "Synth") == ("blob", False)
    try:
        classify.classify("_$s3Mod1xXX", "Synth")
    except Fail as e:
        assert "swiftkind cannot place" in str(e), e
    else:
        raise AssertionError("an unknown Swift kind passed")

    fails("thread-local-symbols", extra="    thread-local-symbols: [ _tls ]\n")
    fails("documents", text=TBD + "--- !tapi-tbd\ntbd-version: 4\n...\n")
    fails("unsupported YAML tag", text=TBD.replace("!tapi-tbd", "!tapi-tbd-v3"))
    fails("reexported-libraries", text=TBD.replace("exports:", "reexported-libraries:\n  - libraries: [ /usr/lib/libz.dylib ]\nexports:"))
    fails("tbd-version 3", text=TBD.replace("version:     4", "version:     3"))

    # <Framework>VersionNumber is a zero double, <Framework>VersionString an empty char array; a name merely ending
    # in Version, or another library's stamp, is a function
    assert classify.classify("_SynthVersionNumber", "Synth") == ("vnum", False)
    assert classify.classify("_SynthVersionString", "Synth") == ("vstr", False)
    assert classify.classify("_HIDVersionNumber", "HID") == ("vnum", False)
    assert classify.classify("_AMSupportGetLibraryVersionString", "HID") == ("func", False)
    assert classify.classify("_AMSupportGetLibraryVersionString", "AMSupport") == ("func", False)
    assert classify.classify("_HIDVersionNumber", "Synth")[0] == "func"
    assert classify.classify("_fooVersionNumber", "Foo")[0] == "func" and classify.classify("_FooVersion", "Foo") == ("func", True)
    assert classify.classify("_kFooKey", "Foo") == ("string", False) and classify.classify("_gFoo", "Foo") == ("ptr", False)
    assert classify.classify("_FooSetKey", "Foo")[0] == "func" and classify.classify("_FooFlag", "Foo") == ("func", True)
    # a leading verb makes a name ending in Key a function, doubtful (AMFI's Copy...SigningKey); data names stay data
    assert classify.classify("_AMFICopySwiftPlaygroundsSigningKey", "AMFI") == ("func", True)
    assert classify.classify("_CopySigningKey", "Foo") == ("func", True) and classify.classify("_FOOGetSigningKey", "Foo") == ("func", True)
    assert classify.classify("_FOOCopyContextKey", "Foo") == ("func", True) and classify.classify("_FooSigningKey", "Foo") == ("string", False)
    assert classify.classify("_SMCopyEngineFileCopierErrorDomain", "Foo") == ("string", False)
    assert classify.classify("_GKSetMatchRequestRecipientsNotification", "Foo") == ("string", False)
    # code under a data name is doubtful, whatever the data kind
    for kind in ("string", "ptr", "vnum", "vstr"):
        assert classify.apply_probe_kind(kind, False, "exec-mapped") == (kind, True), kind
    assert classify.apply_probe_kind("func", False, "exec-mapped") == ("func", False)

    # kinds: columns are read by name; `.dylib` is dropped from the library name; the superclass cases
    rows = [("Synth.dylib", "_synthFunction", "data-ro", "", "", ""),
            ("Synth.dylib", "_kSynthKey", "data-ro", "", "", ""),
            ("Synth.dylib", "_kSynthFlag", "data-ro", "", "/usr/lib/libother.dylib", "secondary"),
            ("Synth.dylib", "_OBJC_CLASS_$_Foo", "class", "-", "", ""),
            ("Synth.dylib", "_OBJC_CLASS_$_Bar", "class", "Foo", "", ""),
            ("Synth.dylib", "_OBJC_CLASS_$_Baz", "class", "NSProxy", "", ""),
            ("Synth.dylib", "_OBJC_CLASS_$_Qux", "class", "NSView", "", ""),
            ("Synth.dylib", "_OBJC_CLASS_$_Quux", "class", "", "", ""),
            ("Synth.dylib", "_OBJC_CLASS_$_Lost", "missing", "", "", ""),
            ("Other.dylib", "_synthWeak", "missing", "", "", "")]

    def tsv(rows):
        return HEAD + "".join("\t".join(r) + "\n" for r in rows)

    j = tbd_ingest(kinds=tsv(rows))
    p = j["probe"]
    assert j["pointers"] == ["_synthFunction"] and j["strings"] == ["_kSynthFlag", "_kSynthKey"], j
    assert j["doubtful"] == ["_kSynthFlag"], j  # a data-ro hit keeps CFSTR and does not clear doubtful
    assert p["not_judged"] == ["_synthWeak"] and p["missing"] == ["_OBJC_CLASS_$_Lost"] and p["secondary"] == ["_kSynthFlag"], p
    assert p["other_image"] == [["_kSynthFlag", "/usr/lib/libother.dylib"]], p
    assert {c["name"]: c["superclass"] for c in j["classes"]} == {
        "Foo": None, "Bar": "Foo", "Baz": "NSObject", "Qux": "NSObject", "Quux": "NSObject", "Lost": "NSObject"}
    assert p["superclass_fallback"] == [["Baz", "NSProxy"], ["Quux", ""], ["Qux", "NSView"]], p
    r2 = rows[:1] + [("Synth", "_kSynthKey", "data-rw", "", "", ""), ("Synth", "_synthWeak", "missing", "", "", ""),
                     ("Synth", "_kSynthFlag", "exec-mapped", "", "", "")]
    j = tbd_ingest(kinds=tsv(r2))
    assert j["doubtful"] == ["_kSynthFlag", "_kSynthKey"] and j["probe"]["missing"] == ["_synthWeak"], j
    j = tbd_ingest(kinds=tsv(rows), libs="Synth\t/x\tpartial:rows-not-run\t9\n")
    assert j["probe"]["state"] == "partial:rows-not-run" and j["functions"] == ["_synthFunction", "_synthWeak"] and j["probe"]["not_judged"] == [], j
    j = tbd_ingest(kinds=HEAD.replace("library\ttbd_name\tkind", "kind\ttbd_name\tlibrary")
                   + "data-rw\t_synthFunction\tSynth.dylib\t\t\t\n")
    assert j["pointers"] == ["_synthFunction"], j

    fails("thread-local", kinds=tsv([("Synth", "_x", "thread-local", "", "", "")]))
    fails("unknown kind", kinds=tsv([("Synth", "_x", "unknown", "", "", "")]))
    fails("no '# columns:' line", kinds="library\ttbd_name\tkind\n")
    fails("needs this file", kinds=tsv([]), libs=None)
    fails("needs this file", kinds="")  # no kinds file at all
    # the json is JSON Lines (a header, then one symbol or class per line), reads back unchanged, and every prefix parses
    j = tbd_ingest(text=TBD.replace("objc-classes:    [ Foo", "objc-ivars:      [ Foo.x ]\n    objc-classes:    [ Foo"))
    text = stubgen.dump_json(j)
    lines = text.splitlines()
    assert '["f", "_synthFunction"]' in lines and '["c", "Foo", "NSObject", ["x"]]' in lines, text
    assert json.loads(lines[0])["name"] == "Synth" and "functions" not in json.loads(lines[0]), lines[0]
    with tempfile.TemporaryDirectory() as d:
        path = os.path.join(d, "Synth.jsonl")
        open(path, "w").write(text)
        assert stubgen.load_json(path) == j and stubgen.dump_json(stubgen.load_json(path)) == text
        open(path, "w").write("\n".join(lines[:4]) + "\n")
        assert stubgen.load_json(path)["functions"] == ["_synthFunction", "_synthWeak"]
        # ingest writes the .jsonl and gen reads it back
        open(os.path.join(d, "Synth.tbd"), "w").write(TBD % "")
        r = subprocess.run([sys.executable, "-I", os.path.join(root, "tools", "stubgen", "stubgen.py"), "ingest", "--tbd",
                            os.path.join(d, "Synth.tbd"), "--root", d, "--json-dir", d], capture_output=True, text=True)
        assert r.returncode == 0 and stubgen.load_json(os.path.join(d, "Synth.jsonl"))["name"] == "Synth", r

    # a framework whose target or install name another CMake file under src/ defines is refused
    tool = os.path.join(root, "tools", "stubgen", "stubgen.py")
    j = tbd_ingest()
    with tempfile.TemporaryDirectory() as d:
        def cmake(rel, text):
            os.makedirs(os.path.join(d, os.path.dirname(rel)), exist_ok=True)
            open(os.path.join(d, rel), "w").write(text)

        def guard(**kw):
            try:
                stubgen.guard(j, d, d, kw.get("allow", False))
            except Fail as e:
                return str(e)

        # its own out_dir is refused too unless a committed json owns it
        cmake("src/private-frameworks/Synth/CMakeLists.txt", "add_framework(Synth\n)\n")
        assert "no committed json owns it" in guard() and "target Synth already defined" in guard()
        open(os.path.join(d, "Synth.jsonl"), "w").write(stubgen.dump_json(j))
        assert guard() is None
        os.remove(os.path.join(d, "Synth.jsonl"))
        # an existing json of another framework does not own this out_dir
        open(os.path.join(d, "Other.jsonl"), "w").write(stubgen.dump_json(dict(j, out_dir="src/other-owned")))
        assert "no committed json owns it" in guard()
        os.remove(os.path.join(d, "Other.jsonl"))
        shutil.rmtree(os.path.join(d, "src", "private-frameworks"))
        # every definition form is seen, a CMake comment is not
        for form in ("add_darling_static_library", "add_darling_library", "add_darling_object_library",
                     "add_darling_bundle", "add_darling_swift_library", "add_darling_executable", "add_framework",
                     "add_circular", "add_library", "darling_ppc_framework"):
            cmake("src/other/CMakeLists.txt", "%s(Synth\n)\n" % form)
            assert "src/other/CMakeLists.txt" in guard(), form
        cmake("src/other/CMakeLists.txt", "# add_library(Synth)\nadd_library(Synthetic)\nadd_darling_library(Synth)  # x\n")
        assert "target Synth already defined" in guard()
        cmake("src/other/CMakeLists.txt", "# add_library(Synth)\n# set(X \"%s\")\n" % j["install_name"])
        assert guard() is None
        cmake("src/other/CMakeLists.txt", "add_darling_static_library(Synth\n)\n")
        cmake("src/elsewhere/CMakeLists.txt", 'set(DYLIB_INSTALL_NAME "%s")\n' % j["install_name"])
        got = stubgen.foreign_collisions(j, d, d)
        assert len(got) == 2 and any("target Synth" in g for g in got) and any("install name" in g for g in got), got
        assert "src/other/CMakeLists.txt" in guard()
        # unpopulated submodules hide targets: loud unless allowed
        shutil.rmtree(os.path.join(d, "src", "other"))
        shutil.rmtree(os.path.join(d, "src", "elsewhere"))
        open(os.path.join(d, ".gitmodules"), "w").write('[submodule "x"]\n\tpath = src/external/x\n\turl = ../x.git\n'
                                                       '[submodule "y"]\n\tpath = src/external/y\n\turl = ../y.git\n')
        os.makedirs(os.path.join(d, "src", "external", "x"))
        cmake("src/external/y/CMakeLists.txt", "project(y)\n")
        assert stubgen.unpopulated(d) == ["src/external/x"]
        assert "src/external/x" in guard() and "src/external/y" not in guard()
        assert guard(allow=True) is None
    # the real tree: src/MobileKeyBag defines a static target of that name
    mkb = dict(j, name="MobileKeyBag", out_dir="src/private-frameworks/MobileKeyBag")
    assert any("target MobileKeyBag already defined in src/MobileKeyBag" in g
               for g in stubgen.foreign_collisions(mkb, root, os.path.join(root, "tools", "stubgen")))

    def run(*args):
        return subprocess.run([sys.executable, "-I", tool, *args], capture_output=True, text=True)

    def snapshot(top):
        return sorted((os.path.join(dp, n), os.stat(os.path.join(dp, n)).st_mtime_ns)
                      for dp, _, ns in os.walk(top) for n in ns)

    # an out_dir the tree already has, hand-written (src/private-frameworks/CoreSymbolication): ingest and gen fail and write nothing
    with tempfile.TemporaryDirectory() as d:
        before = snapshot(os.path.join(root, "src", "private-frameworks", "CoreSymbolication"))
        assert before
        open(os.path.join(d, "CoreSymbolication.tbd"), "w").write(TBD.replace("Synth", "CoreSymbolication") % "")
        os.makedirs(os.path.join(d, "json"))
        r = run("ingest", "--tbd", os.path.join(d, "CoreSymbolication.tbd"), "--json-dir", os.path.join(d, "json"),
                "--allow-unpopulated")
        assert r.returncode == 2 and "no committed json owns it" in r.stderr, r
        assert os.listdir(os.path.join(d, "json")) == []
        assert snapshot(os.path.join(root, "src", "private-frameworks", "CoreSymbolication")) == before
        # gen from a json of its own: the tree it would write into holds files stubgen does not generate
        cs = tbd_ingest(text=TBD.replace("Synth", "CoreSymbolication"))
        open(os.path.join(d, "json", "CoreSymbolication.jsonl"), "w").write(stubgen.dump_json(cs))
        copy = os.path.join(d, "tree")
        shutil.copytree(os.path.join(root, "src", "private-frameworks", "CoreSymbolication"),
                        os.path.join(copy, "src", "private-frameworks", "CoreSymbolication"))
        before = snapshot(copy)
        r = run("gen", "CoreSymbolication", "--root", copy, "--json-dir", os.path.join(d, "json"), "--allow-unpopulated")
        assert r.returncode == 2 and "holds files stubgen does not generate" in r.stderr, r
        assert snapshot(copy) == before
    # gen refuses a foreign target before writing anything
    with tempfile.TemporaryDirectory() as d:
        stub = dict(mkb, kind="dylib", register={}, functions=[], pointers=[], strings=[], classes=[], weak=[])
        open(os.path.join(d, "MobileKeyBag.jsonl"), "w").write(stubgen.dump_json(stub))
        os.makedirs(os.path.join(d, "src", "MobileKeyBag"))
        open(os.path.join(d, "src", "MobileKeyBag", "CMakeLists.txt"), "w").write("add_darling_static_library(MobileKeyBag)\n")
        r = run("gen", "MobileKeyBag", "--root", d, "--json-dir", d)
        assert r.returncode == 2 and "already defined" in r.stderr, r
        assert not os.path.exists(os.path.join(d, stub["out_dir"])), "gen wrote files"
    print("PASS")


main()
