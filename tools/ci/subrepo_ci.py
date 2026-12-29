#!/usr/bin/env python3
"""Helpers of the subrepo CI (.github/workflows/subrepo-*.yaml).

A unit (tools/ci/units.json) is built once per slice. Its install tree is stored as
<sha12>.<arch>.<key12>.tar.zst in the release ci--<unit> of the store repository, next to a
.json manifest. The key covers the git ids of the unit's paths, the keys of the units it
depends on, the environment and the build flags, so an unchanged unit is restored, not rebuilt.

  plan      keys of every unit and slice, probe the store, print the build matrix as JSON
  build     stage, pack and describe one unit built in a configured build directory
  configure-args, ninja-targets
            the cmake arguments and the ninja targets of a job that builds some units
  restore-deps
            unpack the units a job's units depend on, where the configure expects them
  publish   upload a packed unit to the store
  fetch     download a packed unit from the store (exit 3 on a miss)
  restore   unpack every unit of a plan, from this run's builds or else from the store
  merge     join the per-slice install trees of a unit into one universal tree
"""
import argparse
import collections
import fnmatch
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
import zlib
import urllib.error
import urllib.request

SCHEMA = 1
MAX_LAYERS = 6
DEFAULT_COST = 0.2  # minutes of a unit that the costs file does not know
FIXED_SLICES = ("host", "native")  # slices of units that do not depend on the slice a job builds
TRIPLES = {"x86_64": "x86_64-apple-darwin20", "arm64": "aarch64-apple-darwin20", "i386": "i386-apple-darwin20"}
# the files of a host-tools-build directory (src/CMakeLists.txt copies them into the build tree)
HOST_TOOLS = ["ld64/{t}-ld", "ar/{t}-ar", "ar/{t}-ranlib", "misc/lipo", "misc/{t}-install_name_tool",
              "buildtools/elfdep", "buildtools/getuuid", "buildtools/adhoc-sign", "buildtools/iconset2icns",
              "wrapgen/wrapgen", "rtsig"]
FAT_MAGICS = {b"\xca\xfe\xba\xbe", b"\xbe\xba\xfe\xca", b"\xca\xfe\xba\xbf", b"\xbf\xba\xfe\xca"}
MACHO_MAGICS = {b"\xfe\xed\xfa\xce", b"\xce\xfa\xed\xfe", b"\xfe\xed\xfa\xcf", b"\xcf\xfa\xed\xfe",
                b"\xca\xfe\xba\xbe", b"\xbe\xba\xfe\xca", b"\xca\xfe\xba\xbf", b"\xbf\xba\xfe\xca"}


def git_id(path):
    """The git id of a path of the superproject: of the tree or the file, or, for a directory inside a submodule, of the
    submodule's commit (which stands for everything under it)."""
    while True:
        r = subprocess.run(["git", "rev-parse", "HEAD:" + path], capture_output=True, text=True)
        if r.returncode == 0:
            return r.stdout.strip()
        if "/" not in path:
            sys.exit("git_id: %s is not in HEAD: %s" % (path, r.stderr.strip()))
        path = path.rsplit("/", 1)[0]


def sha256(obj):
    return hashlib.sha256(json.dumps(obj, sort_keys=True, separators=(",", ":")).encode()).hexdigest()


def expand_unit(name, u):
    """A unit that names its directory ("dir") is a unit of that one directory, added with darling_add_unit(<name> <dir>):
    the program and library directories, built for the 64-bit slices against the core unit and the toolchain unless
    "arches" says otherwise. "path" is the submodule the directory belongs to when it is not the directory itself
    (file/file), "extra_paths" more of what its key covers (what it links against that is not a unit). A "leaf" unit
    is built at the last layer alongside `rest`, imports every earlier unit, packs its install tree only, and is
    skipped by `rest` and by sibling leaf jobs via DARLING_SKIP_UNITS."""
    if u.get("leaf"):
        u = dict(u)
        dirs = list(u.get("dirs") or ([u["dir"]] if u.get("dir") else []))
        if not dirs:
            sys.exit("%s: a leaf unit needs dir or dirs" % name)
        u["mode"] = "install"
        u["cmake_unit"] = name
        u["dirs"] = dirs
        u["install_dirs"] = list(dirs)
        u["ninja_targets"] = [x + "/all" for x in dirs]
        u["imports_all"] = True
        if "paths" not in u:
            base = [u["path"]] if "path" in u else list(dirs)
            u["paths"] = base + list(u.get("extra_paths", []))
        u.setdefault("arches", ["x86_64", "arm64"])
        u["hard"] = sorted(set(u.get("hard", [])) | {"sysroot", "toolchain"})
        u.setdefault("group", "runtime")
        return u
    d = u.get("dir")
    if not d:
        return u
    u = dict(u)
    u["mode"] = "unit"
    u["cmake_unit"] = name
    u["dirs"] = [d]
    u["paths"] = [u.get("path", d)] + u.get("extra_paths", [])
    u.setdefault("arches", ["x86_64", "arm64"])
    u.setdefault("hard", ["sysroot", "toolchain"])
    u.setdefault("group", "cli")
    return u


def expand_dirs_unit(name, e):
    """A unit of directories added with darling_add_unit(<name> <dir>): its build tree and its install are packed, so
    that later units import it instead of building it. e: dirs, and deps (the units that its dirs link against)."""
    return {"mode": "unit", "cmake_unit": name, "dirs": e["dirs"], "paths": e["dirs"], "group": e.get("group", "fw"),
            "arches": e.get("arches", ["x86_64", "arm64", "i386"]),
            "hard": ["sysroot", "toolchain"] + e.get("deps", [])}


UNIT_LISTS = ("src/CMakeLists.txt", "src/frameworks/CMakeLists.txt", "src/private-frameworks/CMakeLists.txt")


def added_units(root):
    """unit -> directories, from the darling_add_unit() calls of the tree; "" -> those of plain add_subdirectory()"""
    added = {}
    for rel in UNIT_LISTS:
        with open(os.path.join(root, rel)) as f:
            calls = re.findall(r"^\s*(?:darling_add_unit\(([\w.+-]+)\s+|add_subdirectory\()(\$\{CMAKE_SOURCE_DIR\}/)?([\w./+-]+)", f.read(), re.M)
        for name, top, d in calls:
            added.setdefault(name, set()).add(os.path.normpath(d if top else os.path.join(os.path.dirname(rel), d)))
    return added


def inside(path, others):
    return any((path + "/").startswith(o + "/") for o in others)


def key_unlisted_dirs(units, added):
    """The rest of the tree builds the directories that are in no unit, or in one that is not in the tables yet, so
    they belong in its key: without them a change there would find the old pack in the store. Not a directory that
    holds those of units (src/frameworks): the rest would be built again for a change in any of them."""
    known = {u.get("cmake_unit", n) for n, u in units.items()}
    keyed = {p for u in units.values() if u.get("darwin", True) for p in u.get("paths", [])}
    unlisted = {d for name, dirs in added.items() if name not in known for d in dirs}
    units["rest"]["paths"] = sorted(set(units["rest"]["paths"]).union(UNIT_LISTS, (
        d for d in unlisted if not inside(d, keyed) and not any(inside(p, [d]) for p in keyed))))


def load_units(path):
    cfg = json.load(open(path))
    if cfg.get("schema") != SCHEMA:
        sys.exit("units.json: unsupported schema")
    units = {n: expand_unit(n, u) for n, u in cfg["units"].items()}
    extra = os.path.join(os.path.dirname(os.path.abspath(path)), "frameworks.json")
    if os.path.exists(extra):
        for n, e in json.load(open(extra)).items():
            if n == "rest":
                units["rest"]["hard"] = sorted(set(units["rest"].get("hard", [])) | set(e["deps"]))
                units["rest"]["paths"] = e["paths"]
                units["rest"]["imports_all"] = True
            elif n in units:  # a unit of a directory of units.json: what it links against
                units[n]["hard"] = sorted(set(units[n]["hard"]) | set(e["deps"]))
            else:
                units[n] = expand_dirs_unit(n, e)
        key_unlisted_dirs(units, added_units(os.path.join(os.path.dirname(extra), "..", "..")))
    cfg["units"] = units
    cfg.setdefault("pipeline_arches", ["x86_64", "arm64", "i386"])
    return cfg


def env_id():
    # The runner image pins the compilers and tools; debian/control the build dependencies.
    return os.environ.get("CI_ENV_ID") or "%s+%s" % (os.environ.get("ImageVersion", "unknown"), git_id("debian/control"))


def slice_of(cfg, unit, arch):
    arches = cfg["units"][unit]["arches"]
    return arches[0] if len(arches) == 1 and arches[0] in FIXED_SLICES else arch


def has_slice(cfg, unit, arch):
    """Whether a unit is built for a slice: the programs of the cli part have the 64-bit slices, and a dependency
    that a slice does not have is not one of that slice."""
    arches = cfg["units"][unit]["arches"]
    return arch in arches or (len(arches) == 1 and arches[0] in FIXED_SLICES)


def unit_key(cfg, unit, arch, env, memo=None):
    memo = {} if memo is None else memo
    arch = slice_of(cfg, unit, arch)
    if (unit, arch) in memo:
        return memo[unit, arch]
    u = cfg["units"][unit]
    if arch not in u["arches"]:
        sys.exit("%s is not built for %s" % (unit, arch))
    inputs = {
        "schema": SCHEMA, "unit": unit, "arch": arch, "env": env, "salt": cfg.get("salt", ""),
        "paths": {p: git_id(p) for p in u["paths"]},
        "hard": {d: unit_key(cfg, d, arch, env, memo)["key"] for d in u.get("hard", []) if has_slice(cfg, d, arch)},
        "flags": cfg["cmake_args"] if u.get("darwin", True) else "host",
        "global": {p: git_id(p) for p in cfg["global_paths"]} if u.get("darwin", True) else {},
        # how the unit is built; pack_version, bumped when the packing changes, covers how it is packed
        "definition": u,
        "pack_version": cfg["pack_version"],
    }
    key = sha256(inputs)
    first = sorted(u["paths"])[0]
    memo[unit, arch] = {"unit": unit, "arch": arch, "key": key, "sha12": git_id(first)[:12], "inputs": inputs}
    return memo[unit, arch]


def asset_base(entry):
    return "%s.%s.%s" % (entry["unit"], entry["arch"], entry["key"][:12])


def pack_arch(name):
    """The slice in the name of a pack, <unit>.<arch>.<key12>.tar.zst (the name of a unit can have dots)."""
    return name[:-len(".tar.zst")].split(".")[-2]


def store_tag(cfg, unit, arch):
    """The release that holds a unit: one per group and slice, so that a job publishes with a few calls, the plan lists
    what is stored with a few more, and a release stays under the 1000 assets that GitHub allows."""
    return "ci--%s-%s" % (cfg["units"][unit].get("group", unit), arch)


def asset_url(repo, tag, name):
    return "https://github.com/%s/releases/download/%s/%s" % (repo, tag, name)


def probe(url, attempts=4):
    # A ranged GET: release downloads redirect to a signed URL that may refuse HEAD. GitHub answers 5xx
    # now and then: ask again, a miss reported by mistake would rebuild a unit.
    req = urllib.request.Request(url, headers={"Range": "bytes=0-0"})
    for attempt in range(attempts):
        try:
            with urllib.request.urlopen(req, timeout=30):
                return True
        except urllib.error.HTTPError as e:
            if e.code == 404:
                return False
            if e.code < 500 or attempt == attempts - 1:
                raise
        except urllib.error.URLError:
            if attempt == attempts - 1:
                raise
        time.sleep(2 ** attempt)


def api_get(url, attempts=4):
    req = urllib.request.Request(url, headers={"Authorization": "Bearer " + os.environ["GH_TOKEN"], "Accept": "application/vnd.github+json"})
    for attempt in range(attempts):
        try:
            with urllib.request.urlopen(req, timeout=30) as r:
                return json.load(r)
        except urllib.error.HTTPError as e:
            if e.code == 404:
                return None
            if (e.code < 500 and e.code != 429) or attempt == attempts - 1:
                raise
        except (urllib.error.URLError, ConnectionError, TimeoutError):
            if attempt == attempts - 1:
                raise
        time.sleep(2 ** (attempt + 1))


def release_listing(repo, tag):
    """The assets of a release (a few calls, whatever their number), as the API gives them; None: the release is
    not there."""
    release = api_get("https://api.github.com/repos/%s/releases/tags/%s" % (repo, tag))
    if release is None:
        return None
    assets, page = [], 1
    while True:
        batch = api_get("https://api.github.com/repos/%s/releases/%d/assets?per_page=100&page=%d" % (repo, release["id"], page)) or []
        assets += batch
        if len(batch) < 100:
            return assets
        page += 1


def release_assets(repo, tag):
    """The names of the assets of a release; None: the release is not there."""
    assets = release_listing(repo, tag)
    return None if assets is None else {x["name"] for x in assets}


def base_units(cfg):
    """The units that one job of a slice builds for all the later ones: those that "base" in units.json names and the
    units of directories that they depend on. frameworks.json does not list foundation for the frameworks outside the
    base that link it, so their `hard` does not bring it."""
    if not cfg.get("base"):
        return set()
    if "base_units" not in cfg:
        bad = [n for n in cfg["base"] if cfg["units"].get(n, {}).get("mode") != "unit"]
        if bad:
            sys.exit('units.json: "base" names %s: not a unit of mode "unit"' % ", ".join(bad))
        seen, todo = set(), list(cfg["base"])
        while todo:
            d = todo.pop()
            if d not in seen:
                seen.add(d)
                todo += cfg["units"][d].get("hard", [])
        cfg["base_units"] = {d for d in seen if cfg["units"][d].get("mode") == "unit"}
    return cfg["base_units"]


def job_group(cfg, unit):
    """The group of the job that builds a unit; the store keeps the unit in the release of its own group."""
    return "base" if unit in base_units(cfg) else cfg["units"][unit].get("group", unit)


def layer_of(cfg, unit, memo=None):
    """The job layer of a unit: after its dependencies, at most MAX_LAYERS - 2 (the units deeper than that build
    what they link against that is not restored, as every unit that it depends on may be at the same layer); the
    rest of the tree and leaf units are last. The base is at layer 2 and the other frameworks come after it."""
    memo = {} if memo is None else memo
    if unit not in memo:
        u, base = cfg["units"][unit], base_units(cfg)
        deps = [d for d in u.get("hard", []) if not cfg["units"][d].get("pseudo")]
        natural = 1 + max((layer_of(cfg, d, memo) for d in deps), default=-1)
        if base and u.get("group") == "fw":
            natural = max(natural, 3)
        if unit == "rest" or u.get("leaf"):
            memo[unit] = MAX_LAYERS - 1
        else:
            memo[unit] = 2 if unit in base else min(natural, MAX_LAYERS - 2)
    return memo[unit]


def imported_closure(cfg, units, arch=None):
    """Every unit that the jobs of these units restore: all that they depend on, directly or through others, that is at
    an earlier layer (those at the layer of the unit, which only the cap makes, are built in the job). A framework,
    a unit of the base, or one that depends on a unit of the base, restores the whole base. The given units are never
    among the restored ones."""
    memo, out, base = {}, set(), base_units(cfg)
    for u in units:
        mine, seen, todo = layer_of(cfg, u, memo), set(), list(cfg["units"][u].get("hard", []))
        if cfg["units"][u].get("imports_all"):
            # the rest of the tree builds and installs what is not a unit, so every unit is imported, though its key
            # depends on the ones it links against only
            todo += [n for n, x in cfg["units"].items() if x.get("mode") in IMPORTED_MODES]
        if u in base or cfg["units"][u].get("group") == "fw":
            todo += base
        while todo:
            d = todo.pop()
            if d in seen or cfg["units"][d].get("pseudo") or (arch and not has_slice(cfg, d, arch)):
                continue
            seen.add(d)
            todo += cfg["units"][d].get("hard", [])
            if d in base:
                todo += base - seen
        out |= {d for d in seen if layer_of(cfg, d, memo) < mine or {u, d} <= base}
    return out - set(units)


def check_plan(cfg, entries, layers):
    """What the jobs rely on: every dependency of a unit that has to be built is in the store or built by a job of
    an earlier layer (or, in the base, by the same job), every unit it restores has an entry for its slice, what a job
    restores from its own layer is in the store, and no two jobs name their artifact alike (the second would replace
    the first)."""
    by = {(e["unit"], e["arch"]): e for e in entries}
    problems = []
    for e in entries:
        if e["hit"]:
            continue
        u = cfg["units"][e["unit"]]
        for d in u.get("hard", []):
            if cfg["units"][d].get("pseudo"):
                continue
            if not has_slice(cfg, d, e["arch"]):
                continue
            dep = by.get((d, slice_of(cfg, d, e["arch"])))
            if dep is None:
                problems.append("%s %s needs %s, which has no entry for its slice" % (e["unit"], e["arch"], d))
            elif cfg["units"][d].get("leaf"):
                problems.append("%s %s depends on leaf unit %s, which cannot be imported" % (e["unit"], e["arch"], d))
            elif dep["layer"] > e["layer"] or (dep["layer"] == e["layer"] and e["layer"] != MAX_LAYERS - 2
                                               and not {d, e["unit"]} <= base_units(cfg)):
                problems.append("%s %s (layer %d) needs %s (layer %d), which is not built before it"
                                % (e["unit"], e["arch"], e["layer"], d, dep["layer"]))
        # what the job restores (cmd_restore_deps), which for `rest` is every unit that has the slice
        for d in sorted(imported_closure(cfg, [e["unit"]], e["arch"])):
            if cfg["units"][d].get("mode", "install") != "install" and (d, slice_of(cfg, d, e["arch"])) not in by:
                problems.append("%s %s restores %s, which has no entry for its slice" % (e["unit"], e["arch"], d))
    for j in (j for layer in layers for j in layer):
        for d in sorted(imported_closure(cfg, json.loads(j["units"]), j["arch"])):
            dep = by.get((d, slice_of(cfg, d, j["arch"])))
            if dep and dep["layer"] == j["layer"] and not dep["hit"]:
                problems.append("the %s job of %s restores %s of its own layer, which is not in the store"
                                % (j["group"], j["arch"], d))
    names = collections.Counter((j["arch"], j["layer"], j["group"], j["shard"]) for layer in layers for j in layer)
    problems += ["two jobs would upload the artifact %s" % (k,) for k, n in names.items() if n > 1]
    if problems:
        sys.exit("the plan is inconsistent:\n  " + "\n  ".join(problems))


def cmd_plan(a):
    cfg = load_units(a.units)
    env = env_id()
    memo, entries, groups, native_jobs, listed = {}, [], {}, [], {}
    for unit, u in cfg["units"].items():
        if u.get("pseudo"):
            continue
        for arch in u["arches"]:
            e = unit_key(cfg, unit, "x86_64" if arch in FIXED_SLICES else arch, env, memo)
            name = asset_base(e) + ".tar.zst"
            tag = store_tag(cfg, unit, arch)
            if a.no_store:
                hit = False
            elif os.environ.get("GH_TOKEN"):
                if tag not in listed:
                    listed[tag] = release_assets(a.store_repo, tag)
                hit = name in (listed[tag] or ())
            else:
                hit = probe(asset_url(a.store_repo, tag, name))
            layer = layer_of(cfg, unit)
            entries.append({"unit": unit, "arch": arch, "key": e["key"], "base": asset_base(e), "tag": tag, "hit": hit,
                            "layer": layer, "mode": u.get("mode", "install"), "native": bool(u.get("native"))})
            if not hit:
                if u.get("native"):
                    native_jobs.append({"group": u.get("group", unit), "arch": arch, "layer": layer, "shard": 0,
                                        "units": json.dumps([unit]),
                                        "runs_on": "ubuntu-24.04-arm" if arch == "arm64" else "ubuntu-latest"})
                else:
                    build_arch = u.get("built_with", arch) if arch in FIXED_SLICES else arch
                    groups.setdefault((layer, job_group(cfg, unit), build_arch), []).append(unit)
    # A unit is built after the units it depends on: one list of jobs per layer, and one such list of layers per
    # slice, which are separate pipelines (no unit imports a unit of another slice). A group of units of one layer
    # is cut into shards of about the same cost, one job each.
    table = load_table(a.units)
    pipelines = {}
    for (ly, g, ar), us in sorted(groups.items()):
        if ly >= MAX_LAYERS:
            sys.exit("more than %d layers of units" % MAX_LAYERS)
        pipeline = pipelines.setdefault(ar, [[] for _ in range(MAX_LAYERS)])
        for k, shard in shards_of(cfg, g, ly, sorted(set(us)), table):
            pipeline[ly].append({"group": g, "arch": ar, "layer": ly, "shard": k, "units": json.dumps(shard)})
    for ar in cfg["pipeline_arches"]:
        pipelines.setdefault(ar, [[] for _ in range(MAX_LAYERS)])
    check_plan(cfg, entries, [layer for p in pipelines.values() for layer in p] + [native_jobs])
    print(json.dumps({"env": env, "entries": entries, "pipelines": pipelines, "native": native_jobs}, indent=1))


def load_costs(units_path):
    path = os.path.join(os.path.dirname(os.path.abspath(units_path)), "costs.json")
    return json.load(open(path)) if os.path.exists(path) else {}


def lpt(units, costs, n):
    """Cut the units into n lists of about the same cost: the dearest first, each into the lightest list."""
    bins = [[0.0, []] for _ in range(n)]
    for u in sorted(units, key=lambda x: (-costs.get(x, DEFAULT_COST), x)):
        lightest = min(bins, key=lambda b: b[0])
        lightest[0] += costs.get(u, DEFAULT_COST)
        lightest[1].append(u)
    return [sorted(b[1]) for b in bins]


def shard_count(cfg, group, layer):
    """How many shards the units of a group are cut into at a layer: "<group>/<layer>" of units.json, else "<group>"."""
    shards = cfg.get("shards", {})
    return shards.get("%s/%d" % (group, layer), shards.get(group, 1))


def make_shard_table(cfg, costs):
    """The shard of every unit, from all the units of its group and layer (not from the ones that happen to be
    missing): written to shards.json and committed, so that the shard of a unit does not change when others are
    added, removed or rebuilt. A unit that is not in the table has a shard from a hash of its name."""
    table = {}
    for group in sorted({key.split("/")[0] for key in cfg.get("shards", {})}):
        by_layer = collections.defaultdict(list)
        for name, u in cfg["units"].items():
            if not u.get("pseudo") and job_group(cfg, name) == group:
                by_layer[layer_of(cfg, name)].append(name)
        for layer, units in sorted(by_layer.items()):
            for k, shard in enumerate(lpt(units, costs, shard_count(cfg, group, layer))):
                table.update({u: k for u in shard})
    return table


def shard_of(cfg, group, layer, unit, table):
    n = shard_count(cfg, group, layer)
    return table.get(unit, zlib.crc32(unit.encode()) % n) % n


def shards_of(cfg, group, layer, units, table):
    """The jobs of the units that have to be built: the units of one shard make one job. A shard with no unit to
    build makes no job, and the shard of a unit is its own (shards.json), whatever else is built."""
    by_shard = collections.defaultdict(list)
    for u in units:
        by_shard[shard_of(cfg, group, layer, u, table)].append(u)
    return sorted(by_shard.items())


def load_table(units_path):
    path = os.path.join(os.path.dirname(os.path.abspath(units_path)), "shards.json")
    return json.load(open(path)) if os.path.exists(path) else {}


def cmd_shards(a):
    cfg = load_units(a.units)
    table = make_shard_table(cfg, load_costs(a.units))
    path = os.path.join(os.path.dirname(os.path.abspath(a.units)), "shards.json")
    with open(path, "w") as f:
        f.write("{\n" + ",\n".join("  %s: %d" % (json.dumps(u), table[u]) for u in sorted(table)) + "\n}\n")
    print("%d units in %d shards" % (len(table), len(set(table.values()))))


def run(cmd, **kw):
    subprocess.run(cmd, check=True, **kw)


def key_of_plan(e, plan_path):
    """The key the plan gave the unit: the job that builds it may run on another runner image than the
    plan job did, and must name its result as the jobs that restore it expect."""
    if plan_path and os.path.exists(plan_path):
        for entry in json.load(open(plan_path))["entries"]:
            if (entry["unit"], entry["arch"]) == (e["unit"], e["arch"]):
                return dict(e, key=entry["key"])
        sys.exit("%s %s is not in the plan" % (e["unit"], e["arch"]))
    return e


def cmd_build(a):
    cfg = load_units(a.units)
    u = cfg["units"][a.unit]
    e = key_of_plan(unit_key(cfg, a.unit, a.arch, env_id()), a.plan)
    mode = u.get("mode", "install")
    if mode == "unit":
        return build_unit(a, cfg, u, e)
    if mode != "install":
        return build_tree_unit(a, cfg, u, e, mode)
    stage = os.path.join(a.out, "stage", a.unit)
    shutil.rmtree(stage, ignore_errors=True)
    os.makedirs(stage)
    for f in u.get("files", []):
        dst = os.path.join(stage, f["to"])
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copy2(os.path.join(a.build, f["from"]), dst)
    if e["arch"] == "i386":
        optional_executables(a.build)
    if u.get("rest"):
        install_rest(a.build, cfg, stage)
        installs = []
    else:
        dirs = list(u.get("install_dirs", []))
        if u.get("install_dirs_file"):
            dirs += unit_dirs_from_file(a.build, u["install_dirs_file"])
        installs = [(d, c) for d in dirs for c in install_components(a.build, d)]
        installs += [(i["dir"], i["component"]) for i in u.get("install", [])]
        for d, c in installs:
            install_component(a.build, d, c, os.path.join(stage, c))
        if installs:
            check_components(a.build, u, stage, installs, dirs)
    if e["arch"] == "i386":
        keep = fat_executables(a.build)
        drop_executables(stage, keep)
        if u.get("rest"):
            present = {f for _, _, fs in os.walk(stage) for f in fs}
            print("fat executables without an i386 file in the tree: %s" % (" ".join(sorted(keep - present)) or "none"))
    names = sorted(os.path.relpath(os.path.join(d, f), stage) for d, _, fs in os.walk(stage) for f in fs)
    if not names:
        # a library that is only linked into others installs nothing; the empty file keeps the pack and the
        # unit's key stored, and is no component directory
        print("%s installs no files" % a.unit)
        open(os.path.join(stage, ".empty"), "w").close()
        names = [".empty"]
    base = asset_base(e)
    os.makedirs(os.path.join(a.out, "assets", a.unit), exist_ok=True)
    pack = os.path.join(a.out, "assets", a.unit, base + ".tar.zst")
    run(["tar", "--zstd", "-cf", pack, "-C", stage, "."])
    manifest = {"schema": SCHEMA, "unit": a.unit, "arch": e["arch"], "key": e["key"], "inputs": e["inputs"],
                "files": len(names), "size": os.path.getsize(pack), "build_seconds": a.seconds,
                "run": os.environ.get("GITHUB_RUN_ID", ""), "image": os.environ.get("ImageVersion", "")}
    json.dump(manifest, open(os.path.join(a.out, "assets", a.unit, base + ".json"), "w"), indent=1)
    print("%s %s: %d files, %d bytes, key %s" % (a.unit, e["arch"], len(names), manifest["size"], e["key"][:12]))


def install_component(build, dir, component, dest):
    """Run the install script of one directory for one component into dest; component "*": all of them."""
    cmd = ["cmake", "-DCMAKE_INSTALL_PREFIX=/usr", "-DCMAKE_INSTALL_CONFIG_NAME=RelWithDebInfo"]
    if component != "*":
        cmd.append("-DCOMPONENT=" + component)
    run(cmd + ["-P", os.path.join(build, dir, "cmake_install.cmake")],
        env=dict(os.environ, DESTDIR=os.path.abspath(dest)), stdout=subprocess.DEVNULL)


def tree_files(root):
    return {os.path.relpath(os.path.join(d, f), root) for d, ds, fs in os.walk(root) for f in fs + [x for x in ds if os.path.islink(os.path.join(d, x))]}


def install_components(build, dir):
    """The components a directory (and the directories under it) installs to, from the install scripts."""
    todo, seen, found = [os.path.join(build, dir, "cmake_install.cmake")], set(), set()
    while todo:
        script = todo.pop()
        if script in seen or not os.path.exists(script):
            continue
        seen.add(script)
        text = open(script).read()
        found |= set(re.findall(r'CMAKE_INSTALL_COMPONENT STREQUAL "([^"]+)"', text))
        todo += re.findall(r'include\("([^"]+cmake_install\.cmake)"\)', text)
    return sorted(found)


MH_EXECUTE = 2


def macho_filetype(path):
    with open(path, "rb") as f:
        head = f.read(16)
    if len(head) < 16 or head[:4] not in (b"\xce\xfa\xed\xfe", b"\xcf\xfa\xed\xfe"):
        return None
    return int.from_bytes(head[12:16], "little")


def fat_executables(build):
    """File names of the executables that the build of all slices gives the 32-bit slice too (make_fat)."""
    path = os.path.join(build, "fat-executables.txt")
    return set(open(path).read().split()) if os.path.exists(path) else set()


def drop_executables(stage, keep=()):
    """A build of the i386 slice alone makes i386 executables of all programs, and the build of all slices has
    that slice only for the ones made with make_fat: leave out the others, their dSYM files and their uuid links."""
    removed = set()
    for d, _, fs in os.walk(stage):
        for f in fs:
            p = os.path.join(d, f)
            if f not in keep and not os.path.islink(p) and macho_filetype(p) == MH_EXECUTE:
                os.remove(p)
                removed.add(f)
    for d, ds, fs in os.walk(stage):
        for name in fs + ds:
            p = os.path.join(d, name)
            if name.endswith(".dSYM") and name[:-5] in removed:
                shutil.rmtree(p) if os.path.isdir(p) and not os.path.islink(p) else os.remove(p)
            elif os.path.islink(p) and os.path.basename(os.readlink(p)).endswith(".dSYM") and os.path.basename(os.readlink(p))[:-5] in removed:
                os.remove(p)


def unit_dirs_from_file(build, name):
    """The directories a unit built, as the ninja targets (<dir>/all) that its export wrote."""
    return [t[:-4] for t in open(os.path.join(build, name)).read().split() if t.endswith("/all")]


def claimed_dirs(cfg, build):
    """Every directory that a unit other than the rest of the tree installs from."""
    claimed = set()
    for u in cfg["units"].values():
        claimed |= set(u.get("install_dirs", []))
        if u.get("install_dirs_file") and os.path.exists(os.path.join(build, u["install_dirs_file"])):
            claimed |= set(unit_dirs_from_file(build, u["install_dirs_file"]))
    return claimed


def rest_scripts(build, claimed):
    """The install scripts of the tree that no unit installs: the walk from the top script over the include()s,
    which does not go into the directory of a unit."""
    todo, seen, out = [os.path.join(build, "cmake_install.cmake")], set(), []
    while todo:
        script = todo.pop()
        if script in seen or not os.path.exists(script):
            continue
        seen.add(script)
        if os.path.relpath(os.path.dirname(script), build) in claimed:
            continue
        out.append(script)
        todo += re.findall(r'include\("([^"]+cmake_install\.cmake)"\)', open(script).read())
    return out


def install_rest(build, cfg, stage):
    """Install the rest of the tree: each script alone (CMAKE_INSTALL_LOCAL_ONLY), for each component it knows."""
    from concurrent.futures import ThreadPoolExecutor
    jobs = []
    for script in rest_scripts(build, claimed_dirs(cfg, build)):
        for c in sorted(set(re.findall(r'CMAKE_INSTALL_COMPONENT STREQUAL "([^"]+)"', open(script).read()))):
            jobs.append((script, c))

    def one_component(component):
        # The scripts of one component run one after the other: several of them create the same symlink
        # (a framework's Frameworks link), and two at once fail with "File exists".
        dest = os.path.join(stage, component)
        for script, c in jobs:
            if c == component:
                run(["cmake", "-DCMAKE_INSTALL_PREFIX=/usr", "-DCMAKE_INSTALL_CONFIG_NAME=RelWithDebInfo", "-DCMAKE_INSTALL_LOCAL_ONLY=TRUE",
                     "-DCOMPONENT=" + c, "-P", script], env=dict(os.environ, DESTDIR=os.path.abspath(dest)), stdout=subprocess.DEVNULL)
    os.makedirs(stage, exist_ok=True)
    with ThreadPoolExecutor(max_workers=8) as pool:
        list(pool.map(one_component, sorted({c for _, c in jobs})))
    print("rest of the tree: %d install scripts, %d script/component runs" % (len({j[0] for j in jobs}), len(jobs)))


def check_components(build, u, stage, installs, dirs):
    """The components of a unit must be all it installs."""
    allfiles = set()
    for item in set(dirs) | {d for d, _ in installs}:
        with tempfile.TemporaryDirectory() as tmp:
            install_component(build, item, "*", tmp)
            allfiles |= tree_files(tmp)
    listed = set()
    for c in {c for _, c in installs}:
        listed |= tree_files(os.path.join(stage, c))
    if allfiles - listed:
        sys.exit("the unit installs files in components it does not list: " + " ".join(sorted(allfiles - listed)[:5]))


def pack_files(root, names, pack):
    with tempfile.NamedTemporaryFile("w") as listing:
        listing.write("\n".join(names) + "\n")
        listing.flush()
        run(["tar", "-I", "zstd -T0 -3", "-cf", pack, "-C", root, "--files-from", listing.name])


def buildtree_names(build, exclude, keep, root=None):
    """The files under root (the whole build tree by default), relative to the build tree, but the excluded ones."""
    names = []
    for d, dirs, fs in os.walk(root or build):
        for f in fs + [x for x in dirs if os.path.islink(os.path.join(d, x))]:
            rel = os.path.relpath(os.path.join(d, f), build)
            if any(fnmatch.fnmatch(rel, k) for k in keep) or not any(fnmatch.fnmatch(rel, x) for x in exclude):
                names.append(rel)
    return sorted(names)


PACK_EXCLUDE = ["*.o", "*.d", "*.dSYM", "*.dSYM/*", "*/CMakeFiles/*", "*/cmake_install.cmake", "*/CTestTestfile.cmake"]


def unit_buildtree_names(build, description, dirs, u):
    """What a unit puts in its pack of the build tree: its description, the files of its directories, and the
    "build_paths" of its definition, which its targets write outside their directories (the certificate bundle
    of openssl_certificates is made in <build>/certs and installed by the hostcerts directory of `rest`)."""
    names = [description]
    for d in dirs:
        names += buildtree_names(build, PACK_EXCLUDE, [], os.path.join(build, d))
    for p in u.get("build_paths", []):
        names += buildtree_names(build, [], [], os.path.join(build, p))
    return names


def build_unit(a, cfg, u, e):
    """A unit of directories: its files in the build tree (what the units that link against it import, and the
    description of its targets) under buildtree/, its install trees under install/<component>/."""
    build = os.path.abspath(a.build)
    stage = os.path.join(a.out, "stage", a.unit)
    shutil.rmtree(stage, ignore_errors=True)
    description = os.path.join("units", u["cmake_unit"] + ".cmake")
    if not os.path.exists(os.path.join(build, description)):
        sys.exit("%s: %s was not written" % (a.unit, description))
    dirs = unit_dirs_from_file(build, os.path.join("units", u["cmake_unit"] + ".targets"))
    names = unit_buildtree_names(build, description, dirs, u)
    for n in names:
        dst = os.path.join(stage, "buildtree", n)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        if os.path.islink(os.path.join(build, n)):
            os.symlink(os.readlink(os.path.join(build, n)), dst)
        else:
            shutil.copy2(os.path.join(build, n), dst)
    installs = [(d, c) for d in dirs for c in install_components(build, d)]
    if e["arch"] == "i386":
        optional_executables(a.build)
    for d, c in installs:
        install_component(build, d, c, os.path.join(stage, "install", c))
    if e["arch"] == "i386":
        keep = fat_executables(build)
        drop_executables(os.path.join(stage, "install"), keep)
    os.makedirs(os.path.join(stage, "install"), exist_ok=True)
    base = asset_base(e)
    os.makedirs(os.path.join(a.out, "assets", a.unit), exist_ok=True)
    pack = os.path.join(a.out, "assets", a.unit, base + ".tar.zst")
    # members named buildtree/... and install/... (not ./buildtree), which restore and collect extract by name
    run(["tar", "-I", "zstd -T0 -3", "-cf", pack, "-C", stage, "buildtree", "install"])
    manifest = {"schema": SCHEMA, "unit": a.unit, "arch": e["arch"], "key": e["key"], "inputs": e["inputs"], "mode": "unit",
                "build_files": len(names), "dirs": dirs, "size": os.path.getsize(pack), "build_seconds": a.seconds,
                "run": os.environ.get("GITHUB_RUN_ID", ""), "image": os.environ.get("ImageVersion", "")}
    json.dump(manifest, open(os.path.join(a.out, "assets", a.unit, base + ".json"), "w"), indent=1)
    shutil.rmtree(stage, ignore_errors=True)
    print("%s %s: %d build files, %d install trees, %d bytes, key %s" % (a.unit, e["arch"], len(names), len(installs), manifest["size"], e["key"][:12]))


def build_tree_unit(a, cfg, u, e, mode):
    """A unit that is packed as files of the build directory, not as an install tree."""
    build = os.path.abspath(a.build)
    if mode == "host-tools":
        root = os.path.join(build, "host-tools-build")
        names = [t.format(t=TRIPLES[e["arch"]]) for t in HOST_TOOLS]
        missing = [n for n in names if not os.path.exists(os.path.join(root, n))]
        if missing:
            sys.exit("%s: not built: %s" % (a.unit, " ".join(missing)))
    elif mode == "buildtree":
        root = build
        names = buildtree_names(build, u.get("pack_exclude", []), u.get("pack_keep", []))
        if not os.path.exists(os.path.join(build, "units", u["cmake_unit"] + ".cmake")):
            sys.exit("%s: units/%s.cmake was not written" % (a.unit, u["cmake_unit"]))
    else:
        sys.exit("%s: unknown mode %s" % (a.unit, mode))
    base = asset_base(e)
    os.makedirs(os.path.join(a.out, "assets", a.unit), exist_ok=True)
    pack = os.path.join(a.out, "assets", a.unit, base + ".tar.zst")
    pack_files(root, names, pack)
    manifest = {"schema": SCHEMA, "unit": a.unit, "arch": e["arch"], "key": e["key"], "inputs": e["inputs"],
                "mode": mode, "build_dir": build, "files": len(names), "size": os.path.getsize(pack),
                "build_seconds": a.seconds, "run": os.environ.get("GITHUB_RUN_ID", ""),
                "image": os.environ.get("ImageVersion", "")}
    json.dump(manifest, open(os.path.join(a.out, "assets", a.unit, base + ".json"), "w"), indent=1)
    print("%s %s: %d files, %d bytes, key %s" % (a.unit, e["arch"], len(names), manifest["size"], e["key"][:12]))


def job_units(cfg, units):
    return [(n, cfg["units"][n]) for n in json.loads(units)]


IMPORTED_MODES = ("buildtree", "unit")


def cmd_configure_args(a):
    """One argument per line, for `xargs -d '\\n' cmake -S . -B build`."""
    cfg = load_units(a.units)
    jobs = job_units(cfg, a.job_units)
    if any(u.get("native") for _, u in jobs):
        # the Linux part: built for the host architecture, no slices (debian/rules: debbuild-native)
        print("\n".join(list(cfg["cmake_args"]) + ["-DDARLING_BUILD_MACHO=OFF"]))
        return
    deps = imported_closure(cfg, [n for n, _ in jobs], a.arch)
    args = list(cfg["cmake_args"]) + ["-DDARLING_ARCHS=" + a.arch]
    if a.arch == "i386":
        args.append("-DDARLING_SKIP_EMPTY_SLICES=ON")  # the libraries of 64-bit code only have no i386 slice
    modes = {n: cfg["units"][n].get("mode", "install") for n in deps}
    modes.update({n: u.get("mode", "install") for n, u in jobs})
    if any(m == "host-tools" for m in modes.values()):
        args.append("-DDARLING_CROSS_BUILD=ON")
    if any(cfg["units"][d].get("mode") == "host-tools" for d in deps):
        args.append("-DDARLING_PREBUILT_TOOLS_DIR=" + os.path.abspath(a.tools_dir))
    prebuilt = sorted({cfg["units"][d]["cmake_unit"] for d in deps if cfg["units"][d].get("mode") in IMPORTED_MODES})
    if prebuilt:
        args.append("-DDARLING_PREBUILT_UNITS=" + ";".join(prebuilt))
    exported = sorted({u["cmake_unit"] for _, u in jobs if u.get("mode") in IMPORTED_MODES})
    if exported:
        args.append("-DDARLING_EXPORT_UNITS=" + ";".join(exported))
    job_names = {n for n, _ in jobs}
    if any(u.get("rest") or u.get("leaf") for _, u in jobs):
        skipped = sorted({u["cmake_unit"] for n, u in cfg["units"].items() if u.get("leaf") and n not in job_names})
        if skipped:
            args.append("-DDARLING_SKIP_UNITS=" + ";".join(skipped))
    print("\n".join(args))


def cmd_ninja_targets(a):
    cfg = load_units(a.units)
    targets = []
    for _, u in job_units(cfg, a.job_units):
        targets += u.get("ninja_targets", [])
        if u.get("ninja_all"):
            targets.append("all")
        if u.get("mode") in IMPORTED_MODES:
            targets += open(os.path.join(a.build, "units", u["cmake_unit"] + ".targets")).read().split()
    print("\n".join(targets))


EXE_RULE = re.compile(r"_EXECUTABLE_LINKER__(.+?)_(?:Debug|Release|RelWithDebInfo|MinSizeRel)")


def executable_names(build):
    """The names of the executable targets of a configured ninja build, from the names of their link rules."""
    out = subprocess.check_output(["ninja", "-C", build, "-t", "targets", "all"], text=True)
    return set(EXE_RULE.findall(out))


LIBRARY_LINK = re.compile(r"^\[\d+/\d+\] Linking \w+ (?:shared library|shared module|static library|object library) (\S+)", re.M)


def unbuilt_libraries(build, targets=("all",)):
    """What a dry run of ninja would still link as a library: after a build with failures, the libraries that
    did not come out (the failed outputs and all that depend on them are among the commands left)."""
    r = subprocess.run(["ninja", "-C", build, "-n", *targets], capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit("ninja -n failed (exit %d): %s" % (r.returncode, (r.stderr or r.stdout).strip()[:200]))
    return LIBRARY_LINK.findall(r.stdout)


def run_ninja(build, targets):
    proc = subprocess.Popen(["ninja", "-C", build, "-k", "0", *targets], stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True, errors="replace")
    failed = []
    for line in proc.stdout:
        sys.stdout.write(line)
        if line.startswith("FAILED:"):
            failed.append(line.split(None, 2)[-1].strip())
    return proc.wait(), failed


def cmd_ninja_run(a):
    """ninja for the targets of a job. Executables are built for the 64-bit slices only in the build of all
    slices, so the job of the i386 slice tolerates what fails to build as long as every library came out (an
    AppKit program does not build for i386). Any other slice that fails is run once more: some targets lack a
    dependency on one another (a Swift overlay and the libraries it auto-links), and the second run has them."""
    cfg = load_units(a.units)
    targets = []
    for _, u in job_units(cfg, a.job_units):
        targets += u.get("ninja_targets", [])
        if u.get("ninja_all"):
            targets.append("all")
        if u.get("mode") in IMPORTED_MODES:
            targets += open(os.path.join(a.build, "units", u["cmake_unit"] + ".targets")).read().split()
    if not targets:
        return
    rc, failed = run_ninja(a.build, targets)
    if rc == 0:
        return
    if a.arch != "i386":
        for attempt in (2, 3):
            print("ninja failed (%d outputs): %s; running it again (attempt %d of 3)" % (len(failed), " ".join(failed[:6]), attempt))
            rc, failed = run_ninja(a.build, targets)
            if rc == 0:
                print("it succeeded: the failed outputs of the first run lack a dependency")
                return
        sys.exit(rc)
    if not failed:
        sys.exit(rc)
    missing = unbuilt_libraries(a.build, targets)
    print("i386: %d failed outputs; libraries not built: %d" % (len(failed), len(missing)))
    if missing:
        print("\n".join(missing[:40]))
        sys.exit(rc)


def optional_executables(build):
    """Make the installs of executables (and their dSYM files) of an i386 build optional: it has none."""
    exes = executable_names(build)
    for d, _, fs in os.walk(build):
        if "cmake_install.cmake" not in fs:
            continue
        p = os.path.join(d, "cmake_install.cmake")
        text = open(p).read()
        new = []
        for line in text.split("\n"):
            if "TYPE EXECUTABLE FILES" in line:
                line = line.replace("TYPE EXECUTABLE FILES", "TYPE EXECUTABLE OPTIONAL FILES")
            elif "TYPE FILE FILES" in line:
                m = re.search(r'FILES "[^"]*/([^/"]+)\.dSYM"', line)
                if m and m.group(1) in exes:
                    line = line.replace("TYPE FILE FILES", "TYPE FILE OPTIONAL FILES")
            new.append(line)
        if new != text.split("\n"):
            open(p, "w").write("\n".join(new))


def fetch_pack(a, plan, cfg, d):
    """The pack of a unit: built earlier in this run, or from the store."""
    e = plan[d, slice_of(cfg, d, a.arch)]
    pack = os.path.join(a.built, d, e["base"] + ".tar.zst")
    if not os.path.exists(pack):
        if not e["hit"]:
            sys.exit("%s %s: neither built before this job nor in the store" % (d, a.arch))
        cmd_fetch(argparse.Namespace(tag=e["tag"], base=e["base"], out=os.path.join(a.work, "store", d), store_repo=a.store_repo))
        pack = os.path.join(a.work, "store", d, e["base"] + ".tar.zst")
    return pack


def cmd_restore_deps(a):
    cfg = load_units(a.units)
    plan = {(e["unit"], e["arch"]): e for e in json.load(open(a.plan))["entries"]}
    build = os.path.abspath(a.build)
    deps = sorted(imported_closure(cfg, [n for n, _ in job_units(cfg, a.job_units)], a.arch))
    for d in deps:
        mode = cfg["units"][d].get("mode", "install")
        if mode == "install":
            continue
        pack = fetch_pack(a, plan, cfg, d)
        dest = a.tools_dir if mode == "host-tools" else build
        os.makedirs(dest, exist_ok=True)
        if mode == "unit":
            run(["tar", "-I", "zstd -d", "-xf", pack, "-C", dest, "--strip-components=1", "buildtree"])
        else:
            run(["tar", "-I", "zstd -d", "-xf", pack, "-C", dest])
        print("%s %s: unpacked into %s" % (d, a.arch, dest))


def gh(*args, timeout=120):
    try:
        return subprocess.run(["gh", *args], check=False, capture_output=True, text=True, timeout=timeout)
    except subprocess.TimeoutExpired:
        return subprocess.CompletedProcess(["gh", *args], 124, "", "timed out after %ds" % timeout)


def retry_gh(args, attempts=6, what="", stop_on=(), timeout=120):
    """gh with an answer: the API refuses now and then (5xx) and, when many assets are published, with its rate limit
    (1000 requests an hour for the token of a job): then wait for the limit to be reset."""
    for attempt in range(attempts):
        r = gh(*args, timeout=timeout)
        if r.returncode == 0 or any(s in r.stderr for s in stop_on):
            return r
        print("%s failed (%s), attempt %d of %d" % (what or args[0], r.stderr.strip()[:200] or ("exit %d" % r.returncode), attempt + 1, attempts), flush=True)
        if attempt == attempts - 1:
            break
        err = r.stderr.lower()
        if "secondary rate limit" in err:
            time.sleep(min(60 * (attempt + 1), 300))
        elif "rate limit" in err:
            limit = gh("api", "rate_limit", "--jq", ".resources.core.reset")
            wait = int(limit.stdout.strip() or 0) - int(time.time()) if limit.returncode == 0 else 60
            time.sleep(min(max(wait, 30) + 5, 3700))
        else:
            time.sleep(min(5 * 2 ** attempt, 60))
    return r


MAX_ASSETS = 1000  # what GitHub allows a release
HEADROOM = 300  # so that not every run has to delete


def stale_assets(assets, keep, need):
    """The assets to delete so that `need` more fit in a release, and a headroom besides: the oldest ones that the plan
    of this run does not name (the packs of earlier keys). None when the stale ones are too few for `need`."""
    free = MAX_ASSETS - len(assets)
    if free >= need + HEADROOM:
        return []
    stale = sorted((x for x in assets if x["name"] not in keep), key=lambda x: x["updated_at"])
    if free + len(stale) < need:
        return None
    return stale[:need + HEADROOM - free]


def make_room(repo, tag, need, keep):
    assets = release_listing(repo, tag) or []
    victims = stale_assets(assets, keep, need)
    if victims is None:
        sys.exit("%s holds %d assets, too many of them the packs of this plan, for %d more" % (tag, len(assets), need))
    gone = ("Not Found", "HTTP 404")
    for x in victims:
        r = retry_gh(["api", "-X", "DELETE", "repos/%s/releases/assets/%d" % (repo, x["id"])],
                     what="delete " + x["name"], stop_on=gone)
        if r.returncode != 0 and not any(s in r.stderr for s in gone):  # another job of the group deleted it first
            sys.exit("could not delete %s from %s: %s" % (x["name"], tag, r.stderr))
    if victims:
        print("%s: %d packs of earlier keys deleted to make room" % (tag, len(victims)), flush=True)


def publish_release(repo, tag, files, keep):
    """Upload packs to one release: one call to find or make it, one for every 25 packs."""
    if gh("release", "view", tag, "-R", repo).returncode != 0:
        r = retry_gh(["release", "create", tag, "-R", repo, "--prerelease", "--latest=false", "--title", tag,
                      "--target", os.environ["GITHUB_SHA"], "--notes", "Build artifacts of the subrepo CI, keyed by content."],
                     what="create " + tag)
        if r.returncode != 0 and gh("release", "view", tag, "-R", repo).returncode != 0:
            sys.exit("could not create the release %s: %s" % (tag, r.stderr))
    make_room(repo, tag, len(files), keep)
    for i in range(0, len(files), 25):
        r = retry_gh(["release", "upload", tag, "-R", repo, "--clobber", *files[i:i + 25]],
                     what="upload to " + tag, timeout=300)
        if r.returncode != 0:
            sys.exit("upload to %s failed: %s" % (tag, r.stderr))
    print("%s: %d packs published" % (tag, len(files)), flush=True)


def cmd_publish(a):
    """Upload the packs under a.assets/<unit>/, one release per group and slice. A release that fails does not keep the
    others from being published, but fails the command."""
    cfg = load_units(a.units)
    by_tag = collections.defaultdict(list)
    for unit in sorted(os.listdir(a.assets)):
        for f in sorted(os.listdir(os.path.join(a.assets, unit))):
            if f.endswith(".tar.zst"):
                by_tag[store_tag(cfg, unit, pack_arch(f))].append(os.path.join(a.assets, unit, f))
    keep = {e["base"] + ".tar.zst" for e in json.load(open(a.plan))["entries"]}
    failed = []
    for tag, files in sorted(by_tag.items()):
        try:
            publish_release(a.store_repo, tag, files, keep)
        except (SystemExit, OSError) as e:  # OSError: what listing a release raises when the API refuses
            print("%s: %s" % (tag, e), flush=True)
            failed.append(tag)
    if failed:
        sys.exit("not published: " + ", ".join(failed))


def cmd_fetch(a, attempts=6):
    """A pack of the store. The public download does not count against the API limit of the token; the token is for when
    it keeps failing."""
    name = a.base + ".tar.zst"
    url = asset_url(a.store_repo, a.tag, name)
    os.makedirs(a.out, exist_ok=True)
    for attempt in range(attempts):
        try:
            urllib.request.urlretrieve(url, os.path.join(a.out, name))
            return
        except urllib.error.HTTPError as e:
            if e.code == 404:
                sys.exit(3)
            if e.code < 500 and e.code != 429:
                raise
        except (urllib.error.URLError, ConnectionError, TimeoutError):
            pass
        if attempt >= attempts - 3 and os.environ.get("GH_TOKEN") and shutil.which("gh"):
            if gh("release", "download", a.tag, "-R", a.store_repo, "-p", name, "-D", a.out, "--clobber", timeout=300).returncode == 0:
                return
        time.sleep(min(2 ** (attempt + 1), 30))
    sys.exit("could not download %s from %s" % (name, a.tag))


def cmd_restore(a):
    plan = json.load(open(a.plan))
    only_unit = getattr(a, "only_unit", "")
    only_arch = getattr(a, "only_arch", "")
    native_arch = getattr(a, "native_arch", "")
    for e in plan["entries"]:
        if e["mode"] == "buildtree":
            continue  # a build directory overlay for the jobs that build, not part of the result
        if only_unit and e["unit"] != only_unit:
            continue
        if only_arch and e["arch"] != only_arch:
            continue
        if native_arch and e.get("native") and e["arch"] != native_arch:
            continue
        pack = os.path.join(a.built, e["unit"], e["base"] + ".tar.zst")
        if not os.path.exists(pack):
            if e["hit"]:
                cmd_fetch(argparse.Namespace(tag=e["tag"], base=e["base"], out=os.path.join(a.work, "store"), store_repo=a.store_repo))
                pack = os.path.join(a.work, "store", e["base"] + ".tar.zst")
            else:
                sys.exit("%s %s: not built and not in the store" % (e["unit"], e["arch"]))
        dst = os.path.join(a.out, e["unit"], e["arch"])
        os.makedirs(dst)
        if e["mode"] == "unit":  # the install trees are the part of the pack under install/
            run(["tar", "-I", "zstd -d", "-xf", pack, "-C", dst, "--strip-components=1", "install"])
        else:
            run(["tar", "-I", "zstd -d", "-xf", pack, "-C", dst])
        print("%s %s: %s" % (e["unit"], e["arch"], "store" if e["hit"] else "built in this run"))


def is_macho(path):
    if os.path.islink(path) or not os.path.isfile(path):
        return False
    with open(path, "rb") as f:
        return f.read(4) in MACHO_MAGICS


def file_hash(path):
    return hashlib.sha256(open(path, "rb").read()).hexdigest()


def cmd_merge(a):
    """Join slice trees: Mach-O files with lipo, any other file must be identical where several trees have it."""
    rels = {}
    for tree in a.trees:
        for d, ds, fs in os.walk(tree):
            for f in fs + [x for x in ds if os.path.islink(os.path.join(d, x))]:
                p = os.path.join(d, f)
                rels.setdefault(os.path.relpath(p, tree), []).append(p)
    from concurrent.futures import ThreadPoolExecutor

    def join(item):
        rel, srcs = item
        dst = os.path.join(a.out, rel)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        if a.exclusive and os.path.lexists(dst):
            # Two units may install the same path (a symlink such as System/Volumes/Data is made by the install
            # script of several directories, as in a build of everything), but only the same thing.
            same = (os.path.islink(dst) and os.path.islink(srcs[0]) and os.readlink(dst) == os.readlink(srcs[0])) or \
                   (not os.path.islink(dst) and not os.path.islink(srcs[0]) and os.path.isfile(dst) and file_hash(dst) == file_hash(srcs[0]))
            # generated data (take-first) may differ too: the i386 slice of `rest` builds the certificate bundle that the
            # units of the other slices make, in another order; the one written first stays
            if not same and not any(fnmatch.fnmatch(rel, pat) for pat in a.take_first):
                sys.exit("%s: another unit installs it too, as something else" % rel)
            return
        if os.path.islink(srcs[0]):
            if len({os.readlink(s) for s in srcs}) != 1 or not all(os.path.islink(s) for s in srcs):
                sys.exit("%s: symlinks differ between slices" % rel)
            os.symlink(os.readlink(srcs[0]), dst)
        elif len(srcs) > 1 and len({file_hash(s) for s in srcs}) == 1:
            # the same file in every slice (the prebuilt Swift libraries are x86_64 only and installed as they are)
            shutil.copy2(srcs[0], dst)
        elif all(is_macho(s) for s in srcs) and len(srcs) > 1:
            run([a.lipo, "-create", *srcs, "-output", dst])
            shutil.copymode(srcs[0], dst)
        elif len(srcs) > 1 and len({file_hash(s) for s in srcs}) != 1:
            # generated from the build machine, not from the slice (the index of the host's CA certificates, made at
            # the time the job ran): the first tree's is the one
            if not any(fnmatch.fnmatch(rel, pat) for pat in a.take_first):
                sys.exit("%s: differs between slices and is not a Mach-O file" % rel)
            shutil.copy2(srcs[0], dst)
        else:
            shutil.copy2(srcs[0], dst)

    # lipo copies each slice unchanged, so the signature in it stays valid; check it did
    def check(item):
        rel, srcs = item
        if len(srcs) > 1 and is_macho(srcs[0]) and len({file_hash(x) for x in srcs}) > 1:
            for s in srcs:
                arch = subprocess.check_output([a.lipo, "-archs", s], text=True).split()[0]
                with tempfile.TemporaryDirectory() as tmp:
                    thin, source = os.path.join(tmp, "thin"), os.path.join(tmp, "source")
                    run([a.lipo, "-thin", arch, os.path.join(a.out, rel), "-output", thin])
                    # a slice of a framework may itself be a fat file with the one slice
                    if open(s, "rb").read(4) in FAT_MAGICS:
                        run([a.lipo, "-thin", arch, s, "-output", source])
                    else:
                        source = s
                    if file_hash(thin) != file_hash(source):
                        sys.exit("%s: the %s slice changed in the merge" % (rel, arch))

    items = sorted(rels.items())
    with ThreadPoolExecutor(max_workers=8) as pool:
        list(pool.map(join, items))
        list(pool.map(check, items))
    print("merged %d files from %d trees" % (len(rels), len(a.trees)))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--units", default=os.path.join(os.path.dirname(__file__), "units.json"))
    sub = p.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("plan")
    s.add_argument("--store-repo", required=True)
    s.add_argument("--no-store", action="store_true")
    s.set_defaults(fn=cmd_plan)
    s = sub.add_parser("build")
    s.add_argument("--unit", required=True)
    s.add_argument("--arch", required=True)
    s.add_argument("--build", required=True)
    s.add_argument("--out", required=True)
    s.add_argument("--seconds", type=int, default=0)
    s.add_argument("--plan", default="")
    s.set_defaults(fn=cmd_build)
    s = sub.add_parser("publish")
    s.add_argument("--assets", required=True)
    s.add_argument("--plan", required=True, help="plan.json: its packs are never deleted to make room")
    s.add_argument("--store-repo", required=True)
    s.set_defaults(fn=cmd_publish)
    s = sub.add_parser("fetch")
    s.add_argument("--tag", required=True)
    s.add_argument("--base", required=True)
    s.add_argument("--out", required=True)
    s.add_argument("--store-repo", required=True)
    s.set_defaults(fn=cmd_fetch)
    for name, fn in (("configure-args", cmd_configure_args), ("ninja-targets", cmd_ninja_targets), ("ninja-run", cmd_ninja_run), ("restore-deps", cmd_restore_deps)):
        s = sub.add_parser(name)
        s.add_argument("--job-units", required=True, help="JSON list of the units the job builds")
        s.add_argument("--arch", default="")
        s.add_argument("--tools-dir", default="prebuilt/toolchain")
        s.add_argument("--build", default="build")
        s.add_argument("--plan", default="plan/plan.json")
        s.add_argument("--built", default="built")
        s.add_argument("--work", default="work")
        s.add_argument("--store-repo", default="")
        s.set_defaults(fn=fn)
    s = sub.add_parser("shards", help="write shards.json, the shard of every unit")
    s.set_defaults(fn=cmd_shards)
    s = sub.add_parser("restore")
    s.add_argument("--plan", required=True)
    s.add_argument("--built", required=True)
    s.add_argument("--work", required=True)
    s.add_argument("--out", required=True)
    s.add_argument("--store-repo", required=True)
    s.add_argument("--only-unit", default="", help="restore only this unit")
    s.add_argument("--only-arch", default="", help="restore only this slice or host arch")
    s.add_argument("--native-arch", default="", help="for native units, restore only this host arch")
    s.set_defaults(fn=cmd_restore)
    s = sub.add_parser("merge")
    s.add_argument("--exclusive", action="store_true", help="fail when a file is already in --out")
    s.add_argument("--take-first", action="append", default=[], metavar="PATTERN",
                   help="a file of that path pattern that differs between the slices is not an error: the first tree's is used")
    s.add_argument("--lipo", required=True)
    s.add_argument("--out", required=True)
    s.add_argument("trees", nargs="+")
    s.set_defaults(fn=cmd_merge)
    a = p.parse_args()
    a.fn(a)


if __name__ == "__main__":
    main()
