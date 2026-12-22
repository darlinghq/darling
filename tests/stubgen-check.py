#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers
"""Generated stubgen sources equal what the committed json regenerates; the emitter's weak and class output."""
import json
import os
import subprocess
import sys
import tempfile

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
tool = os.path.join(root, "tools", "stubgen")
sys.dont_write_bytecode = True
sys.path.insert(0, tool)
import emit  # noqa: E402
from tbd import Fail  # noqa: E402


def check(check_root, json_dir):
    return subprocess.run([sys.executable, "-I", os.path.join(tool, "stubgen.py"), "check", "--root", check_root,
                           "--json-dir", json_dir], capture_output=True, text=True)


def cls(name, sup, ivars=()):
    return {"name": name, "superclass": sup, "ivars": list(ivars)}


def main():
    r = check(root, tool)  # the committed frameworks, if any
    assert r.returncode == 0, r.stderr
    line = "darling_add_unit(pfw-Synth Synth)"
    j = {"name": "Synth", "kind": "framework", "parent": None, "framework_version": "A", "install_name": "/x",
         "out_dir": "src/private-frameworks/Synth", "current_version": "1", "compat_version": "1",
         "register": {"file": "reg.txt", "line": line},
         "functions": ["_a", "_w"], "pointers": ["_p"], "strings": ["_kS"],
         "version_numbers": ["_SVersionNumber"], "version_strings": ["_SVersionString"], "weak": ["_w", "_p"], "classes": []}

    # a generated tree checks clean; the register line must be a whole uncommented line of its file
    with tempfile.TemporaryDirectory() as d:
        os.makedirs(os.path.join(d, "json"))
        json.dump(j, open(os.path.join(d, "json", "Synth.json"), "w"))
        for rel, content in emit.generate(j).items():
            os.makedirs(os.path.dirname(os.path.join(d, rel)), exist_ok=True)
            open(os.path.join(d, rel), "w").write(content)
        for text, ok in (("%s\n" % line, True), ("#%s\n" % line, False), ("# x\n  # %s\n" % line, False),
                         ("%s)\n" % line, False)):
            open(os.path.join(d, "reg.txt"), "w").write(text)
            r = check(d, os.path.join(d, "json"))
            assert (r.returncode == 0) == ok, (text, r.stderr)
            assert ok or "lacks" in r.stderr, r.stderr

    j["out_dir"] = "o"
    files = emit.generate(j)
    assert '__attribute__((weak)) DARLING_STUB_FUNCTION(stub_f0001, "_w", "")' in files["o/src/Functions.c"]
    assert '\nDARLING_STUB_FUNCTION(stub_f0000' in files["o/src/Functions.c"]
    assert '__attribute__((weak)) void *stub_p0000' in files["o/src/Data.c"]
    assert "const CFStringRef stub_s0000" in files["o/src/Data.c"] and "weak)) const" not in files["o/src/Data.c"]

    data = files["o/src/Data.c"]
    assert 'const double stub_n0000 __asm__("_SVersionNumber") = 0;' in data, data
    assert 'const unsigned char stub_v0000[] __asm__("_SVersionString") = "";' in data, data
    assert '"SVersionNumber",' in emit.presence_source(j) and '"SVersionString",' in emit.presence_source(j)
    del j["version_numbers"], j["version_strings"]  # jsons written before the rule still generate
    assert "stub_n0000" not in emit.generate(j)["o/src/Data.c"]

    # a superclass of the same framework comes first, whatever the name order; the rest keeps its order
    j["classes"] = [cls("A", "C"), cls("B", "NSObject"), cls("C", "B", ["x"]), cls("D", "A")]
    src = emit.generate(j)["o/src/Classes.m"]
    order = [src.index("@interface " + n) for n in "BCAD"]
    assert order == sorted(order), src
    assert "@interface D : A" in src and "@interface C : B {\n\tid x;\n}" in src
    for bad, why in (([cls("A", "B"), cls("B", "A")], "cycle"), ([cls("A", None)], "root class")):
        j["classes"] = bad
        try:
            emit.generate(j)
        except Fail as e:
            assert why in str(e), e
        else:
            raise AssertionError(why)
    print("PASS")


main()
