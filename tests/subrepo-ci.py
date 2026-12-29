#!/usr/bin/env python3
"""Tests of tools/ci/subrepo_ci.py: cache keys change with exactly their inputs, and merging slices keeps them intact.

usage: tests/subrepo-ci.py
"""
import argparse
import json
import os
import re
import stat
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools", "ci"))
import subrepo_ci as ci  # noqa: E402

CFG = {
    "schema": 1, "salt": "1", "pack_version": "1", "global_paths": ["cmake"], "cmake_args": ["-DX=1"],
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
    parts = []
    for p in a[1:a.index("-output")]:
        d = open(p, "rb").read()
        parts += [x for x in d[4:].split(b"\\n") if x] if d[:4] == b"\\xca\\xfe\\xba\\xbe" else [d]
    open(out, "wb").write(b"\\xca\\xfe\\xba\\xbe" + b"".join(x + b"\\n" for x in parts))
elif a[0] == "-archs":
    d = open(a[1], "rb").read()
    print(" ".join(x[4:].split(b"|")[0].decode() for x in d[4:].split(b"\\n") if x) if d[:4] == b"\\xca\\xfe\\xba\\xbe" else arch(a[1]))
elif a[0] == "-thin":
    d = open(a[2], "rb").read()
    out = a[a.index("-output") + 1]
    if d[:4] == b"\\xca\\xfe\\xba\\xbe":
        [open(out, "wb").write(x) for x in d[4:].split(b"\\n") if x[4:].split(b"|")[0].decode() == a[1]]
    else:
        open(out, "wb").write(d)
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

    def test_pack_version_and_unit_definition_are_inputs(self):
        before = self.key("leaf", "a")
        CFG["pack_version"] = "2"
        try:
            self.assertNotEqual(before, self.key("leaf", "a"))
        finally:
            CFG["pack_version"] = "1"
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


class Expand(unittest.TestCase):
    def test_a_unit_with_a_dir_gets_the_usual_fields(self):
        u = ci.expand_unit("less", {"dir": "src/external/less", "extra_paths": ["src/external/pcre"]})
        self.assertEqual(u["paths"], ["src/external/less", "src/external/pcre"])
        self.assertEqual((u["mode"], u["cmake_unit"], u["dirs"]), ("unit", "less", ["src/external/less"]))
        self.assertEqual((u["arches"], u["hard"]), (["x86_64", "arm64"], ["sysroot", "toolchain"]))

    def test_a_directory_inside_a_submodule_is_keyed_by_the_submodule(self):
        u = ci.expand_unit("file", {"dir": "src/external/file/file", "path": "src/external/file"})
        self.assertEqual((u["paths"], u["dirs"]), (["src/external/file"], ["src/external/file/file"]))

    def test_explicit_fields_win(self):
        u = ci.expand_unit("d", {"dir": "d", "arches": ["arm64"]})
        self.assertEqual(u["arches"], ["arm64"])


class UnitsMatchCmake(unittest.TestCase):
    """units.json and frameworks.json on one side, the darling_add_unit() calls of the tree on the other"""
    ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")

    @classmethod
    def setUpClass(cls):
        cls.cfg = ci.load_units(os.path.join(cls.ROOT, "tools", "ci", "units.json"))
        cls.added = ci.added_units(cls.ROOT)

    def test_every_added_directory_is_in_a_key(self):
        keyed = {p for u in self.cfg["units"].values() if u.get("darwin", True) for p in u.get("paths", [])}
        added = {d for dirs in self.added.values() for d in dirs} - {"src/frameworks", "src/private-frameworks"}
        self.assertEqual([d for d in sorted(added) if not ci.inside(d, keyed)], [])
        self.assertLessEqual({"src/libmis", "tools/macfork"}, set(self.cfg["units"]["rest"]["paths"]))

    def test_both_units_of_the_core_have_its_directories_in_their_key(self):
        paths = self.cfg["units"]["sysroot"]["paths"]
        self.assertEqual(paths, self.cfg["units"]["core-install"]["paths"])
        self.assertEqual([d for d in sorted(self.added["core"]) if not ci.inside(d, paths)], [])

    def test_a_directory_without_a_unit_in_the_tables_is_in_the_key_of_the_rest(self):
        units = {"rest": {"paths": ["src/a"]}, "sysroot": {"cmake_unit": "core", "paths": ["src/c"]}, "fw-B": {"paths": ["src/fw/B"]}}
        ci.key_unlisted_dirs(units, {"core": {"src/c"}, "fw-B": {"src/fw/B"}, "new": {"src/fw/New"}, "": {"src/plain", "src/fw", "src/c/tests"}})
        self.assertEqual(units["rest"]["paths"], sorted(["src/a", "src/fw/New", "src/plain", *ci.UNIT_LISTS]))

    def test_a_change_in_the_unit_of_a_framework_does_not_build_the_rest_for_its_directory(self):
        rest = self.cfg["units"]["rest"]["paths"]
        units = {d for u in self.cfg["units"].values() if u.get("mode") == "unit" for d in u["dirs"] if "frameworks/" in d}
        self.assertGreater(len(units), 200)
        self.assertEqual([d for d in sorted(units) if ci.inside(d, rest)], [])

    def test_every_unit_of_directories_has_exactly_its_directories_added_under_its_name(self):
        for name, u in self.cfg["units"].items():
            if u.get("mode") == "unit" or u.get("leaf"):
                with self.subTest(unit=name):
                    self.assertEqual(sorted(self.added.get(u["cmake_unit"], ())), sorted(u["dirs"]))


class CompareDebs(unittest.TestCase):
    def test_the_slices_of_thin_and_fat_files_and_the_name_of_a_package(self):
        sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools", "ci"))
        import compare_debs
        fat = b"\xca\xfe\xba\xbe" + (2).to_bytes(4, "big") + (0x1000007).to_bytes(4, "big") + bytes(16) + (7).to_bytes(4, "big") + bytes(16)
        self.assertEqual(compare_debs.slices(fat), (7, 0x1000007))
        self.assertEqual(compare_debs.slices(b"\xcf\xfa\xed\xfe" + (0x100000c).to_bytes(4, "little") + bytes(8)), (0x100000c,))
        self.assertIsNone(compare_debs.slices(b"#!/bin/sh\n"))
        self.assertEqual(compare_debs.package("/d/darling-cli_0.1.20261202~resolute-1_all.deb"), "darling-cli_all.deb")


class DirsUnits(unittest.TestCase):
    def setUp(self):
        self.max_layers, ci.MAX_LAYERS = ci.MAX_LAYERS, 7  # a chain long enough to reach the cap

    def tearDown(self):
        ci.MAX_LAYERS = self.max_layers

    def cfg(self, n):
        """a chain u0 <- u1 <- ... of units of directories on the core unit, and the rest of the tree"""
        units = {"toolchain": {"arches": ["a"], "mode": "host-tools", "paths": []},
                 "sysroot": {"arches": ["a"], "mode": "buildtree", "cmake_unit": "core", "hard": ["toolchain"], "paths": []}}
        for i in range(n):
            units["u%d" % i] = ci.expand_dirs_unit("u%d" % i, {"dirs": ["d%d" % i], "deps": ["u%d" % (i - 1)] if i else []})
            units["u%d" % i]["arches"] = ["a"]
        units["rest"] = {"arches": ["a"], "paths": [], "rest": True, "hard": ["sysroot", "toolchain"]}
        for u in units.values():
            u.setdefault("hard", [])
        cfg = {"units": units}
        imported = [k for k, u in units.items() if u.get("mode") == "unit"]
        units["rest"]["hard"] = sorted(set(units["rest"]["hard"]) | set(imported))
        return cfg

    def test_layers_follow_the_chain_up_to_the_cap_and_the_rest_is_last(self):
        cfg = self.cfg(10)
        layers = [ci.layer_of(cfg, "u%d" % i) for i in range(10)]
        self.assertEqual(layers, [2, 3, 4, 5, 5, 5, 5, 5, 5, 5])
        self.assertEqual(ci.layer_of(cfg, "rest"), ci.MAX_LAYERS - 1)

    def test_a_job_restores_what_it_links_against_from_earlier_layers_only(self):
        cfg = self.cfg(10)
        self.assertEqual(ci.imported_closure(cfg, ["u2"]), {"toolchain", "sysroot", "u0", "u1"})
        # the units at the last layer build their neighbours, they do not restore them
        self.assertEqual(ci.imported_closure(cfg, ["u7"]), {"toolchain", "sysroot", "u0", "u1", "u2"})
        cfg["units"]["rest"]["imports_all"] = True
        cfg["units"]["rest"]["hard"] = ["sysroot", "toolchain"]
        self.assertEqual(ci.imported_closure(cfg, ["rest"]) & {"u%d" % i for i in range(10)}, {"u%d" % i for i in range(10)})

    def test_the_job_of_a_unit_exports_it_and_imports_its_closure(self):
        import contextlib
        import io
        cfg = self.cfg(3)
        cfg["cmake_args"] = []
        orig = ci.load_units
        ci.load_units = lambda _: cfg
        try:
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                ci.cmd_configure_args(type("A", (), {"units": None, "job_units": json.dumps(["u2"]), "arch": "a", "tools_dir": "/t"}))
        finally:
            ci.load_units = orig
        args = out.getvalue().split("\n")
        self.assertIn("-DDARLING_EXPORT_UNITS=u2", args)
        self.assertIn("-DDARLING_PREBUILT_UNITS=core;u0;u1", args)


class Shards(unittest.TestCase):
    CFG = {"shards": {"g": 3}, "units": {n: {"group": "g", "arches": ["a"], "hard": []} for n in "abcdefgh"}}
    COSTS = {"a": 12, "b": 9, "c": 6, "d": 3, "e": 3, "f": 2, "g": 1, "h": 1}

    def test_the_table_cuts_the_units_of_a_group_by_cost(self):
        table = ci.make_shard_table(self.CFG, self.COSTS)
        loads = sorted(sum(self.COSTS[u] for u in table if table[u] == k) for k in range(3))
        self.assertEqual(sum(loads), 37)
        self.assertLessEqual(loads[-1] - loads[0], 6)

    def test_the_shard_of_a_unit_does_not_depend_on_the_units_that_are_built(self):
        table = ci.make_shard_table(self.CFG, self.COSTS)
        everything = dict(ci.shards_of(self.CFG, "g", 0, list("abcdefgh"), table))
        one = dict(ci.shards_of(self.CFG, "g", 0, ["c"], table))
        self.assertEqual(list(one), [table["c"]])
        self.assertIn("c", everything[table["c"]])
        self.assertEqual(ci.shards_of(self.CFG, "g", 0, [], table), [])  # nothing to build: no job at all

    def test_a_unit_that_is_not_in_the_table_has_a_stable_shard_from_its_name(self):
        first = ci.shard_of(self.CFG, "g", 0, "newcomer", {})
        self.assertEqual(first, ci.shard_of(self.CFG, "g", 0, "newcomer", {"a": 1}))
        self.assertIn(first, (0, 1, 2))
        self.assertEqual(ci.shard_of(self.CFG, "other", 0, "newcomer", {}), 0)  # a group with no shards: one job

    def test_a_layer_with_a_count_of_its_own_folds_the_shards_of_the_table(self):
        cfg = dict(self.CFG, shards={"g": 3, "g/3": 2, "h/3": 2})
        table = {"a": 0, "b": 1, "c": 2}
        self.assertEqual(ci.shards_of(cfg, "g", 2, list("abc"), table), [(0, ["a"]), (1, ["b"]), (2, ["c"])])
        self.assertEqual(ci.shards_of(cfg, "g", 3, list("abc"), table), [(0, ["a", "c"]), (1, ["b"])])
        self.assertEqual(ci.shard_count(cfg, "h", 2), 1)
        self.assertEqual(set(ci.make_shard_table(dict(self.CFG, shards={"g": 3, "g/0": 2}), self.COSTS).values()), {0, 1})

    def test_the_plan_cuts_each_layer_into_its_own_count_of_shards(self):
        import contextlib
        import io
        import unittest.mock
        units = {"base": {"group": "base", "arches": ["x86_64"], "hard": []}}
        units.update({n: {"group": "g", "arches": ["x86_64"], "hard": ["base"]} for n in "abc"})
        cfg = {"shards": {"g": 3, "g/1": 1}, "units": units, "pipeline_arches": ["x86_64"]}
        out = io.StringIO()
        with unittest.mock.patch.object(ci, "load_units", return_value=cfg), \
             unittest.mock.patch.object(ci, "load_table", return_value={"a": 0, "b": 1, "c": 2}), \
             unittest.mock.patch.object(ci, "env_id", return_value="e"), \
             unittest.mock.patch.object(ci, "unit_key", side_effect=lambda cfg, unit, arch, env, memo: {"unit": unit, "arch": arch, "key": unit * 64}), \
             contextlib.redirect_stdout(out):
            ci.cmd_plan(argparse.Namespace(units="units.json", no_store=True, store_repo="o/r"))
        self.assertEqual([[json.loads(j["units"]) for j in layer] for layer in json.loads(out.getvalue())["pipelines"]["x86_64"][:3]],
                         [[["base"]], [["a", "b", "c"]], []])

    def test_shards_do_not_enter_a_unit_key(self):
        self.assertNotIn("shard", json.dumps(ci.expand_dirs_unit("x", {"dirs": ["d"]})))


class SharedBase(unittest.TestCase):
    """the units that one job per slice builds for the later ones, on the real config (git ids stubbed)"""
    UNITS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools", "ci", "units.json")

    @classmethod
    def setUpClass(cls):
        cls.cfg = ci.load_units(cls.UNITS)
        cls.base = ci.base_units(cls.cfg)

    @classmethod
    def run_cmd(cls, fn, cfg, stored=None, **args):
        import contextlib
        import io
        import unittest.mock
        out = io.StringIO()
        with unittest.mock.patch.object(ci, "load_units", return_value=cfg), \
             unittest.mock.patch.object(ci, "git_id", return_value="0" * 40), \
             unittest.mock.patch.dict(os.environ, {"GH_TOKEN": "t"}), \
             unittest.mock.patch.object(ci, "release_assets", side_effect=lambda repo, tag: (stored or {}).get(tag)), \
             contextlib.redirect_stdout(out):
            fn(argparse.Namespace(units=cls.UNITS, **args))
        return out.getvalue()

    @classmethod
    def plan(cls, cfg, stored=None):
        return json.loads(cls.run_cmd(ci.cmd_plan, cfg, stored, no_store=stored is None, store_repo="o/r"))

    def plan_without(self, unit):
        stored = {}
        for e in self.plan(self.cfg)["entries"]:
            if e["unit"] != unit:
                stored.setdefault(e["tag"], set()).add(e["base"] + ".tar.zst")
        return self.plan(self.cfg, stored)

    def prebuilt(self, unit):
        args = self.run_cmd(ci.cmd_configure_args, self.cfg, job_units=json.dumps([unit]), arch="x86_64", tools_dir="/t")
        return next(x for x in args.splitlines() if x.startswith("-DDARLING_PREBUILT_UNITS=")).split("=")[1].split(";")

    def base_jobs(self, plan):
        return {arch: [(j["layer"], json.loads(j["units"])) for layer in layers for j in layer if j["group"] == "base"]
                for arch, layers in plan["pipelines"].items()}

    def other_framework(self):
        return next(n for n, u in sorted(self.cfg["units"].items())
                    if u.get("group") == "fw" and n not in self.base and not set(u["hard"]) & self.base)

    def test_the_base_holds_the_gui_cluster_and_is_one_job_of_bounded_cost(self):
        self.assertIn("gui-cluster", self.base)
        costs = ci.load_costs(self.UNITS)
        self.assertLessEqual(sum(costs.get(u, ci.DEFAULT_COST) for u in self.base), 60)

    def test_a_cold_plan_has_15_jobs_per_slice(self):
        jobs = {arch: sum(map(len, layers)) for arch, layers in self.plan(self.cfg)["pipelines"].items()}
        self.assertEqual(jobs, {"x86_64": 15, "arm64": 15, "i386": 15})

    def test_no_unit_of_the_base_has_a_place_in_the_shards_of_its_own_group(self):
        table = ci.make_shard_table(self.cfg, ci.load_costs(self.UNITS))
        self.assertTrue(table)
        self.assertEqual(set(table) & self.base, set())

    def test_the_base_changes_no_key_and_no_tag(self):
        without = {k: v for k, v in self.cfg.items() if k not in ("base", "base_units")}
        stored = lambda p: [(e["unit"], e["arch"], e["key"], e["base"], e["tag"]) for e in p["entries"]]
        self.assertEqual(stored(self.plan(self.cfg)), stored(self.plan(without)))

    def test_one_job_per_slice_builds_the_base_before_the_frameworks(self):
        cold = self.plan(self.cfg)
        self.assertEqual(self.base_jobs(cold),
                         {arch: [(2, sorted(self.base))] for arch in ("x86_64", "arm64", "i386")})
        for e in cold["entries"]:
            if e["unit"] in self.base:
                self.assertEqual(e["layer"], 2, e["unit"])
            elif self.cfg["units"][e["unit"]].get("group") == "fw":
                self.assertGreaterEqual(e["layer"], 3, e["unit"])

    def test_a_framework_restores_the_whole_base(self):
        self.assertLessEqual({"foundation", "security", "gui-cluster"}, set(self.prebuilt(self.other_framework())))

    def test_a_missing_base_unit_is_built_with_the_others_restored(self):
        plan = self.plan_without("foundation")
        self.assertEqual(self.base_jobs(plan), {arch: [(2, ["foundation"])] for arch in ("x86_64", "arm64", "i386")})
        prebuilt = self.prebuilt("foundation")
        self.assertLessEqual({"security", "gui-cluster"}, set(prebuilt))
        self.assertNotIn("foundation", prebuilt)
        # bzip2 is of group cli and depends on no other unit of the base
        self.assertLessEqual({"foundation", "security", "gui-cluster"}, set(self.prebuilt("bzip2")))

    def test_a_missing_framework_makes_no_base_job(self):
        plan = self.plan_without(self.other_framework())
        self.assertEqual(self.base_jobs(plan), {arch: [] for arch in ("x86_64", "arm64", "i386")})
        self.assertTrue(any(plan["pipelines"]["x86_64"]))

    def small(self, hard=()):
        unit = {"mode": "unit", "group": "fw", "arches": ["a", "b"], "hard": [], "paths": []}
        return {"base": ["x", "y"], "units": {"x": unit, "y": dict(unit, hard=list(hard)), "z": unit,
                                              "narrow": dict(unit, arches=["a"])}}

    def test_a_base_unit_without_the_slice_is_not_restored(self):
        cfg = self.small()
        cfg["base"] = ["x", "narrow"]
        self.assertEqual(ci.imported_closure(cfg, ["z"], "b"), {"x"})
        self.assertEqual(ci.imported_closure(cfg, ["x"], "b"), set())
        self.assertEqual(ci.imported_closure(cfg, ["x"], "a"), {"narrow"})
        cfg["units"]["tool"] = dict(cfg["units"]["x"], group="cli", hard=["x"])
        self.assertEqual(ci.imported_closure(cfg, ["tool"], "a"), {"x", "narrow"})

    def test_the_base_names_units_of_directories_only(self):
        cfg = self.small()
        cfg["units"]["leafy"] = {"mode": "install", "leaf": True}
        cfg["base"] = ["x", "leafy"]
        with self.assertRaisesRegex(SystemExit, "leafy"):
            ci.base_units(cfg)

    def test_only_the_base_may_need_a_unit_of_its_own_layer(self):
        cfg = self.small()
        cfg["units"]["tool"] = dict(cfg["units"]["x"], group="cli", hard=["x"])
        entries = [{"unit": u, "arch": "a", "layer": 2, "hit": u == "y"} for u in ("x", "y", "tool")]
        with self.assertRaisesRegex(SystemExit, "tool a .layer 2. needs x"):
            ci.check_plan(cfg, entries, [])

    def test_the_missing_base_units_of_a_slice_are_in_one_job(self):
        cfg = self.small(hard=["x"])
        entries = [{"unit": u, "arch": "a", "layer": 2, "hit": False} for u in "xy"]
        job = lambda shard, units: {"group": "base", "arch": "a", "layer": 2, "shard": shard, "units": json.dumps(units)}
        ci.check_plan(cfg, entries, [[job(0, ["x", "y"])]])
        with self.assertRaises(SystemExit):
            ci.check_plan(cfg, entries, [[job(0, ["x"]), job(1, ["y"])]])


class UnitPack(unittest.TestCase):
    def test_the_two_parts_of_a_pack_are_extracted_by_name(self):
        with tempfile.TemporaryDirectory() as tmp:
            stage = os.path.join(tmp, "stage")
            os.makedirs(stage + "/buildtree/units")
            os.makedirs(stage + "/install/cli/usr/bin")
            open(stage + "/buildtree/units/u.cmake", "w").write("x")
            open(stage + "/install/cli/usr/bin/prog", "w").write("y")
            pack = os.path.join(tmp, "p.tar.zst")
            # the command build_unit uses
            subprocess.run(["tar", "-I", "zstd -T0 -3", "-cf", pack, "-C", stage, "buildtree", "install"], check=True)
            build, trees = os.path.join(tmp, "build"), os.path.join(tmp, "trees")
            os.makedirs(build)
            os.makedirs(trees)
            subprocess.run(["tar", "-I", "zstd -d", "-xf", pack, "-C", build, "--strip-components=1", "buildtree"], check=True)
            subprocess.run(["tar", "-I", "zstd -d", "-xf", pack, "-C", trees, "--strip-components=1", "install"], check=True)
            self.assertTrue(os.path.exists(build + "/units/u.cmake"))
            self.assertTrue(os.path.exists(trees + "/cli/usr/bin/prog"))
            self.assertFalse(os.path.exists(build + "/cli"))


    def test_a_unit_packs_the_paths_its_targets_write_outside_their_directories(self):
        with tempfile.TemporaryDirectory() as tmp:
            for f in ("src/d/out.txt", "certs/Bundle/Index.data", "other/x"):
                os.makedirs(os.path.dirname(os.path.join(tmp, f)), exist_ok=True)
                open(os.path.join(tmp, f), "w").write("x")
            os.symlink("missing.crt", os.path.join(tmp, "certs/abc.0"))
            names = ci.unit_buildtree_names(tmp, "units/u.cmake", ["src/d"], {"build_paths": ["certs"]})
            self.assertEqual(sorted(names), ["certs/Bundle/Index.data", "certs/abc.0", "src/d/out.txt", "units/u.cmake"])
            self.assertEqual(sorted(ci.unit_buildtree_names(tmp, "units/u.cmake", ["src/d"], {})),
                             ["src/d/out.txt", "units/u.cmake"])


class MakeRoom(unittest.TestCase):
    def assets(self, n, plan=()):
        return [{"id": i, "name": "p%d" % i if i not in plan else "keep%d" % i, "updated_at": "2026-12-%02d" % (i % 28 + 1)}
                for i in range(n)]

    def test_nothing_is_deleted_while_there_is_room(self):
        self.assertEqual(ci.stale_assets(self.assets(500), set(), 100), [])

    def test_the_oldest_stale_packs_go_and_the_packs_of_the_plan_stay(self):
        assets = self.assets(1000, plan=set(range(0, 1000, 28)))  # the oldest ones (day 1) are all in the plan
        keep = {x["name"] for x in assets if x["name"].startswith("keep")}
        victims = ci.stale_assets(assets, keep, 50)
        self.assertEqual(len(victims), 50 + ci.HEADROOM)
        self.assertFalse({x["name"] for x in victims} & keep)
        self.assertEqual(max(x["updated_at"] for x in victims), sorted(x["updated_at"] for x in assets if x["name"] not in keep)[len(victims) - 1])

    def test_a_release_full_of_the_packs_of_the_plan_is_refused(self):
        assets = self.assets(1000)
        self.assertIsNone(ci.stale_assets(assets, {x["name"] for x in assets}, 10))

    def test_deleting_an_already_deleted_asset_is_not_retried(self):
        import unittest.mock
        calls, sleeps = [], []
        not_found = subprocess.CompletedProcess(["gh"], 1, "", "gh: Not Found (HTTP 404)")
        with unittest.mock.patch.object(ci, "release_listing", return_value=self.assets(990)), \
             unittest.mock.patch.object(ci, "gh", side_effect=lambda *a, **k: calls.append(a) or not_found), \
             unittest.mock.patch.object(ci.time, "sleep", side_effect=sleeps.append):
            ci.make_room("o/r", "ci--fw-x86_64", 1, set())
        self.assertEqual(len(calls), 291)
        self.assertEqual(sleeps, [])


class Publish(unittest.TestCase):
    def test_a_release_that_fails_does_not_keep_the_others_from_being_published(self):
        import unittest.mock
        with tempfile.TemporaryDirectory() as tmp:
            for arch in ("arm64", "i386", "x86_64"):
                os.makedirs(os.path.join(tmp, "built", "libcxx"), exist_ok=True)
                open(os.path.join(tmp, "built", "libcxx", "libcxx.%s.k.tar.zst" % arch), "w").close()
            with open(os.path.join(tmp, "plan.json"), "w") as f:
                json.dump({"entries": []}, f)
            published = {}

            def publish_release(repo, tag, files, keep):
                published[tag] = [os.path.basename(f) for f in files]
                if tag.endswith("arm64"):
                    sys.exit("full")
                if tag.endswith("i386"):
                    raise ci.urllib.error.HTTPError("u", 403, "rate limit exceeded", {}, None)
            args = argparse.Namespace(units=os.path.join(os.path.dirname(ci.__file__), "units.json"), assets=os.path.join(tmp, "built"), plan=os.path.join(tmp, "plan.json"), store_repo="o/r")
            with unittest.mock.patch.object(ci, "publish_release", side_effect=publish_release):
                with self.assertRaisesRegex(SystemExit, "^not published: ci--cli-arm64, ci--cli-i386$"):
                    ci.cmd_publish(args)
            self.assertEqual(published, {"ci--cli-" + a: ["libcxx.%s.k.tar.zst" % a] for a in ("arm64", "i386", "x86_64")})


class RetryGh(unittest.TestCase):
    def test_timeout_is_retried_and_last_failure_does_not_sleep(self):
        import unittest.mock
        sleeps = []
        ok = subprocess.CompletedProcess(["gh"], 0, "", "")
        with unittest.mock.patch.object(ci.subprocess, "run", side_effect=[subprocess.TimeoutExpired(["gh"], 300), ok]) as mock_run, \
             unittest.mock.patch.object(ci.time, "sleep", side_effect=sleeps.append):
            self.assertEqual(ci.retry_gh(["release", "view", "t"], attempts=3, timeout=300).returncode, 0)
        self.assertEqual([c.kwargs["timeout"] for c in mock_run.call_args_list], [300, 300])
        self.assertEqual(len(sleeps), 1)

        sleeps.clear()
        fail = subprocess.CompletedProcess(["gh"], 1, "", "HTTP 500")
        with unittest.mock.patch.object(ci, "gh", return_value=fail) as mock_gh, \
             unittest.mock.patch.object(ci.time, "sleep", side_effect=sleeps.append):
            self.assertEqual(ci.retry_gh(["release", "view", "t"], attempts=3).returncode, 1)
        self.assertEqual(mock_gh.call_count, 3)
        self.assertEqual(len(sleeps), 2)

    def test_secondary_rate_limit_waits_briefly_without_querying_core_reset(self):
        import unittest.mock
        calls, sleeps = [], []
        sec1 = subprocess.CompletedProcess(["gh"], 1, "", "HTTP 403: Secondary Rate Limit")
        sec2 = subprocess.CompletedProcess(["gh"], 1, "", "HTTP 403: You have exceeded a secondary rate limit")
        ok = subprocess.CompletedProcess(["gh"], 0, "", "")
        answers = [sec1, sec2, ok]
        with unittest.mock.patch.object(ci, "gh", side_effect=lambda *a, **k: calls.append(a) or answers.pop(0)), \
             unittest.mock.patch.object(ci.time, "sleep", side_effect=sleeps.append):
            self.assertEqual(ci.retry_gh(["api", "x"], attempts=4).returncode, 0)
        self.assertEqual(len(calls), 3)
        self.assertEqual(sleeps, [60, 120])


class CheckPlan(unittest.TestCase):
    CFG = {"units": {"t": {"arches": ["a"], "paths": []}, "n": {"arches": ["native"], "paths": []},
                     "u": {"arches": ["a"], "hard": ["t"], "paths": []}}}

    def entry(self, unit, arch, layer, hit):
        return {"unit": unit, "arch": arch, "layer": layer, "hit": hit}

    def test_a_dependency_built_in_an_earlier_layer_or_stored_is_fine(self):
        ci.check_plan(self.CFG, [self.entry("t", "a", 0, False), self.entry("u", "a", 1, False)], [])
        ci.check_plan(self.CFG, [self.entry("t", "a", 0, True), self.entry("u", "a", 1, False)], [])

    def test_a_dependency_not_built_before_is_refused(self):
        with self.assertRaises(SystemExit):
            ci.check_plan(self.CFG, [self.entry("t", "a", 1, False), self.entry("u", "a", 1, False)], [])
        with self.assertRaises(SystemExit):
            ci.check_plan(self.CFG, [self.entry("u", "a", 1, False)], [])

    def test_a_unit_that_imports_all_restores_only_units_with_its_slice(self):
        cfg = {"units": {"wide": {"arches": ["a", "b"], "mode": "unit", "paths": []},
                         "narrow": {"arches": ["a"], "mode": "unit", "paths": []},
                         "rest": {"arches": ["a", "b"], "imports_all": True, "mode": "rest", "paths": []}}}
        # the plan has no entry of narrow for slice b, and rest on b does not restore it
        ci.check_plan(cfg, [self.entry("wide", "b", 0, True), self.entry("rest", "b", 1, False)], [])
        # a plan that lacks the entry of a unit that rest on a restores is refused at plan time
        with self.assertRaises(SystemExit):
            ci.check_plan(cfg, [self.entry("wide", "a", 0, True), self.entry("rest", "a", 1, False)], [])

    def test_two_jobs_with_one_artifact_name_are_refused(self):
        job = {"arch": "x86_64", "layer": 0, "group": "g", "shard": 0, "units": "[]"}
        with self.assertRaises(SystemExit):
            ci.check_plan(self.CFG, [], [[job, dict(job)]])
        ci.check_plan(self.CFG, [], [[job, dict(job, group="h")]])
        ci.check_plan(self.CFG, [], [[job, dict(job, shard=1)]])


class Probe(unittest.TestCase):
    def test_a_server_error_is_asked_again_and_a_missing_asset_is_a_miss(self):
        import urllib.error
        import urllib.request
        answers = [500, 502, None]

        class Ok:
            def __enter__(self): return self
            def __exit__(self, *a): return False

        def fake(req, timeout=0):
            code = answers.pop(0)
            if code:
                raise urllib.error.HTTPError("u", code, "x", {}, None)
            return Ok()
        orig, sleep = urllib.request.urlopen, ci.time.sleep
        urllib.request.urlopen, ci.time.sleep = fake, lambda s: None
        try:
            self.assertTrue(ci.probe("http://example.invalid/a"))
            answers[:] = [404]
            self.assertFalse(ci.probe("http://example.invalid/a"))
        finally:
            urllib.request.urlopen, ci.time.sleep = orig, sleep


class ReleaseAssets(unittest.TestCase):
    def test_the_names_of_a_release_over_the_pages_and_none_for_a_missing_one(self):
        import io
        import urllib.error
        import urllib.request
        os.environ["GH_TOKEN"] = "t"
        page1 = [{"name": "n%d" % i} for i in range(100)]
        answers = [{"id": 7}, page1, [{"name": "last"}], 404]

        class Resp(io.BytesIO):
            def __enter__(self): return self
            def __exit__(self, *a): return False

        def fake(req, timeout=0):
            r = answers.pop(0)
            if r == 404:
                raise urllib.error.HTTPError("u", 404, "x", {}, None)
            return Resp(json.dumps(r).encode())
        orig = urllib.request.urlopen
        urllib.request.urlopen = fake
        try:
            names = ci.release_assets("o/r", "ci--g-a")
            self.assertEqual((len(names), "last" in names), (101, True))
            self.assertIsNone(ci.release_assets("o/r", "ci--missing"))
        finally:
            urllib.request.urlopen = orig
            del os.environ["GH_TOKEN"]

    def test_a_unit_is_stored_in_the_release_of_its_group_and_slice(self):
        cfg = {"units": {"fw-A": {"group": "fw"}, "less": {"group": "cli"}, "toolchain": {}}}
        self.assertEqual(ci.store_tag(cfg, "fw-A", "arm64"), "ci--fw-arm64")
        self.assertEqual(ci.store_tag(cfg, "toolchain", "i386"), "ci--toolchain-i386")
        self.assertEqual(ci.asset_base({"unit": "fw-A", "arch": "arm64", "key": "0123456789abcdef"}), "fw-A.arm64.0123456789ab")
        self.assertEqual(ci.pack_arch("fw-A.arm64.0123456789ab.tar.zst"), "arm64")
        self.assertEqual(ci.pack_arch("libressl-2.8.3.i386.0123456789ab.tar.zst"), "i386")


class PlanKey(unittest.TestCase):
    def test_the_key_of_the_plan_wins_over_one_computed_on_another_image(self):
        with tempfile.NamedTemporaryFile("w", suffix=".json") as plan:
            json.dump({"entries": [{"unit": "u", "arch": "a", "key": "planned"}]}, plan)
            plan.flush()
            self.assertEqual(ci.key_of_plan({"unit": "u", "arch": "a", "key": "computed"}, plan.name)["key"], "planned")
            with self.assertRaises(SystemExit):
                ci.key_of_plan({"unit": "v", "arch": "a", "key": "x"}, plan.name)
        self.assertEqual(ci.key_of_plan({"unit": "u", "arch": "a", "key": "computed"}, "")["key"], "computed")


class I386Executables(unittest.TestCase):
    def test_the_libraries_left_to_link_are_found_in_a_dry_run(self):
        import unittest.mock
        out = ("[1/9] Building C object x.o\n[2/9] Linking C executable src/a/prog\n"
               "[3/9] Linking CXX shared library src/b/libb.dylib\n[4/9] Linking C static library src/c/libc.a\n"
               "[5/9] Linking C shared module src/d/bundle\n")
        with unittest.mock.patch.object(ci.subprocess, "run", return_value=type("R", (), {"returncode": 0, "stdout": out, "stderr": ""})) as mock_run:
            self.assertEqual(ci.unbuilt_libraries("b", ["src/b/all"]), ["src/b/libb.dylib", "src/c/libc.a", "src/d/bundle"])
        self.assertEqual(mock_run.call_args.args[0], ["ninja", "-C", "b", "-n", "src/b/all"])
        with unittest.mock.patch.object(ci.subprocess, "run", return_value=type("R", (), {"returncode": 1, "stdout": "", "stderr": "ninja: error: unknown target"})):
            with self.assertRaises(SystemExit):
                ci.unbuilt_libraries("b", ["src/missing/all"])

    def test_the_install_of_an_executable_is_made_optional(self):
        import unittest.mock
        with tempfile.TemporaryDirectory() as build:
            os.makedirs(build + "/d")
            open(build + "/d/cmake_install.cmake", "w").write(
                'file(INSTALL DESTINATION "x" TYPE EXECUTABLE FILES "/b/d/prog")\n'
                'file(INSTALL DESTINATION "y" TYPE FILE FILES "/b/d/prog.dSYM")\n'
                'file(INSTALL DESTINATION "y" TYPE FILE FILES "/b/d/lib.dSYM")\n')
            with unittest.mock.patch.object(ci, "executable_names", return_value={"prog"}):
                ci.optional_executables(build)
            lines = open(build + "/d/cmake_install.cmake").read().split("\n")
            self.assertIn("TYPE EXECUTABLE OPTIONAL FILES", lines[0])
            self.assertIn("TYPE FILE OPTIONAL FILES", lines[1])
            self.assertNotIn("OPTIONAL", lines[2])


class Install(unittest.TestCase):
    def test_components_are_read_from_the_install_scripts_below_a_directory(self):
        with tempfile.TemporaryDirectory() as build:
            os.makedirs(build + "/d/sub")
            open(build + "/d/cmake_install.cmake", "w").write(
                'if(CMAKE_INSTALL_COMPONENT STREQUAL "cli" OR NOT CMAKE_INSTALL_COMPONENT)\nendif()\n'
                'include("%s/d/sub/cmake_install.cmake")\n' % build)
            open(build + "/d/sub/cmake_install.cmake", "w").write(
                'if(CMAKE_INSTALL_COMPONENT STREQUAL "system" OR NOT CMAKE_INSTALL_COMPONENT)\nendif()\n')
            self.assertEqual(ci.install_components(build, "d"), ["cli", "system"])

    def test_the_i386_slice_leaves_out_executables_their_dsyms_and_links(self):
        def macho(path, filetype):
            os.makedirs(os.path.dirname(path), exist_ok=True)
            open(path, "wb").write(b"\xce\xfa\xed\xfe" + bytes(8) + filetype.to_bytes(4, "little") + bytes(16))
        with tempfile.TemporaryDirectory() as stage:
            macho(stage + "/cli/bin/prog", 2)
            macho(stage + "/cli/lib/libx.dylib", 6)
            macho(stage + "/cli/dsym/files/prog.dSYM", 10)
            macho(stage + "/cli/dsym/files/libx.dSYM", 10)
            os.makedirs(stage + "/cli/dsym/uuid")
            os.symlink("../files/prog.dSYM", stage + "/cli/dsym/uuid/aaaa")
            os.symlink("../files/libx.dSYM", stage + "/cli/dsym/uuid/bbbb")
            ci.drop_executables(stage)
            self.assertEqual(sorted(ci.tree_files(stage)), ["cli/dsym/files/libx.dSYM", "cli/dsym/uuid/bbbb", "cli/lib/libx.dylib"])

    def test_the_executables_made_fat_are_kept_for_the_i386_slice(self):
        def macho(path, filetype):
            os.makedirs(os.path.dirname(path), exist_ok=True)
            open(path, "wb").write(b"\xce\xfa\xed\xfe" + bytes(8) + filetype.to_bytes(4, "little") + bytes(16))
        with tempfile.TemporaryDirectory() as stage:
            macho(stage + "/cli/bin/perl", 2)
            macho(stage + "/cli/bin/less", 2)
            ci.drop_executables(stage, {"perl"})
            self.assertEqual(sorted(ci.tree_files(stage)), ["cli/bin/perl"])


class Modes(unittest.TestCase):
    UNITS = {
        "schema": 1, "cmake_args": ["-G", "Ninja"],
        "units": {
            "tools": {"arches": ["a"], "mode": "host-tools", "paths": ["t"]},
            "core": {"arches": ["a"], "mode": "buildtree", "cmake_unit": "c", "hard": ["tools"], "paths": ["c"]},
            "app": {"arches": ["a"], "hard": ["core", "tools"], "paths": ["p"]},
        },
    }

    def args(self, units):
        import contextlib
        import io
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            ci.cmd_configure_args(type("A", (), {"units": None, "job_units": json.dumps(units), "arch": "a", "tools_dir": "/t"}))
        return out.getvalue().split("\n")[:-1]

    def setUp(self):
        self.file = tempfile.NamedTemporaryFile("w", suffix=".json", delete=False)
        json.dump(self.UNITS, self.file)
        self.file.close()
        self.orig = ci.load_units
        ci.load_units = lambda _: self.UNITS

    def tearDown(self):
        ci.load_units = self.orig
        os.unlink(self.file.name)

    def test_layers_follow_the_hard_dependencies(self):
        self.assertEqual([ci.layer_of(self.UNITS, u) for u in ("tools", "core", "app")], [0, 1, 2])

    def test_the_tools_job_builds_the_tools_in_a_cross_build(self):
        self.assertEqual(self.args(["tools"]), ["-G", "Ninja", "-DDARLING_ARCHS=a", "-DDARLING_CROSS_BUILD=ON"])

    def test_the_core_job_uses_the_tools_and_exports_itself(self):
        self.assertEqual(self.args(["core"]), ["-G", "Ninja", "-DDARLING_ARCHS=a", "-DDARLING_CROSS_BUILD=ON",
                                              "-DDARLING_PREBUILT_TOOLS_DIR=/t", "-DDARLING_EXPORT_UNITS=c"])

    def test_a_consumer_imports_the_core(self):
        self.assertEqual(self.args(["app"]), ["-G", "Ninja", "-DDARLING_ARCHS=a", "-DDARLING_CROSS_BUILD=ON",
                                             "-DDARLING_PREBUILT_TOOLS_DIR=/t", "-DDARLING_PREBUILT_UNITS=c"])

    def test_the_build_tree_pack_drops_objects_and_keeps_listed_ones(self):
        with tempfile.TemporaryDirectory() as root:
            for rel in ("lib/a.dylib", "lib/CMakeFiles/a.dir/x.o", "csu/CMakeFiles/crt.dir/start.S.o", "CMakeCache.txt", "lib/a.dSYM/f"):
                os.makedirs(os.path.dirname(os.path.join(root, rel)), exist_ok=True)
                open(os.path.join(root, rel), "w").close()
            os.symlink("a.dylib", os.path.join(root, "lib/link"))
            names = ci.buildtree_names(root, ["*.o", "CMakeCache.txt", "*.dSYM/*"], ["*/csu/*start.S.o", "csu/*start.S.o"])
        self.assertEqual(names, ["csu/CMakeFiles/crt.dir/start.S.o", "lib/a.dylib", "lib/link"])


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

    def test_a_slice_that_is_a_fat_file_of_one_slice_is_checked_by_its_content(self):
        tmp = tempfile.mkdtemp()
        lipo = tmp + "/lipo"
        open(lipo, "w").write(FAKE_LIPO)
        os.chmod(lipo, os.stat(lipo).st_mode | stat.S_IXUSR)
        for t, arch in (("a", "x86_64"), ("b", "arm64")):
            os.makedirs(tmp + "/" + t)
            thin = b"\xcf\xfa\xed\xfe" + arch.encode() + b"|code"
            open(tmp + "/" + t + "/Foundation", "wb").write(b"\xca\xfe\xba\xbe" + thin + b"\n")
        r = subprocess.run([sys.executable, ci.__file__, "merge", "--lipo", lipo, "--out", tmp + "/out", tmp + "/a", tmp + "/b"],
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)

    def test_exclusive_accepts_the_same_symlink_twice_and_refuses_a_different_one(self):
        tmp = tempfile.mkdtemp()
        lipo = tmp + "/lipo"
        open(lipo, "w").write(FAKE_LIPO)
        for t, target in (("a", "data"), ("b", "data"), ("c", "other")):
            os.makedirs(tmp + "/" + t)
            os.symlink(target, tmp + "/" + t + "/Data")

        def merge(*trees):
            return subprocess.run([sys.executable, ci.__file__, "merge", "--exclusive", "--lipo", lipo, "--out", tmp + "/out"] +
                                  [tmp + "/" + x for x in trees], capture_output=True, text=True)
        self.assertEqual(merge("a").returncode, 0)
        self.assertEqual(merge("b").returncode, 0)
        self.assertNotEqual(merge("c").returncode, 0)

    def test_the_same_macho_file_in_every_slice_is_copied_not_joined(self):
        tmp, r = None, None
        tmp = tempfile.mkdtemp()
        lipo = tmp + "/lipo"
        open(lipo, "w").write(FAKE_LIPO.replace('if a[0] == "-create":', 'if a[0] == "-create":\n    sys.exit("same architecture")'))
        os.chmod(lipo, os.stat(lipo).st_mode | stat.S_IXUSR)
        for t_ in ("a", "b"):
            os.makedirs(tmp + "/" + t_)
            open(tmp + "/" + t_ + "/libswiftCore.dylib", "wb").write(b"\xcf\xfa\xed\xfe" + b"x86_64|prebuilt")
        r = subprocess.run([sys.executable, ci.__file__, "merge", "--lipo", lipo, "--out", tmp + "/out", tmp + "/a", tmp + "/b"],
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)

    def test_files_that_differ_between_slices_fail(self):
        _, r = self.merge({"conf": "1"}, {"conf": "2"})
        self.assertNotEqual(r.returncode, 0)
        self.assertIn("conf", r.stderr)

    def test_take_first_lets_a_listed_generated_file_differ(self):
        tmp, r = self.merge({"index": "1"}, {"index": "2"})
        self.assertNotEqual(r.returncode, 0)
        tmp = tempfile.mkdtemp()
        lipo = tmp + "/lipo"
        open(lipo, "w").write(FAKE_LIPO)
        os.chmod(lipo, os.stat(lipo).st_mode | stat.S_IXUSR)
        for t_, v in (("a", "1"), ("b", "2")):
            os.makedirs(tmp + "/" + t_ + "/gen")
            open(tmp + "/" + t_ + "/gen/index", "w").write(v)
        r = subprocess.run([sys.executable, ci.__file__, "merge", "--take-first", "gen/*", "--lipo", lipo, "--out", tmp + "/out",
                            tmp + "/a", tmp + "/b"], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(open(tmp + "/out/gen/index").read(), "1")

    def test_take_first_takes_a_whole_generated_directory_from_one_slice(self):
        tmp = tempfile.mkdtemp()
        lipo = tmp + "/lipo"
        open(lipo, "w").write(FAKE_LIPO)
        os.chmod(lipo, os.stat(lipo).st_mode | stat.S_IXUSR)
        bundle = "Security/Certificates.bundle/Contents/Resources"
        for t_, v in (("a", "1"), ("b", "2")):
            os.makedirs("%s/%s/%s" % (tmp, t_, bundle))
            for f in ("certsIndex.data", "certsTable.data", "EVRoots.plist"):  # same set of certificates, other order
                open("%s/%s/%s/%s" % (tmp, t_, bundle, f), "w").write(v)
            open("%s/%s/Security/other.conf" % (tmp, t_), "w").write(v)
        cmd = [sys.executable, ci.__file__, "merge", "--take-first", "Security/Certificates.bundle/*", "--lipo", lipo,
               "--out", tmp + "/out", tmp + "/a", tmp + "/b"]
        r = subprocess.run(cmd, capture_output=True, text=True)
        self.assertNotEqual(r.returncode, 0)  # a file outside the pattern that differs still fails
        self.assertIn("other.conf", r.stderr)
        self.assertNotIn("EVRoots.plist", r.stderr)
        os.remove(tmp + "/b/Security/other.conf")
        r = subprocess.run(cmd, capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)
        for f in ("certsIndex.data", "certsTable.data", "EVRoots.plist"):
            self.assertEqual(open("%s/out/%s/%s" % (tmp, bundle, f)).read(), "1")  # all from the first slice

    def test_take_first_keeps_what_an_earlier_unit_wrote(self):
        tmp = tempfile.mkdtemp()
        lipo = tmp + "/lipo"
        open(lipo, "w").write(FAKE_LIPO)
        os.chmod(lipo, os.stat(lipo).st_mode | stat.S_IXUSR)
        for t_, v in (("u1", "1"), ("u2", "2")):
            os.makedirs("%s/%s/gen" % (tmp, t_))
            open("%s/%s/gen/index" % (tmp, t_), "w").write(v)
            open("%s/%s/conf" % (tmp, t_), "w").write(v)
        base = [sys.executable, ci.__file__, "merge", "--exclusive", "--lipo", lipo, "--out", tmp + "/out"]
        self.assertEqual(subprocess.run(base + [tmp + "/u1"], capture_output=True, text=True).returncode, 0)
        r = subprocess.run(base + ["--take-first", "gen/*", tmp + "/u2"], capture_output=True, text=True)
        self.assertNotEqual(r.returncode, 0)  # conf: another unit installs it as something else
        self.assertIn("conf", r.stderr)
        os.remove(tmp + "/u2/conf")
        r = subprocess.run(base + ["--take-first", "gen/*", tmp + "/u2"], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(open(tmp + "/out/gen/index").read(), "1")

    def test_file_of_one_slice_is_kept(self):
        tmp, r = self.merge({"only-a": "1"})
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertTrue(os.path.exists(tmp + "/out/only-a"))


class RestoreDeps(unittest.TestCase):
    UNITS = {
        "schema": 1, "cmake_args": [],
        "units": {
            "wide": {"arches": ["i386", "x86_64"], "mode": "unit", "paths": ["w"]},
            "narrow": {"arches": ["x86_64"], "mode": "unit", "paths": ["n"]},
            "rest": {"arches": ["i386", "x86_64"], "mode": "rest", "imports_all": True, "hard": [], "paths": ["r"]},
        },
    }

    def test_a_unit_without_the_slice_is_not_restored_for_it(self):
        fetched = []
        orig = (ci.load_units, ci.fetch_pack, ci.run, ci.os.makedirs)
        ci.load_units = lambda _: self.UNITS
        ci.fetch_pack = lambda a, plan, cfg, d: fetched.append(d) or "/dev/null"
        ci.run = lambda *x, **k: None
        ci.os.makedirs = lambda *x, **k: None
        plan = tempfile.NamedTemporaryFile("w", suffix=".json", delete=False)
        json.dump({"entries": []}, plan)
        plan.close()
        try:
            ci.cmd_restore_deps(type("A", (), {"units": None, "plan": plan.name, "build": "/b", "tools_dir": "/t",
                                               "job_units": json.dumps(["rest"]), "arch": "i386"}))
        finally:
            ci.load_units, ci.fetch_pack, ci.run, ci.os.makedirs = orig
            os.unlink(plan.name)
        self.assertEqual(fetched, ["wide"])


class NativeSplit(unittest.TestCase):
    def test_plan_routes_native_arches_out_of_slice_pipelines(self):
        import contextlib
        import io
        import unittest.mock
        cfg = {
            "schema": 1, "salt": "1", "pack_version": "2", "global_paths": ["cmake"], "cmake_args": [],
            "pipeline_arches": ["x86_64", "arm64", "i386"],
            "units": {
                "toolchain": {"arches": ["x86_64", "arm64", "i386"], "mode": "host-tools", "group": "leaf-bootstrap", "paths": ["t"]},
                "native": {"arches": ["amd64", "arm64"], "group": "native", "hard": [], "paths": ["n"], "darwin": False, "native": True},
            },
        }
        out = io.StringIO()
        with unittest.mock.patch.object(ci, "load_units", return_value=cfg), \
             unittest.mock.patch.object(ci, "load_table", return_value={}), \
             unittest.mock.patch.object(ci, "git_id", return_value="deadbeef0000"), \
             contextlib.redirect_stdout(out):
            ci.cmd_plan(type("A", (), {"units": "u.json", "store_repo": "o/r", "no_store": True}))
        plan = json.loads(out.getvalue())
        self.assertEqual(sorted(plan["pipelines"]), ["arm64", "i386", "x86_64"])
        for arch in ("x86_64", "arm64", "i386"):
            self.assertEqual([j["group"] for j in plan["pipelines"][arch][0]], ["leaf-bootstrap"])
        self.assertEqual([(j["arch"], j["runs_on"]) for j in plan["native"]],
                         [("amd64", "ubuntu-latest"), ("arm64", "ubuntu-24.04-arm")])
        native_entries = {e["arch"]: e for e in plan["entries"] if e["unit"] == "native"}
        self.assertEqual(sorted(native_entries), ["amd64", "arm64"])
        self.assertTrue(all(e["native"] for e in native_entries.values()))
        self.assertNotEqual(native_entries["amd64"]["key"], native_entries["arm64"]["key"])
        self.assertEqual(native_entries["amd64"]["tag"], "ci--native-amd64")
        self.assertEqual(native_entries["arm64"]["tag"], "ci--native-arm64")

        # When both native packs hit the store, plan["native"] is empty so the native matrix is skipped.
        out_warm = io.StringIO()
        stored = {e["tag"]: {e["base"] + ".tar.zst"} for e in plan["entries"]}
        with unittest.mock.patch.object(ci, "load_units", return_value=cfg), \
             unittest.mock.patch.object(ci, "load_table", return_value={}), \
             unittest.mock.patch.object(ci, "git_id", return_value="deadbeef0000"), \
             unittest.mock.patch.dict(os.environ, {"GH_TOKEN": "t"}), \
             unittest.mock.patch.object(ci, "release_assets", side_effect=lambda repo, tag: stored.get(tag, set())), \
             contextlib.redirect_stdout(out_warm):
            ci.cmd_plan(type("A", (), {"units": "u.json", "store_repo": "o/r", "no_store": False}))
        warm = json.loads(out_warm.getvalue())
        self.assertEqual(warm["native"], [])

    def test_restore_filters_by_unit_arch_and_native_arch(self):
        import unittest.mock
        entries = [
            {"unit": "sysroot", "arch": "x86_64", "base": "s", "tag": "t", "hit": False, "mode": "buildtree", "native": False},
            {"unit": "fw-A", "arch": "x86_64", "base": "ax", "tag": "t", "hit": False, "mode": "unit", "native": False},
            {"unit": "fw-A", "arch": "arm64", "base": "aa", "tag": "t", "hit": False, "mode": "unit", "native": False},
            {"unit": "native", "arch": "amd64", "base": "na", "tag": "ci--native-amd64", "hit": False, "mode": "install", "native": True},
            {"unit": "native", "arch": "arm64", "base": "nb", "tag": "ci--native-arm64", "hit": True, "mode": "install", "native": True},
        ]
        with tempfile.TemporaryDirectory() as tmp:
            plan_path = os.path.join(tmp, "plan.json")
            json.dump({"entries": entries}, open(plan_path, "w"))
            for e in entries:
                if not e["hit"]:
                    p = os.path.join(tmp, "built", e["unit"], e["base"] + ".tar.zst")
                    os.makedirs(os.path.dirname(p), exist_ok=True)
                    open(p, "wb").close()
            unpacked, fetched = [], []
            with unittest.mock.patch.object(ci, "cmd_fetch", side_effect=lambda a: fetched.append((a.tag, a.base))), \
                 unittest.mock.patch.object(ci, "run", side_effect=lambda cmd, **k: unpacked.append(os.path.relpath(cmd[cmd.index("-C") + 1], tmp))):
                ci.cmd_restore(type("A", (), {"plan": plan_path, "built": tmp + "/built", "work": tmp + "/work",
                                              "out": tmp + "/amd64_out", "store_repo": "o/r",
                                              "only_unit": "", "only_arch": "", "native_arch": "amd64"}))
                ci.cmd_restore(type("A", (), {"plan": plan_path, "built": tmp + "/built", "work": tmp + "/work",
                                              "out": tmp + "/arm64_out", "store_repo": "o/r",
                                              "only_unit": "native", "only_arch": "arm64", "native_arch": ""}))
            self.assertEqual(unpacked, ["amd64_out/fw-A/x86_64", "amd64_out/fw-A/arm64",
                                        "amd64_out/native/amd64", "arm64_out/native/arm64"])
            self.assertEqual(fetched, [("ci--native-arm64", "nb")])


class LeafUnits(unittest.TestCase):
    def test_expand_unit_sets_leaf_defaults_for_single_and_multi_dir(self):
        jsc = ci.expand_unit("jsc", {"leaf": True, "dir": "src/external/WebKit/darling", "path": "src/external/WebKit",
                                     "group": "jsc", "arches": ["x86_64", "arm64", "i386"], "hard": ["foundation"]})
        self.assertEqual(jsc["mode"], "install")
        self.assertEqual(jsc["cmake_unit"], "jsc")
        self.assertEqual(jsc["dirs"], ["src/external/WebKit/darling"])
        self.assertEqual(jsc["install_dirs"], ["src/external/WebKit/darling"])
        self.assertEqual(jsc["ninja_targets"], ["src/external/WebKit/darling/all"])
        self.assertEqual(jsc["paths"], ["src/external/WebKit"])
        self.assertTrue(jsc["imports_all"])
        self.assertEqual(jsc["group"], "jsc")
        self.assertEqual(jsc["hard"], ["foundation", "sysroot", "toolchain"])

        pyobjc = ci.expand_unit("pyobjc", {"leaf": True, "dirs": ["src/external/python_modules", "src/external/pyobjc"],
                                           "extra_paths": ["src/external/python"]})
        self.assertEqual(pyobjc["group"], "runtime")
        self.assertEqual(pyobjc["arches"], ["x86_64", "arm64"])
        self.assertEqual(pyobjc["paths"], ["src/external/python_modules", "src/external/pyobjc", "src/external/python"])
        self.assertEqual(pyobjc["ninja_targets"], ["src/external/python_modules/all", "src/external/pyobjc/all"])

    def test_leaf_units_sit_at_last_layer_and_skip_each_other_and_in_rest(self):
        import contextlib
        import io
        import unittest.mock
        cfg = {
            "schema": 1, "cmake_args": ["-G", "Ninja"],
            "units": {
                "toolchain": {"arches": ["a"], "mode": "host-tools", "paths": ["t"]},
                "sysroot": {"arches": ["a"], "mode": "buildtree", "cmake_unit": "core", "hard": ["toolchain"], "paths": ["c"]},
                "mid": ci.expand_unit("mid", {"dir": "src/mid", "arches": ["a"]}),
                "jsc": ci.expand_unit("jsc", {"leaf": True, "dir": "src/jsc", "group": "jsc", "arches": ["a"]}),
                "ruby": ci.expand_unit("ruby", {"leaf": True, "dir": "src/ruby", "arches": ["a"]}),
                "rest": {"arches": ["a"], "hard": ["sysroot", "toolchain", "mid"], "paths": ["r"], "rest": True,
                         "imports_all": True, "ninja_all": True},
            },
        }
        self.assertEqual(ci.layer_of(cfg, "jsc"), ci.MAX_LAYERS - 1)
        self.assertEqual(ci.layer_of(cfg, "ruby"), ci.MAX_LAYERS - 1)
        self.assertEqual(ci.layer_of(cfg, "rest"), ci.MAX_LAYERS - 1)
        self.assertIn("mid", ci.imported_closure(cfg, ["jsc"], "a"))

        def args_for(job_units):
            out = io.StringIO()
            with unittest.mock.patch.object(ci, "load_units", return_value=cfg), contextlib.redirect_stdout(out):
                ci.cmd_configure_args(type("A", (), {"units": None, "job_units": json.dumps(job_units),
                                                     "arch": "a", "tools_dir": "/t"}))
            return out.getvalue().splitlines()

        self.assertIn("-DDARLING_SKIP_UNITS=jsc;ruby", args_for(["rest"]))
        self.assertIn("-DDARLING_SKIP_UNITS=ruby", args_for(["jsc"]))
        self.assertNotIn("-DDARLING_SKIP_UNITS=jsc", args_for(["jsc"]))
        self.assertFalse(any(x.startswith("-DDARLING_SKIP_UNITS=") for x in args_for(["mid"])))

        # A Layer-5 leaf unit must not depend on another Layer-5 unit, even when the leaf is a store hit.
        bad = dict(cfg, units=dict(cfg["units"], ruby=dict(cfg["units"]["ruby"], hard=["sysroot", "toolchain", "jsc"])))
        for jsc_hit in (False, True):
            entries = [
                {"unit": "toolchain", "arch": "a", "layer": 0, "hit": True},
                {"unit": "sysroot", "arch": "a", "layer": 1, "hit": True},
                {"unit": "mid", "arch": "a", "layer": 2, "hit": True},
                {"unit": "jsc", "arch": "a", "layer": ci.MAX_LAYERS - 1, "hit": jsc_hit},
                {"unit": "ruby", "arch": "a", "layer": ci.MAX_LAYERS - 1, "hit": False},
            ]
            with self.assertRaises(SystemExit):
                ci.check_plan(bad, entries, [])


if __name__ == "__main__":
    unittest.main()
