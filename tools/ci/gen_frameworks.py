#!/usr/bin/env python3
"""Writes tools/ci/frameworks.json: the units of directories (darling_add_unit calls in src/frameworks,
src/private-frameworks and src/CMakeLists.txt that are not the core) and what each links against.

  gen_frameworks.py targets.tsv...   (a tab-separated dump of the targets of a configure, one file per slice, with a header line)

A dump line is: target, type, source directory, link libraries, added dependencies, object libraries used."""
import collections
import json
import os
import re
import subprocess
import sys

ROOT = subprocess.check_output(["git", "rev-parse", "--show-toplevel"], text=True).strip()


def added_dirs():
    """unit -> directories, from the darling_add_unit calls of the three files, as paths from the top."""
    out = collections.defaultdict(list)
    for rel, base in (("src/frameworks/CMakeLists.txt", "src/frameworks"), ("src/private-frameworks/CMakeLists.txt", "src/private-frameworks"),
                      ("src/CMakeLists.txt", "src")):
        for m in re.finditer(r"darling_add_unit\(([\w.+-]+) ([^)\s]+)", open(os.path.join(ROOT, rel)).read()):
            out[m.group(1)].append(os.path.normpath(os.path.join(base, m.group(2))))
    return out


def rest_path(srcdir):
    """The part of the tree that a target of the rest is in: a subrepo (src/external/<name>) or a directory of src."""
    p = srcdir.replace("/home/runner/work/darling/darling", "").strip("/")
    parts = p.split("/")
    if parts[:2] == ["src", "external"] and len(parts) > 2:
        return "/".join(parts[:3])
    return "/".join(parts[:2]) if parts[0] == "src" and len(parts) > 1 else (parts[0] if p else "")


def rest_targets(rows, target_unit):
    return {r[0] for r in rows if r[0] not in target_unit}


def main(dumps):
    dirs = added_dirs()
    owner = {d: u for u, ds in dirs.items() for d in ds}
    by_len = sorted(owner, key=len, reverse=True)
    def unit_of(srcdir):
        p = srcdir.replace("/home/runner/work/darling/darling", "").strip("/")
        for d in by_len:
            if p == d or p.startswith(d + "/"):
                return owner[d]
        return None
    present, edges, rest_paths = set(), collections.defaultdict(set), set()
    for dump in dumps:
        rows = [l.rstrip("\n").split("\t") for l in open(dump)][1:]
        target_unit = {}
        for r in rows:
            u = unit_of(r[2])
            if u:
                target_unit[r[0]] = u
                present.add(u)
            elif rest_path(r[2]):
                rest_paths.add(rest_path(r[2]))
        for r in rows:
            a = target_unit.get(r[0]) or "rest"
            if a == "rest" and r[0] not in rest_targets(rows, target_unit):
                continue
            for field in r[3:6]:
                for tok in re.findall(r"[A-Za-z_][A-Za-z0-9_.+-]*", re.sub(r"\$\{[^}]*\}", "", field)):
                    b = target_unit.get(tok)
                    if b and b != a:
                        edges[a].add(b)
    units = {u: {"dirs": sorted(set(ds)), "deps": sorted((edges[u] & present) - {"core"})} for u, ds in dirs.items() if u in present and u != "core"}
    # extra_paths is written by hand (sources outside a unit's dirs that it compiles): keep it
    old_path = os.path.join(ROOT, "tools/ci/frameworks.json")
    old = json.load(open(old_path)) if os.path.exists(old_path) else {}
    for u in units:
        if old.get(u, {}).get("extra_paths"):
            units[u]["extra_paths"] = old[u]["extra_paths"]
    units["rest"] = {"paths": sorted(rest_paths), "deps": sorted((edges["rest"] & present) - {"core"})}
    # a dependency cycle between units must be one unit: report it
    state, cycles = {}, []
    def visit(u, stack):
        state[u] = 1
        for d in units[u]["deps"]:
            if state.get(d) == 1:
                cycles.append(stack[stack.index(d):] + [d] if d in stack else [u, d])
            elif d not in state:
                visit(d, stack + [d])
        state[u] = 2
    for u in sorted(units):
        if u not in state:
            visit(u, [u])
    if cycles:
        sys.exit("cycles between units, merge them: %s" % cycles[:5])
    # one unit per line: the file stays readable and a change shows as one line
    with open(os.path.join(ROOT, "tools/ci/frameworks.json"), "w") as f:
        f.write("{\n" + ",\n".join("  %s: %s" % (json.dumps(u), json.dumps(units[u])) for u in sorted(units)) + "\n}\n")
    print("%d units, %d edges" % (len(units), sum(len(v["deps"]) for v in units.values())))


if __name__ == "__main__":
    main(sys.argv[1:])
