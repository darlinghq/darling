#!/usr/bin/env python3
"""Tests of tools/ci/subrepo_ci.py: cache keys change with exactly their inputs, and merging slices keeps them intact.

usage: tests/subrepo-ci.py
"""
import json
import os
import stat
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools", "ci"))
import subrepo_ci as ci  # noqa: E402

CFG = {
    "schema": 1, "salt": "1", "global_paths": ["cmake"], "cmake_args": ["-DX=1"],
    "units": {
        "sys": {"pseudo": True, "arches": ["a", "b"], "paths": ["core"]},
        "tool": {"arches": ["host"], "darwin": False, "paths": ["host"]},
        "leaf": {"arches": ["a", "b"], "hard": ["sys"], "paths": ["leaf"]},
        "other": {"arches": ["a", "b"], "hard": ["sys"], "paths": ["other"]},
    },
}

# A stand-in for lipo: a "Mach-O" is the magic number plus an architecture name; a "fat" file joins them.
FAKE_LIPO = """#!/usr/bin/env python3
import sys
a = sys.argv[1:]
M = b"\\xcf\\xfa\\xed\\xfe"
def arch(p): return open(p, "rb").read()[4:].split(b"|")[0].decode()
if a[0] == "-create":
    out = a[a.index("-output") + 1]
    open(out, "wb").write(b"\\xca\\xfe\\xba\\xbe" + b"".join(open(p, "rb").read() + b"\\n" for p in a[1:a.index("-output")]))
elif a[0] == "-archs":
    d = open(a[1], "rb").read()
    print(" ".join(x[4:].split(b"|")[0].decode() for x in d[4:].split(b"\\n") if x) if d[:4] == b"\\xca\\xfe\\xba\\xbe" else arch(a[1]))
elif a[0] == "-thin":
    d = open(a[2], "rb").read()
    out = a[a.index("-output") + 1]
    [open(out, "wb").write(x) for x in d[4:].split(b"\\n") if x[4:].split(b"|")[0].decode() == a[1]]
"""


def git(*args, cwd):
    subprocess.run(["git", *args], cwd=cwd, check=True, capture_output=True)


class Keys(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.old = os.getcwd()
        os.chdir(self.tmp.name)
        git("init", "-q", cwd=".")
        for d in ("core", "host", "leaf", "other", "cmake", "tools/ci"):
            os.makedirs(d)
            open(d + "/f", "w").write("1")
        open("tools/ci/subrepo_ci.py", "w").write("1")
        self.commit()

    def tearDown(self):
        os.chdir(self.old)
        self.tmp.cleanup()

    def commit(self):
        git("add", "-A", cwd=".")
        git("-c", "user.name=t", "-c", "user.email=t@example.invalid", "commit", "-qm", "x", "--allow-empty", cwd=".")

    def key(self, unit, arch, env="e"):
        return ci.unit_key(CFG, unit, arch, env)["key"]

    def test_change_reaches_exactly_the_dependents(self):
        before = {u: self.key(u, "a") for u in ("leaf", "other", "tool")}
        open("core/f", "w").write("2")
        self.commit()
        after = {u: self.key(u, "a") for u in ("leaf", "other", "tool")}
        self.assertNotEqual(before["leaf"], after["leaf"])
        self.assertNotEqual(before["other"], after["other"])
        self.assertEqual(before["tool"], after["tool"])
        open("leaf/f", "w").write("2")
        self.commit()
        self.assertNotEqual(after["leaf"], self.key("leaf", "a"))
        self.assertEqual(after["other"], self.key("other", "a"))

    def test_arch_environment_and_flags_are_inputs(self):
        self.assertNotEqual(self.key("leaf", "a"), self.key("leaf", "b"))
        self.assertNotEqual(self.key("leaf", "a"), self.key("leaf", "a", env="f"))
        self.assertEqual(self.key("tool", "a"), self.key("tool", "b"))
        old = list(CFG["cmake_args"])
        CFG["cmake_args"] = ["-DX=2"]
        try:
            self.assertNotEqual(self.key("leaf", "a"), ci.unit_key(dict(CFG, cmake_args=old), "leaf", "a", "e")["key"])
        finally:
            CFG["cmake_args"] = old

    def test_tool_and_unit_definition_are_inputs(self):
        before = self.key("leaf", "a")
        open("tools/ci/subrepo_ci.py", "w").write("2")
        self.commit()
        self.assertNotEqual(before, self.key("leaf", "a"))
        before = self.key("leaf", "a")
        CFG["units"]["leaf"]["ninja_targets"] = ["x"]
        try:
            self.assertNotEqual(before, self.key("leaf", "a"))
        finally:
            del CFG["units"]["leaf"]["ninja_targets"]

    def test_global_paths_invalidate_darwin_units_only(self):
        before = (self.key("leaf", "a"), self.key("tool", "a"))
        open("cmake/f", "w").write("2")
        self.commit()
        self.assertNotEqual(before[0], self.key("leaf", "a"))
        self.assertEqual(before[1], self.key("tool", "a"))


class Merge(unittest.TestCase):
    def tree(self, root, arch, extra=None):
        os.makedirs(root + "/bin")
        open(root + "/bin/prog", "wb").write(b"\xcf\xfa\xed\xfe" + arch.encode() + b"|code")
        open(root + "/share", "w").write("same")
        for name, text in (extra or {}).items():
            open(root + "/" + name, "w").write(text)
        os.symlink("share", root + "/link")

    def merge(self, extra_a=None, extra_b=None):
        tmp = tempfile.mkdtemp()
        lipo = tmp + "/lipo"
        open(lipo, "w").write(FAKE_LIPO)
        os.chmod(lipo, os.stat(lipo).st_mode | stat.S_IXUSR)
        self.tree(tmp + "/a", "x86_64", extra_a)
        self.tree(tmp + "/b", "arm64", extra_b)
        return tmp, subprocess.run([sys.executable, ci.__file__, "merge", "--lipo", lipo, "--out", tmp + "/out",
                                    tmp + "/a", tmp + "/b"], capture_output=True, text=True)

    def test_macho_is_joined_and_other_files_are_kept(self):
        tmp, r = self.merge()
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertTrue(open(tmp + "/out/bin/prog", "rb").read().startswith(b"\xca\xfe\xba\xbe"))
        self.assertEqual(os.readlink(tmp + "/out/link"), "share")

    def test_output_holds_only_the_merged_files(self):
        tmp, r = self.merge()
        self.assertEqual(r.returncode, 0, r.stderr)
        found = sorted(os.path.relpath(os.path.join(d, f), tmp + "/out") for d, _, fs in os.walk(tmp + "/out") for f in fs)
        self.assertEqual(found, ["bin/prog", "link", "share"])

    def test_symlinked_directory_is_kept(self):
        tmp = tempfile.mkdtemp()
        lipo = tmp + "/lipo"
        open(lipo, "w").write(FAKE_LIPO)
        for t in ("a", "b"):
            os.makedirs(tmp + "/" + t + "/real")
            os.symlink("real", tmp + "/" + t + "/dirlink")
            open(tmp + "/" + t + "/real/f", "w").write("same")
        r = subprocess.run([sys.executable, ci.__file__, "merge", "--lipo", lipo, "--out", tmp + "/out", tmp + "/a", tmp + "/b"],
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(os.readlink(tmp + "/out/dirlink"), "real")

    def test_files_that_differ_between_slices_fail(self):
        _, r = self.merge({"conf": "1"}, {"conf": "2"})
        self.assertNotEqual(r.returncode, 0)
        self.assertIn("conf", r.stderr)

    def test_file_of_one_slice_is_kept(self):
        tmp, r = self.merge({"only-a": "1"})
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertTrue(os.path.exists(tmp + "/out/only-a"))


if __name__ == "__main__":
    unittest.main()
