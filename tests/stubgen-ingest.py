#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers
"""stubgen ingest: .tbd reading, symbol kinds, the G-17 kinds TSV and what must fail loudly. Exit 77 without PyYAML."""
import os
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

    fails("thread-local-symbols", extra="    thread-local-symbols: [ _tls ]\n")
    fails("Swift names need tools/stubgen/swiftkind.py", text=TBD.replace("_kSynthKey,", "_$s5Synth3FooCMa,"))
    fails("Swift names", text=TBD.replace("_kSynthKey,", "_$S5Synth3FooCMa,"))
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
    print("PASS")


main()
