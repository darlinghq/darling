#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers
"""Placeholder frameworks from SDK .tbd files (names, versions and install names only; no binary is read).

  ingest   read a .tbd, write tools/stubgen/<name>.jsonl
  gen      write the sources of a framework from its json
  check    regenerate from every json and diff against the committed sources (a CMake test; needs no SDK)
  presence write the guest test that dlsyms every symbol of a framework

Sources are written by emit.py.
"""
import argparse
import glob
import json
import os
import re
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import classify  # noqa: E402
import swiftkind  # noqa: E402
import tbd  # noqa: E402
from emit import generate, presence_source, target_name  # noqa: E402
from tbd import Fail  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
# Keys of a .tbd v4 document and of an exports/reexports entry. Anything else fails loudly: it may need emitting.
TOP_KEYS = {"tbd-version", "targets", "uuids", "flags", "install-name", "current-version", "compatibility-version",
            "swift-abi-version", "parent-umbrella", "allowable-clients", "reexported-libraries", "exports",
            "reexports", "undefineds"}
ENTRY_KEYS = {"targets", "symbols", "weak-symbols", "objc-classes", "objc-ivars", "objc-eh-types",
              "thread-local-symbols"}
FRAMEWORK_RE = re.compile(r"^/System/Library/(Private)?Frameworks/(?:(\w+)\.framework/Versions/(\w+)/Frameworks/)?"
                          r"(\w+)\.framework/Versions/(\w+)/\4$")
DYLIB_RE = re.compile(r"^(/usr/lib)/(lib[\w.+-]+)\.dylib$")
# NSProxy is excluded: Darling's NSProxy methodSignatureForSelector: raises, which the class macro's [super ...] hits.
SUPERCLASSES = ("NSObject",)
PROBE_KINDS = ("data-ro", "data-rw", "exec-mapped", "class", "missing", "no-region", "thread-local")
CLASS_PREFIX = "_OBJC_CLASS_$_"


def probe_table(path):
    """(rows as dicts, header comments) of a G-17 TSV; the column names come from its `# columns:` line."""
    if not os.path.exists(path):
        raise Fail("%s: --kinds needs this file" % path)
    cols, rows, header = None, [], []
    for line in open(path).read().splitlines():
        if line.startswith("# columns:"):
            cols = line[len("# columns:"):].strip().split("\t")
        elif line.startswith("#"):
            header.append(line)
        elif line.strip():
            rows.append(line.split("\t"))
    if cols is None:
        raise Fail("%s: no '# columns:' line" % path)
    return [dict(zip(cols, r + [""] * (len(cols) - len(r)))) for r in rows], header


def read_kinds(path, name):
    """The guest-probe TSV (plan N7, probe G-17) and its <path minus .tsv>.libs.tsv: both must exist. Returns
    (state of the library, header comments, rows of the library); rows only when the library is complete."""
    libs, _ = probe_table(os.path.splitext(path)[0] + ".libs.tsv")
    rows, header = probe_table(path)
    state = {r["library"].removesuffix(".dylib"): r["state"] for r in libs}.get(name, "absent")
    if state != "complete":
        return state, header, []
    rows = [r for r in rows if r["library"].removesuffix(".dylib") == name]
    for r in rows:
        if r["kind"] not in PROBE_KINDS:
            raise Fail("%s: unknown kind %r for %s" % (path, r["kind"], r["tbd_name"]))
        if r["kind"] == "thread-local":
            raise Fail("%s: %s is thread-local; thread-local symbols are not handled yet" % (path, r["tbd_name"]))
    return state, header, rows


def swift_argspecs(names, prior):
    """[[name, argspec]] of the Swift functions. Argspecs come from swift-demangle's typed signatures; without it on
    PATH the committed json must already have one for every name (so ingest still works where the toolchain is not)."""
    if not names:
        return []
    exe = shutil.which("swift-demangle")
    if exe is None:
        have = dict(prior)
        missing = [n for n in names if n not in have]
        if missing:
            raise Fail("swift-demangle is not on PATH and the committed json has no argspec for %d Swift names (%s)"
                       % (len(missing), missing[0]))
        return [[n, have[n]] for n in names]
    out = subprocess.run([exe], input="\n".join(names) + "\n", capture_output=True, text=True, check=True).stdout
    lines = out.splitlines()
    if len(lines) != len(names):
        raise Fail("swift-demangle printed %d lines for %d names" % (len(lines), len(names)))
    return [[n, swiftkind.argspec(d)] for n, d in zip(names, lines)]


def ingest(tbd_path, kinds_path=None, json_dir=None):
    docs = tbd.parse(open(tbd_path).read())
    if len(docs) != 1:
        raise Fail("%s: %d documents; multi-document dylibs are not handled yet" % (tbd_path, len(docs)))
    doc = docs[0]
    if doc.get("tbd-version") != "4":
        raise Fail("%s: tbd-version %s, only 4 is read" % (tbd_path, doc.get("tbd-version")))
    unknown = set(doc) - TOP_KEYS
    if unknown:
        raise Fail("%s: unhandled top-level keys %s" % (tbd_path, sorted(unknown)))
    if doc.get("reexported-libraries"):
        raise Fail("%s: reexported-libraries need a Darling target per library (plan N4); not handled yet" % tbd_path)

    install = doc["install-name"]
    m, d = FRAMEWORK_RE.match(install), DYLIB_RE.match(install)
    if m:
        if not m.group(1):
            raise Fail("%s: public frameworks are not handled yet" % install)
        name = m.group(4)
        info = {"kind": "framework", "parent": m.group(2), "framework_version": m.group(5)}
        reg = {"file": "src/private-frameworks/CMakeLists.txt", "line": "darling_add_unit(pfw-%s %s)" % (name, name)}
        out_dir = "src/private-frameworks/" + name
    elif d:
        name = d.group(2)
        info = {"kind": "dylib", "parent": None, "framework_version": None}
        reg = {"file": "src/CMakeLists.txt", "line": "darling_add_unit(%s %s)" % (name, name)}
        out_dir = "src/" + name
    else:
        raise Fail("install-name %s is neither a private framework nor a /usr/lib dylib" % install)

    probe, by_name, judged = {}, {}, False
    if kinds_path:
        state, header, rows = read_kinds(kinds_path, name)
        probe = {"state": state, "header": header}
        judged = state == "complete"
        by_name = {r["tbd_name"]: r for r in rows}
    targets = doc["targets"]
    kinds = {"func": [], "ptr": [], "string": [], "vnum": [], "vstr": [], "blob": []}
    weak, reexported, doubtful, classes, ivars, ld_dropped = [], [], [], [], {}, 0
    listed = {"missing": [], "no-region": [], "not-judged": []}
    for section in ("exports", "reexports"):
        for entry in doc.get(section, []):
            if set(entry) - ENTRY_KEYS:
                raise Fail("%s: unhandled %s keys %s" % (tbd_path, section, sorted(set(entry) - ENTRY_KEYS)))
            for key in ("thread-local-symbols", "objc-eh-types"):
                if entry.get(key):
                    raise Fail("%s: %s is not handled yet" % (tbd_path, key))
            if entry["targets"] != targets:
                raise Fail("%s: an entry limited to targets %s; per-arch symbols are not handled yet" % (tbd_path, entry["targets"]))
            for sym in entry.get("symbols", []) + entry.get("weak-symbols", []):
                if sym.startswith("$ld$"):
                    ld_dropped += 1
                    continue
                if sym.startswith("_OBJC_") or sym.startswith(".objc"):
                    raise Fail("%s: special symbol %s is not handled yet" % (tbd_path, sym))
                kind, dbt = classify.classify(sym, name)
                if section == "reexports" and kind == "func":
                    kind = "ptr"
                row = by_name.get(sym)
                if row and row["kind"] in ("missing", "no-region"):
                    listed[row["kind"]].append(sym)
                elif row:
                    kind, dbt = classify.apply_probe_kind(kind, dbt, row["kind"])
                elif judged:
                    listed["not-judged"].append(sym)
                kinds[kind].append(sym)
                if sym in entry.get("weak-symbols", []):
                    weak.append(sym)
                if section == "reexports":
                    reexported.append(sym)
                if dbt:
                    doubtful.append(sym)
            classes += entry.get("objc-classes", [])
            for iv in entry.get("objc-ivars", []):
                c, _, v = iv.partition(".")
                ivars.setdefault(c, []).append(v)
    own = set(classes)
    if set(ivars) - own:
        raise Fail("%s: ivars of classes not listed: %s" % (tbd_path, sorted(set(ivars) - own)))
    class_rows, fallback = [], []
    for c in sorted(classes):
        sup = "NSObject"
        row = by_name.get(CLASS_PREFIX + c)
        if judged and row is None:
            listed["not-judged"].append(CLASS_PREFIX + c)
        elif row:
            want = row["superclass"]
            if row["kind"] in ("missing", "no-region"):
                listed[row["kind"]].append(CLASS_PREFIX + c)
            elif want == "-":
                sup = None
            elif want in own or want in SUPERCLASSES:
                sup = want
            else:
                fallback.append([c, want])
        class_rows.append({"name": c, "superclass": sup, "ivars": sorted(ivars.get(c, []))})
    if probe:
        probe.update({k.replace("-", "_"): sorted(v) for k, v in listed.items()})
        probe["superclass_fallback"] = fallback
        probe["other_image"] = sorted([r["tbd_name"], r["other_image"]] for r in by_name.values() if r["other_image"])
        probe["secondary"] = sorted(r["tbd_name"] for r in by_name.values() if r["document"] == "secondary")
    prior = os.path.join(json_dir or "", name + ".jsonl")
    prior = load_json(prior)["swift_argspecs"] if json_dir and os.path.exists(prior) else []
    swift = [s for s in sorted(kinds["func"]) if s.startswith(("_$s", "_$S"))]
    return {
        "stubgen": 1, "name": name, "install_name": install, "out_dir": out_dir, "register": reg, **info,
        "current_version": doc.get("current-version"), "compat_version": doc.get("compatibility-version"),
        "ld_directives_dropped": ld_dropped,
        "functions": sorted(kinds["func"]), "pointers": sorted(kinds["ptr"]), "strings": sorted(kinds["string"]),
        "version_numbers": sorted(kinds["vnum"]), "version_strings": sorted(kinds["vstr"]),
        "zero_blobs": sorted(kinds["blob"]),
        "swift_argspecs": swift_argspecs(swift, prior),
        "weak": sorted(weak), "reexported": sorted(reexported), "doubtful": sorted(doubtful),
        "probe": probe, "classes": class_rows,
    }


TARGET_RE = re.compile(r"\b(?:add_darling_static_library|add_darling_library|add_darling_object_library|add_darling_bundle|"
                       r"add_darling_swift_library|add_darling_executable|add_framework|add_circular|add_library|"
                       r"darling_ppc_framework)\s*\(\s*(\w+)")


# json line tag -> (list key in the framework dict, form); the file is the header line, then these in this order
LINES = (("f", "functions", "name"), ("p", "pointers", "name"), ("s", "strings", "name"),
         ("n", "version_numbers", "name"), ("v", "version_strings", "name"), ("z", "zero_blobs", "name"),
         ("w", "weak", "name"),
         ("r", "reexported", "name"), ("d", "doubtful", "name"), ("a", "swift_argspecs", "pair"), ("c", "classes", "class"))


def dump_json(j):
    """JSON Lines: a header with every key that is not a list, then one line per symbol or class, so a prefix of
    the file is valid and a large library can be committed in chunks."""
    def one(v):
        return json.dumps(v, separators=(", ", ": "))

    lists = {key for _, key, _ in LINES}
    out = [one({k: v for k, v in j.items() if k not in lists})]
    for tag, key, form in LINES:
        for x in j.get(key, []):
            out.append(one([tag, x["name"], x["superclass"], x["ivars"]] if form == "class"
                           else [tag, *x] if form == "pair" else [tag, x]))
    return "\n".join(out) + "\n"


def load_json(path):
    """The inverse of dump_json. Anything else than a header and well-formed lines fails."""
    lines = open(path).read().splitlines()
    if not lines:
        raise Fail("%s: empty" % path)

    def parse(n, line):
        try:
            return json.loads(line)
        except ValueError:
            raise Fail("%s:%d: not JSON" % (path, n))

    j = parse(1, lines[0])
    if not isinstance(j, dict) or "name" not in j:
        raise Fail("%s:1: not a stubgen header" % path)
    by_tag = {tag: (key, form) for tag, key, form in LINES}
    j.update({key: [] for _, key, _ in LINES})
    for n, line in enumerate(lines[1:], 2):
        row = parse(n, line)
        if not isinstance(row, list) or not row or row[0] not in by_tag:
            raise Fail("%s:%d: not a stubgen line" % (path, n))
        key, form = by_tag[row[0]]
        if len(row) != {"class": 4, "pair": 3}.get(form, 2):
            raise Fail("%s:%d: a %r line has %d fields" % (path, n, row[0], len(row)))
        j[key].append({"name": row[1], "superclass": row[2], "ivars": row[3]} if form == "class"
                      else row[1:] if form == "pair" else row[1])
    return j


def json_paths(json_dir):
    return sorted(glob.glob(os.path.join(json_dir, "*.jsonl")))


def unpopulated(root):
    """Submodule directories of src/ that are empty or missing: their CMake targets are invisible to the scan."""
    path = os.path.join(root, ".gitmodules")
    if not os.path.exists(path):
        return []
    dirs = re.findall(r"^\s*path\s*=\s*(src/\S+)\s*$", open(path).read(), re.M)
    return [d for d in dirs if not os.path.isdir(os.path.join(root, d)) or not os.listdir(os.path.join(root, d))]


def foreign_collisions(j, root, json_dir):
    """Targets and install names of src/ CMake files that stubgen does not generate (every out_dir of a committed
    json is generated, this framework's included only once its json is committed): a second target of the same
    name fails the CMake configure, and a second install path shadows the first at run time."""
    generated = {load_json(p)["out_dir"] for p in json_paths(json_dir)}
    out = []
    for dirpath, _, names in os.walk(os.path.join(root, "src")):
        rel = os.path.relpath(dirpath, root)
        if "CMakeLists.txt" not in names or rel in generated:
            continue
        text = re.sub(r"#.*", "", open(os.path.join(dirpath, "CMakeLists.txt")).read())
        if target_name(j) in TARGET_RE.findall(text):
            out.append("%s: target %s already defined in %s/CMakeLists.txt" % (j["name"], target_name(j), rel))
        if '"%s"' % j["install_name"] in text:
            out.append("%s: install name %s already used in %s/CMakeLists.txt" % (j["name"], j["install_name"], rel))
    return out


def guard(j, root, json_dir, allow_unpopulated):
    """Fails before anything is written when the framework would land on a tree stubgen does not own."""
    problems = foreign_collisions(j, root, json_dir)
    committed = {load_json(p)["out_dir"] for p in json_paths(json_dir)}
    if os.path.exists(os.path.join(root, j["out_dir"])) and j["out_dir"] not in committed:
        problems.append("%s: %s exists and no committed json owns it" % (j["name"], j["out_dir"]))
    empty = unpopulated(root)
    if empty and not allow_unpopulated:
        problems.append("unpopulated submodules, whose targets cannot be scanned (--allow-unpopulated to go on): %s"
                        % " ".join(empty))
    if problems:
        raise Fail("; ".join(problems))


def check(root, json_dir):
    problems = []
    pending = []
    for path in json_paths(json_dir):
        j = load_json(path)
        if path.endswith(".jsonl") and dump_json(j) != open(path).read():
            problems.append("%s is not in canonical form (regenerate it with ingest)" % path)
            continue
        reg = j["register"]
        # a framework lands in several commits (json chunks, sources, registration last); its line makes it checked
        if reg["line"] not in [l.strip() for l in open(os.path.join(root, reg["file"])).read().splitlines()]:
            # CMakeLists.txt is written last: once it exists the framework must be registered
            if os.path.exists(os.path.join(root, j["out_dir"], "CMakeLists.txt")):
                problems.append("%s has %s/CMakeLists.txt but %s lacks '%s'" % (j["name"], j["out_dir"], reg["file"], reg["line"]))
            else:
                pending.append(j["name"])
            continue
        try:
            files = generate(j)
        except Fail as e:
            problems.append(str(e))
            continue
        for rel, want in files.items():
            if not os.path.exists(os.path.join(root, rel)):
                problems.append("missing " + rel)
            elif open(os.path.join(root, rel)).read() != want:
                problems.append("differs " + rel)
        for dirpath, _, names in os.walk(os.path.join(root, j["out_dir"])):
            for n in names:
                rel = os.path.relpath(os.path.join(dirpath, n), root)
                if rel not in files:
                    problems.append("not generated " + rel)
    return problems, pending


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("ingest")
    p.add_argument("--tbd", required=True)
    p.add_argument("--kinds")
    p.add_argument("--root", default=REPO)
    p.add_argument("--json-dir", default=HERE)
    p.add_argument("--allow-unpopulated", action="store_true")
    p = sub.add_parser("gen")
    p.add_argument("name")
    p.add_argument("--root", default=REPO)
    p.add_argument("--json-dir", default=HERE)
    p.add_argument("--allow-unpopulated", action="store_true")
    p = sub.add_parser("check")
    p.add_argument("--root", default=REPO)
    p.add_argument("--json-dir", default=HERE)
    p = sub.add_parser("presence")
    p.add_argument("name")
    p.add_argument("--out", required=True)
    p.add_argument("--json-dir", default=HERE)
    a = ap.parse_args()
    try:
        if a.cmd == "ingest":
            j = ingest(a.tbd, a.kinds, a.json_dir)
            guard(j, a.root, a.json_dir, a.allow_unpopulated)
            with open(os.path.join(a.json_dir, j["name"] + ".jsonl"), "w") as f:
                f.write(dump_json(j))
        elif a.cmd == "check":
            problems, pending = check(a.root, a.json_dir)
            for p in pending:
                print("stubgen check: pending %s (not registered)" % p, file=sys.stderr)
            for p in problems:
                print("stubgen check:", p, file=sys.stderr)
            return 1 if problems else 0
        else:
            j = load_json(os.path.join(a.json_dir, a.name + ".jsonl"))
            if a.cmd == "presence":
                open(a.out, "w").write(presence_source(j))
            else:
                guard(j, a.root, a.json_dir, a.allow_unpopulated)
                files = generate(j)
                stale = [os.path.relpath(os.path.join(d, n), a.root) for d, _, ns in os.walk(os.path.join(a.root, j["out_dir"]))
                         for n in ns if os.path.relpath(os.path.join(d, n), a.root) not in files]
                if stale:
                    raise Fail("%s: %s holds files stubgen does not generate: %s" % (j["name"], j["out_dir"], " ".join(sorted(stale))))
                for rel, content in files.items():
                    os.makedirs(os.path.dirname(os.path.join(a.root, rel)), exist_ok=True)
                    open(os.path.join(a.root, rel), "w").write(content)
    except Fail as e:
        print("stubgen: %s" % e, file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
