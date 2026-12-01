#!/usr/bin/env python3
"""Helpers of the subrepo CI (.github/workflows/subrepo-*.yaml).

A unit (tools/ci/units.json) is built once per slice. Its install tree is stored as
<sha12>.<arch>.<key12>.tar.zst in the release ci--<unit> of the store repository, next to a
.json manifest. The key covers the git ids of the unit's paths, the keys of the units it
depends on, the environment and the build flags, so an unchanged unit is restored, not rebuilt.

  plan      keys of every unit and slice, probe the store, print the build matrix as JSON
  build     stage, pack and describe one unit built in a configured build directory
  publish   upload a packed unit to the store
  fetch     download a packed unit from the store (exit 3 on a miss)
  restore   unpack every unit of a plan, from this run's builds or else from the store
  merge     join the per-slice install trees of a unit into one universal tree
"""
import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import urllib.error
import urllib.request

SCHEMA = 1
MACHO_MAGICS = {b"\xfe\xed\xfa\xce", b"\xce\xfa\xed\xfe", b"\xfe\xed\xfa\xcf", b"\xcf\xfa\xed\xfe",
                b"\xca\xfe\xba\xbe", b"\xbe\xba\xfe\xca", b"\xca\xfe\xba\xbf", b"\xbf\xba\xfe\xca"}


def git_id(path):
    return subprocess.check_output(["git", "rev-parse", "HEAD:" + path], text=True).strip()


def sha256(obj):
    return hashlib.sha256(json.dumps(obj, sort_keys=True, separators=(",", ":")).encode()).hexdigest()


def load_units(path):
    cfg = json.load(open(path))
    if cfg.get("schema") != SCHEMA:
        sys.exit("units.json: unsupported schema")
    return cfg


def env_id():
    # The runner image pins the compilers and tools; debian/control the build dependencies.
    return os.environ.get("CI_ENV_ID") or "%s+%s" % (os.environ.get("ImageVersion", "unknown"), git_id("debian/control"))


def slice_of(cfg, unit, arch):
    return "host" if "host" in cfg["units"][unit]["arches"] else arch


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
        "hard": {d: unit_key(cfg, d, arch, env, memo)["key"] for d in u.get("hard", [])},
        "flags": cfg["cmake_args"] if u.get("darwin", True) else "host",
        "global": {p: git_id(p) for p in cfg["global_paths"]} if u.get("darwin", True) else {},
        # how the unit is built and packed: a fix to either invalidates what the old code stored
        "definition": u,
        "tool": git_id("tools/ci/subrepo_ci.py"),
    }
    key = sha256(inputs)
    first = sorted(u["paths"])[0]
    memo[unit, arch] = {"unit": unit, "arch": arch, "key": key, "sha12": git_id(first)[:12], "inputs": inputs}
    return memo[unit, arch]


def asset_base(entry):
    return "%s.%s.%s" % (entry["sha12"], entry["arch"], entry["key"][:12])


def asset_url(repo, unit, name):
    return "https://github.com/%s/releases/download/ci--%s/%s" % (repo, unit, name)


def probe(url):
    # A ranged GET: release downloads redirect to a signed URL that may refuse HEAD.
    req = urllib.request.Request(url, headers={"Range": "bytes=0-0"})
    try:
        with urllib.request.urlopen(req, timeout=30):
            return True
    except urllib.error.HTTPError as e:
        if e.code == 404:
            return False
        raise


def cmd_plan(a):
    cfg = load_units(a.units)
    env = env_id()
    memo, entries, groups = {}, [], {}
    for unit, u in cfg["units"].items():
        if u.get("pseudo"):
            continue
        for arch in u["arches"]:
            e = unit_key(cfg, unit, "x86_64" if arch == "host" else arch, env, memo)
            hit = probe(asset_url(a.store_repo, unit, asset_base(e) + ".tar.zst")) if not a.no_store else False
            entries.append({"unit": unit, "arch": arch, "key": e["key"], "base": asset_base(e), "hit": hit})
            if not hit:
                build_arch = u.get("built_with", arch) if arch == "host" else arch
                groups.setdefault((u.get("group", unit), build_arch), []).append(unit)
    matrix = [{"group": g, "arch": ar, "units": json.dumps(sorted(set(us)))} for (g, ar), us in sorted(groups.items())]
    print(json.dumps({"env": env, "entries": entries, "matrix": matrix}, indent=1))


def run(cmd, **kw):
    subprocess.run(cmd, check=True, **kw)


def cmd_build(a):
    cfg = load_units(a.units)
    u = cfg["units"][a.unit]
    e = unit_key(cfg, a.unit, a.arch, env_id())
    stage = os.path.join(a.out, "stage", a.unit)
    shutil.rmtree(stage, ignore_errors=True)
    os.makedirs(stage)
    for f in u.get("files", []):
        dst = os.path.join(stage, f["to"])
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copy2(os.path.join(a.build, f["from"]), dst)
    for item in u.get("install", []):
        run(["cmake", "-DCOMPONENT=" + item["component"], "-DCMAKE_INSTALL_PREFIX=/usr",
             "-DCMAKE_INSTALL_CONFIG_NAME=RelWithDebInfo", "-P",
             os.path.join(a.build, item["dir"], "cmake_install.cmake")],
            env=dict(os.environ, DESTDIR=os.path.abspath(stage)), stdout=subprocess.DEVNULL)
    names = sorted(os.path.relpath(os.path.join(d, f), stage) for d, _, fs in os.walk(stage) for f in fs)
    if not names:
        sys.exit("%s: the install produced no files" % a.unit)
    base = asset_base(e)
    os.makedirs(os.path.join(a.out, "assets", a.unit), exist_ok=True)
    pack = os.path.join(a.out, "assets", a.unit, base + ".tar.zst")
    run(["tar", "--zstd", "-cf", pack, "-C", stage, "."])
    manifest = {"schema": SCHEMA, "unit": a.unit, "arch": e["arch"], "key": e["key"], "inputs": e["inputs"],
                "files": len(names), "size": os.path.getsize(pack), "build_seconds": a.seconds,
                "run": os.environ.get("GITHUB_RUN_ID", ""), "image": os.environ.get("ImageVersion", "")}
    json.dump(manifest, open(os.path.join(a.out, "assets", a.unit, base + ".json"), "w"), indent=1)
    print("%s %s: %d files, %d bytes, key %s" % (a.unit, e["arch"], len(names), manifest["size"], e["key"][:12]))


def gh(*args):
    return subprocess.run(["gh", *args], check=False, capture_output=True, text=True)


def cmd_publish(a):
    tag = "ci--" + a.unit
    if gh("release", "view", tag, "-R", a.store_repo).returncode != 0:
        gh("release", "create", tag, "-R", a.store_repo, "--prerelease", "--latest=false", "--title", tag,
           "--target", os.environ["GITHUB_SHA"], "--notes", "Build artifacts of the subrepo CI, keyed by content.")
    files = [os.path.join(a.dir, f) for f in sorted(os.listdir(a.dir))]
    r = gh("release", "upload", tag, "-R", a.store_repo, "--clobber", *files)
    if r.returncode != 0:
        sys.exit("upload to %s failed: %s" % (tag, r.stderr))


def cmd_fetch(a):
    url = asset_url(a.store_repo, a.unit, a.base + ".tar.zst")
    os.makedirs(a.out, exist_ok=True)
    try:
        urllib.request.urlretrieve(url, os.path.join(a.out, a.base + ".tar.zst"))
    except urllib.error.HTTPError as e:
        if e.code == 404:
            sys.exit(3)
        raise


def cmd_restore(a):
    plan = json.load(open(a.plan))
    for e in plan["entries"]:
        pack = os.path.join(a.built, e["unit"], e["base"] + ".tar.zst")
        if not os.path.exists(pack):
            if e["hit"]:
                cmd_fetch(argparse.Namespace(unit=e["unit"], base=e["base"], out=os.path.join(a.work, "store"), store_repo=a.store_repo))
                pack = os.path.join(a.work, "store", e["base"] + ".tar.zst")
            else:
                sys.exit("%s %s: not built and not in the store" % (e["unit"], e["arch"]))
        dst = os.path.join(a.out, e["unit"], e["arch"])
        os.makedirs(dst)
        run(["tar", "--zstd", "-xf", pack, "-C", dst])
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
    for rel, srcs in sorted(rels.items()):
        dst = os.path.join(a.out, rel)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        if os.path.islink(srcs[0]):
            if len({os.readlink(s) for s in srcs}) != 1 or not all(os.path.islink(s) for s in srcs):
                sys.exit("%s: symlinks differ between slices" % rel)
            os.symlink(os.readlink(srcs[0]), dst)
        elif all(is_macho(s) for s in srcs) and len(srcs) > 1:
            run([a.lipo, "-create", *srcs, "-output", dst])
            shutil.copymode(srcs[0], dst)
        elif len(srcs) > 1 and len({file_hash(s) for s in srcs}) != 1:
            sys.exit("%s: differs between slices and is not a Mach-O file" % rel)
        else:
            shutil.copy2(srcs[0], dst)
    # lipo copies each slice unchanged, so the signature in it stays valid; check it did
    for rel, srcs in sorted(rels.items()):
        if len(srcs) > 1 and is_macho(srcs[0]):
            for s in srcs:
                arch = subprocess.check_output([a.lipo, "-archs", s], text=True).split()[0]
                with tempfile.TemporaryDirectory() as tmp:
                    thin = os.path.join(tmp, "thin")
                    run([a.lipo, "-thin", arch, os.path.join(a.out, rel), "-output", thin])
                    if file_hash(thin) != file_hash(s):
                        sys.exit("%s: the %s slice changed in the merge" % (rel, arch))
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
    s.set_defaults(fn=cmd_build)
    s = sub.add_parser("publish")
    s.add_argument("--unit", required=True)
    s.add_argument("--dir", required=True)
    s.add_argument("--store-repo", required=True)
    s.set_defaults(fn=cmd_publish)
    s = sub.add_parser("fetch")
    s.add_argument("--unit", required=True)
    s.add_argument("--base", required=True)
    s.add_argument("--out", required=True)
    s.add_argument("--store-repo", required=True)
    s.set_defaults(fn=cmd_fetch)
    s = sub.add_parser("restore")
    s.add_argument("--plan", required=True)
    s.add_argument("--built", required=True)
    s.add_argument("--work", required=True)
    s.add_argument("--out", required=True)
    s.add_argument("--store-repo", required=True)
    s.set_defaults(fn=cmd_restore)
    s = sub.add_parser("merge")
    s.add_argument("--lipo", required=True)
    s.add_argument("--out", required=True)
    s.add_argument("trees", nargs="+")
    s.set_defaults(fn=cmd_merge)
    a = p.parse_args()
    a.fn(a)


if __name__ == "__main__":
    main()
