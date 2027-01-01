#!/usr/bin/python3 -I
# SPDX-License-Identifier: GPL-3.0-only
# stubgen.py: one stub library from a spec (see README.md). A stub ends the program with its name, never answers as if all were well.
#   stubgen.py --libsystem DIR --libobjc DYLIB --out DIR [--lib-out DIR] [--symbols FILE]... SPEC...
# --symbols FILE: a list of undefined symbols "<library> <symbol>" per line (from nm -u of the objects); a symbol listed for the library of a spec and not
#   declared in it is added to it as a function, or to its class or constant group by the spelling (see README.md), never silently dropped.
import argparse, hashlib, os, re, shlex, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
IDENT = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")
KINDS = ("func", "class", "object", "string", "cptr", "data", "real", "value")


class Fail(Exception):
    pass


def read_spec(path):
    s = {"name": None, "install": None, "current": "1.0.0", "compat": "1.0.0", "source": [], "entries": [], "path": path}
    for n, line in enumerate(open(path), 1):
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        w = line.split()
        k, rest = w[0], w[1:]
        if k in ("library", "install", "source") and not rest:
            raise Fail("%s:%d: %s needs an argument" % (path, n, k))
        if k == "library":
            s["name"] = rest[0]
        elif k == "install":
            s["install"] = rest[0]
        elif k == "version":
            if len(rest) != 2:
                raise Fail("%s:%d: version needs two numbers, current and compatibility" % (path, n))
            s["current"], s["compat"] = rest[0], rest[1]
        elif k == "objc":
            s["objc"] = True  # a hand-written source uses libobjc
        elif k == "link":  # link NAME...: a library of --lib-out that this one calls (a load command, not a re-export)
            s.setdefault("link", []).extend(rest)
        elif k == "reexport":
            s.setdefault("reexport", []).extend(rest)
        elif k == "source":
            s["source"].append(os.path.join(os.path.dirname(os.path.abspath(path)), rest[0]))
        elif k == "claim":  # claim REGEX: a name from a plain list (--names) that matches is this library's (first spec on the command line wins)
            if len(rest) != 1:
                raise Fail("%s:%d: claim needs one regular expression" % (path, n))
            try:
                s.setdefault("claims", []).append(re.compile(rest[0]))
            except re.error as e:
                raise Fail("%s:%d: bad regular expression %s: %s" % (path, n, rest[0], e))
        elif k == "rule":  # rule KIND REGEX: a name from a list that matches is of that kind (first rule wins, the default is a function)
            if len(rest) != 2 or rest[0] not in KINDS or rest[0] == "real":
                raise Fail("%s:%d: rule needs a kind (%s) and a regular expression" % (path, n, " ".join(k2 for k2 in KINDS if k2 != "real")))
            try:
                s.setdefault("rules", []).append((rest[0], re.compile(rest[1])))
            except re.error as e:
                raise Fail("%s:%d: bad regular expression %s: %s" % (path, n, rest[1], e))
        elif k == "loadonly":  # loadonly: no name of this library is imported by anything yet; it only has to load. Without this word a claim needs a names list.
            s["loadonly"] = True
        elif k in KINDS:
            for sym in rest:
                if k == "value":
                    if sym.count("=") != 1 or not sym.split("=")[1].lstrip("-").replace("x", "").replace("X", "").isalnum():
                        raise Fail("%s:%d: value needs NAME=NUMBER, not %s" % (path, n, sym))
                    sym, v = sym.split("=")
                    try:
                        s["entries"].append((k, sym, int(v, 0)))
                    except ValueError:
                        raise Fail("%s:%d: value needs NAME=NUMBER, not %s=%s" % (path, n, sym, v))
                elif k == "data" and ":" in sym:
                    sym, size = sym.split(":")
                    if not size.isdigit():
                        raise Fail("%s:%d: data needs NAME:SIZE, not %s" % (path, n, sym))
                    s["entries"].append((k, sym, int(size)))
                else:
                    s["entries"].append((k, sym, 0))
        else:
            raise Fail("%s:%d: unknown word %s" % (path, n, k))
    if not s["name"] or not s["install"]:
        raise Fail("%s: library and install are needed" % path)
    seen = {}
    for k, sym, _ in s["entries"]:
        if not IDENT.fullmatch(sym):
            raise Fail("%s: %s is not a C identifier" % (path, sym))
        if sym in seen and (k, seen[sym]) != ("real", "real"):
            raise Fail("%s: %s is declared twice (%s and %s)" % (path, sym, seen[sym], k))
        seen[sym] = k
    return s


def emit(spec, extra, work):
    """Writes the stub source files; returns (c_files, exported symbol names). extra: (kind, sym, size) from the symbol lists."""
    lib = spec["name"]
    entries = spec["entries"] + extra
    real = {sym for k, sym, _ in entries if k == "real"}
    c = ['#include "fwstub_rt.h"\n']
    m = ['#include "fwstub_rt.h"\n']
    exp = []
    for k, sym, size in entries:
        if k == "real":
            exp.append("_" + sym)
        elif sym in real:
            continue
        elif k == "func":
            c.append('FW_FUNC("%s", %s)\n' % (lib, sym)); exp.append("_" + sym)
        elif k == "string":
            c.append("FW_STRING(%s)\n" % sym); exp.append("_" + sym)
        elif k == "value":
            c.append("FW_VALUE(%s, %d)\n" % (sym, size)); exp.append("_" + sym)
        elif k == "cptr":
            c.append("FW_CPTR(%s)\n" % sym); exp.append("_" + sym)
        elif k == "data":
            c.append("FW_DATA(%s, %d)\n" % (sym, size)); exp.append("_" + sym)
        elif k == "class":
            m.append('FW_CLASS("%s", %s)\n' % (lib, sym)); exp += ["_OBJC_CLASS_$_" + sym, "_OBJC_METACLASS_$_" + sym]
        elif k == "object":
            m.append('FW_OBJECT("%s", %s)\n' % (lib, sym)); exp.append("_" + sym)
    files = []
    for name, body, lang in (("stubs_c.c", c, "c"), ("stubs_m.m", m, "m")):
        if len(body) > 1:
            p = os.path.join(work, name)
            open(p, "w").write("".join(body)); files.append(p)
    return files, sorted(set(exp))


def run(cmd, what):
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode:
        raise Fail("%s failed:\n%s\n%s" % (what, " ".join(shlex.quote(x) for x in cmd), r.stdout))
    return r.stdout


def nm_defined(path):
    out = run(["nm", "-gU", path], "nm")
    return {l.split()[-1] for l in out.splitlines() if l.strip()}


def build(spec, extra, a, stamp):
    lib = spec["name"]
    work = tempfile.mkdtemp(prefix="fwstub-" + lib + ".", dir=a.out)
    files, exp = emit(spec, extra, work)
    flags = ["-arch", "arm64", "-mmacosx-version-min=11.0", "-fPIC", "-Os", "-Wall", "-Werror", "-nostdinc", "-fno-builtin", "-fno-stack-protector", "-DOS_OBJECT_USE_OBJC=0",
             "-fvisibility=hidden", "-I" + HERE]
    objs = []
    srcs = [(f, "objective-c" if f.endswith(".m") else "c") for f in files] + [(os.path.join(HERE, "fwstub_rt.c"), "c")] + [(f, "c") for f in spec["source"]]
    for i, (f, lang) in enumerate(srcs):
        o = os.path.join(work, "%02d.o" % i)
        cmd = ["clang"] + flags + (["-fno-objc-arc", "-Wno-objc-root-class", "-Wno-deprecated-objc-isa-usage", "-Wno-objc-method-access"] if lang == "objective-c" else []) \
            + ["-x", lang, "-c", f, "-o", o]
        run(cmd, "compile " + os.path.basename(f))
        objs.append(o)
    exp_file = os.path.join(work, "exports.txt")
    open(exp_file, "w").write("\n".join(exp) + "\n")
    re_libs = []
    for r in spec.get("reexport", []):
        for cand in (os.path.join(a.lib_out or "", r + ".framework", "Versions", "A", r), os.path.join(a.out, "built", r)):
            if os.path.exists(cand):
                re_libs.append(cand); break
        else:
            raise Fail("%s: reexport %s: no built library of that name (build it first, or in the same call before this spec)" % (lib, r))
    dy = os.path.join(work, lib)
    link = ["clang", "-arch", "arm64", "-dynamiclib", "-nostdlib", "-mmacosx-version-min=11.0", "-install_name", spec["install"],
            "-Wl,-no_fixup_chains", "-Wl,-not_for_dyld_shared_cache", "-L" + a.libsystem, "-lSystem",
            "-current_version", spec["current"], "-compatibility_version", spec["compat"]]
    if exp:
        link.append("-Wl,-exported_symbols_list," + exp_file)
    link += ["-Wl,-reexport_library," + r for r in re_libs]
    for r in spec.get("link", []):
        for d in (a.lib_out or "", a.libsystem):  # the output folder first, then the folder with libSystem.tbd (the shared lib folder)
            cand = os.path.join(d, r + ".framework", "Versions", "A", r)
            if os.path.exists(cand):
                link.append(cand); break
        else:
            raise Fail("%s: link %s: not in %s or %s" % (lib, r, a.lib_out, a.libsystem))
    if a.libobjc and (any(f.endswith(".m") for f in files) or spec.get("objc")):
        link.append(a.libobjc)
    link += objs + ["-o", dy]
    run(link, "link " + lib)
    run(["codesign", "-s", "-", "-f", dy], "codesign")
    have = nm_defined(dy)
    lost = [e for e in exp if e not in have]
    if lost:
        raise Fail("%s: declared and not exported: %s" % (lib, " ".join(lost[:10])))
    return dy, exp, work, " ".join(shlex.quote(x) for x in link)


def keep_aside(path, a):
    """An earlier library is never deleted and never left in lib (others link what is there): it moves to <out>/prev."""
    d = os.path.join(a.out, "prev"); os.makedirs(d, exist_ok=True)
    os.rename(path, os.path.join(d, os.path.basename(path) + ".prev-" + time.strftime("%Y%m%d-%H%M%S")))


def install(dy, spec, a, info):
    name = spec["name"]
    if ".framework/" not in spec["install"]:  # a plain dylib (libdbus): lib/<Name>.dylib next to its text file
        final = os.path.join(a.lib_out, name + ".dylib")
        tmp = os.path.join(a.lib_out, ".tmp-" + name + ".dylib")
        run(["cp", dy, tmp], "copy")
        if os.path.lexists(final):
            keep_aside(final, a)
        os.rename(tmp, final)
        open(os.path.join(a.lib_out, name + ".txt"), "w").write(info)
        return
    final = os.path.join(a.lib_out, name + ".framework")
    tmp = tempfile.mkdtemp(prefix=".tmp-" + name + ".", dir=a.lib_out)
    ver = os.path.join(tmp, "Versions", "A")
    os.makedirs(ver)
    run(["cp", dy, os.path.join(ver, name)], "copy")
    os.symlink("A", os.path.join(tmp, "Versions", "Current"))
    os.symlink("Versions/Current/" + name, os.path.join(tmp, name))
    open(os.path.join(tmp, "BUILD.txt"), "w").write(info)
    if os.path.lexists(final):  # nothing is deleted: the earlier one is kept aside
        keep_aside(final, a)
    os.rename(tmp, final)
    open(final + ".txt", "w").write(info)


def extras(spec, known):
    """The entries that the names of a list add to a spec: a class from OBJC_CLASS_$_X (unless the spec declares X), else a name of a kind by the first matching rule, else a function."""
    declared = {s for _, s, _ in spec["entries"]}
    add = []
    for sym in sorted(known):
        c_name = sym[1:] if sym.startswith("_") else sym
        if c_name.startswith("OBJC_CLASS_$_"):
            if c_name[len("OBJC_CLASS_$_"):] not in declared:
                add.append(("class", c_name[len("OBJC_CLASS_$_"):], 0))
            continue
        if c_name in declared:
            continue
        if c_name.startswith("OBJC_METACLASS_$_"):
            continue
        for kind, rx in spec.get("rules", []):
            if rx.match(c_name):
                add.append((kind, c_name, 64 if kind == "data" else 0)); break
        else:
            add.append(("func", c_name, 0))
    return add


def read_names(names_file):
    known = {}
    if os.path.exists(names_file):
        for line in open(names_file):
            w = line.split()
            if w and not line.startswith("#"):
                known[w[0]] = w[1] if len(w) > 1 else ""
    return known


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--libsystem", required=True)
    p.add_argument("--libobjc")
    p.add_argument("--out", required=True)
    p.add_argument("--lib-out")
    p.add_argument("--symbols", action="append", default=[])
    p.add_argument("--names", action="append", default=[], help="a plain list of undefined symbols, one per line (nm -u form, then optional caller); each goes to the library that claims it")
    p.add_argument("--record", action="store_true", help="write the union of the lists into <spec>.names")
    p.add_argument("spec", nargs="+")
    a = p.parse_args()
    os.makedirs(a.out, exist_ok=True)
    extra = {}
    for f in a.symbols:
        for n, line in enumerate(open(f), 1):
            line = line.split("#", 1)[0].split()
            if len(line) >= 2:
                extra.setdefault(line[0], {}).setdefault(line[1], line[2] if len(line) > 2 else "")
    specs = [(sp, read_spec(sp)) for sp in a.spec]
    unclaimed = {}
    for f in a.names:
        for line in open(f):
            w = line.split("#", 1)[0].split()
            if not w:
                continue
            c_name = w[0][1:] if w[0].startswith("_") else w[0]
            probe = c_name[len("OBJC_CLASS_$_"):] if c_name.startswith("OBJC_CLASS_$_") else c_name
            for sp, spec in specs:
                if any(r.search(probe) for r in spec.get("claims", [])):
                    extra.setdefault(spec["name"], {}).setdefault(w[0], w[1] if len(w) > 1 else "")
                    break
            else:
                unclaimed[w[0]] = w[1] if len(w) > 1 else ""
    if a.names:
        un = os.path.join(a.out, "unclaimed.txt")
        open(un, "w").write("".join("%s %s\n" % kv for kv in sorted(unclaimed.items())))
        print("stubgen: %d names claimed by no spec, listed in %s" % (len(unclaimed), un), file=sys.stderr)
    for sp, spec in specs:
        names_file = os.path.splitext(sp)[0] + ".names"  # everything ever listed for this library: names are added, never lost
        known = read_names(names_file)
        for sym, who in extra.get(spec["name"], {}).items():
            known.setdefault(sym, who)
        if spec.get("claims") and not known and not spec.get("loadonly"):
            raise Fail("%s: the spec claims names, but no list gives one (%s is missing or empty, and no --names or --symbols entry is for it). Give a list, or write 'loadonly' in the spec if nothing imports this library yet." % (sp, names_file))
        if a.record and known:
            open(names_file, "w").write("# names listed for %s: symbol, first caller. Read by stubgen.py on every build; add with --record.\n" % spec["name"]
                                        + "".join("%s %s\n" % (k, v) for k, v in sorted(known.items())))
        add = extras(spec, known)
        dy, exp, work, cmd = build(spec, add, a, None)
        sha = hashlib.sha256(open(dy, "rb").read()).hexdigest()
        head = subprocess.run(["git", "-C", HERE, "rev-parse", "HEAD"], capture_output=True, text=True).stdout.strip() or "unknown"
        info = "%s\nhead %s\ncommand %s\nsha256 %s\nspec %s\nsymbols %d (added from lists: %d)\n" % (spec["install"], head, cmd, sha, spec["path"], len(exp), len(add))
        print("%s: %d exported, %s" % (spec["name"], len(exp), sha[:12]))
        os.makedirs(os.path.join(a.out, "built"), exist_ok=True)  # a later spec of this call can re-export this one without --lib-out
        subprocess.run(["cp", dy, os.path.join(a.out, "built", spec["name"])], check=True)
        if a.lib_out:
            os.makedirs(a.lib_out, exist_ok=True)
            install(dy, spec, a, info)


if __name__ == "__main__":
    try:
        main()
    except Fail as e:
        print("stubgen: %s" % e, file=sys.stderr)
        sys.exit(1)
