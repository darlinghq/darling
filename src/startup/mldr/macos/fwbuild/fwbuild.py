#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Builds private dylibs and frameworks from the sources CMake computes for a library's own CMakeLists.txt (capture.py) plus a macos.cfg
# next to its CMakeLists.txt. Guest code is arm64, or x86_64 with --arch, against the given libSystem; kind=tool with arch=host builds for HOST_ARCH.
# usage: fwbuild.py [--arch ARCH] --out OUT --libsystem DIR --darling-cmake DIR [--libc-include DIR]... [--dep NAME=PATH]... [--var NAME=PATH]... LIBDIR[::CFG]...   (README.md: macos.cfg keys)
import argparse
import concurrent.futures
import os
import re
import shlex
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from capture import capture  # noqa: E402
from layout import layout  # noqa: E402
from util import GUEST, Fail, host_arch, nm, one, read_cfg, run, same_symbols, set_guest, tbd_symbols, words, write_tbd  # noqa: E402

LANGS = {".c": "c", ".m": "objective-c", ".mm": "objective-c++", ".cpp": "c++", ".cc": "c++", ".cxx": "c++", ".s": "assembler-with-cpp",
         ".S": "assembler-with-cpp"}


class Lib:
    def __init__(self, spec, ctx):
        libdir, _, cfg = spec.partition("::")
        self.ctx, self.dir = ctx, os.path.realpath(libdir)
        self.secs = read_cfg(os.path.realpath(cfg) if cfg else os.path.join(self.dir, "macos.cfg"))
        for sec in self.secs.values():  # the slice's name is part of CMake's target names: target = AppKit_@ARCH@
            for k, v in sec.items():
                sec[k] = [x.replace("@ARCH@", GUEST["arch"]) for x in v]
        s = self.sec = self.secs["library"]
        self.name = one(s, "name")
        if not re.fullmatch(r"[A-Za-z0-9_][A-Za-z0-9_.+-]*", self.name):
            raise Fail("name = %s: a library name is letters, digits and _.+-" % self.name)
        self.kind = one(s, "kind", "dylib")
        if self.kind not in ("framework", "dylib", "tool"):
            raise Fail("%s: kind %s" % (self.name, self.kind))
        arch = one(s, "arch", "host" if self.kind == "tool" else "guest")
        if arch != ("host" if self.kind == "tool" else "guest"):
            raise Fail("%s: a %s is built for %s, not %s" % (self.name, self.kind, "the host" if self.kind == "tool" else "the guest", arch))
        self.guest = arch == "guest"
        self.version = one(s, "version", "A")
        self.work = os.path.join(ctx.out, "work", self.name)
        self.install = self.sub(one(s, "install_name", "/System/Library/Frameworks/%s.framework/Versions/%s/%s" % (
            self.name, self.version, self.name) if self.kind == "framework" else "/usr/lib/lib%s.dylib" % self.name))
        self.bin = self.pass1 = self.tbd = None
        self.out = os.path.join(ctx.out, {"dylib": "lib", "tool": "bin"}.get(self.kind, "work/" + self.name),
                                "lib%s.dylib" % self.name if self.kind == "dylib" else self.name)

    def sub(self, text):
        known = dict(self.ctx.vars, LIBDIR=self.dir, OUT=self.ctx.out, LS=self.ctx.ls)

        def one_var(m):
            if m.group(1) not in known:
                raise Fail("%s: @%s@ is not defined (pass --var %s=PATH)" % (self.name, m.group(1), m.group(1)))
            return known[m.group(1)]
        return re.sub(r"@([A-Z_0-9]+)@", one_var, text)

    def sources(self):
        s = self.sec
        found = capture(self.dir, s, self.work, self.sub, self.name, self.ctx.darling_cmake)
        rel = lambda p: os.path.relpath(p, self.dir)
        drop = {}
        for e in s.get("exclude", []):
            p, _, why = (x.strip() for x in e.partition(":"))
            if not why:
                raise Fail("%s: exclude %s has no reason (write 'path : reason')" % (self.name, p))
            drop[os.path.normpath(os.path.join(self.dir, self.sub(p)))] = why
        stale = [rel(p) for p in drop if p not in found]
        if stale:
            raise Fail("%s: excluded but not in the CMake source list: %s" % (self.name, ", ".join(stale)))
        found = [p for p in found if p not in drop]
        for e in s.get("add", []):
            p, _, why = (x.strip() for x in e.partition(":"))
            if not why:
                raise Fail("%s: add %s has no reason" % (self.name, p))
            found.append(os.path.normpath(os.path.join(self.dir, self.sub(p))))
        stale = [rel(p) for p in self.per_file() if p not in found]
        if stale:
            raise Fail("%s: `file` entries for sources that are not built: %s" % (self.name, ", ".join(stale)))
        missing = [rel(p) for p in found if not os.path.isfile(p)]
        if missing:
            raise Fail("%s: missing source files: %s" % (self.name, ", ".join(missing[:5])))
        return found

    def per_file(self):
        out = {}
        for e in self.sec.get("file", []):
            p, _, opts = (x.strip() for x in e.partition(":"))
            p, d = self.sub(p), {}
            for w in shlex.split(opts):
                k, _, v = w.partition("=")
                if k not in ("lang", "flags"):
                    raise Fail("%s: file %s: unknown option %s" % (self.name, p, k))
                d[k] = self.sub(v) if k == "flags" else v
            out[os.path.normpath(os.path.join(self.dir, p))] = d
        return out

    def cc(self, src, opts, extra=None):
        ext = os.path.splitext(src)[1]
        lang = opts.get("lang") or LANGS.get(ext) or LANGS.get(ext.lower())
        if not lang:
            raise Fail("%s: no language for %s" % (self.name, src))
        s = self.sec
        arch = GUEST["arch"] if self.guest else self.ctx.host_arch
        c = ["clang", "-arch", arch, "-c", "-fPIC", "-x", lang]
        c += ["-D" + d for d in words(s, "define")] + ["-I" + self.sub(i) for i in words(s, "include")]
        c += ["-isystem" + self.sub(i) for i in words(s, "sysinclude")]  # first: libc++ must precede the C headers
        if self.guest:
            c += ["-mmacosx-version-min=11.0", "-nostdinc"]
            for d in self.ctx.libc_include:  # first match wins
                c += ["-isystem", d]
            c += ["-isystem", self.ctx.res]
        c += [self.sub(f) for f in words(s, "cflags")]
        if lang in ("c++", "objective-c++"):
            c += [self.sub(f) for f in words(s, "cxxflags")]
        if lang.startswith("objective-c"):
            c += [self.sub(f) for f in words(s, "objcflags")]
        return c + shlex.split(opts.get("flags", "")) + (extra or [])

    def compile(self, files, tag="obj"):
        od = os.path.join(self.work, tag)
        os.makedirs(od, exist_ok=True)
        pf, jobs, objs = self.per_file(), [], []
        for i, src in enumerate(files):
            o = os.path.join(od, "%03d_%s.o" % (i, os.path.relpath(src, self.dir).replace("/", "_")))
            objs.append(o)
            cmd = self.cc(src, pf.get(src, {}), ["-MD", "-MF", o + ".d", src, "-o", o])
            stamp = o + ".cmd"
            old = open(stamp).read() if os.path.exists(stamp) else None
            fresh = old == " ".join(cmd) and os.path.exists(o) and os.path.getmtime(o) >= os.path.getmtime(src) and not self.dirty(o)
            if not fresh:
                jobs.append((cmd, stamp, src))

        def one_job(j):
            cmd, stamp, src = j
            run(cmd, "compile " + os.path.relpath(src, self.dir))
            with open(stamp, "w") as f:
                f.write(" ".join(cmd))
        with concurrent.futures.ThreadPoolExecutor(self.ctx.jobs) as ex:
            list(ex.map(one_job, jobs))
        print("%s: %d sources, %d compiled" % (self.name, len(files), len(jobs)))
        return objs

    @staticmethod
    def dirty(o):
        try:
            with open(o + ".d") as f:
                deps = f.read().replace("\\\n", " ").split(":", 1)[1].split()
        except (OSError, IndexError):
            return True
        return any(not os.path.exists(d) or os.path.getmtime(d) > os.path.getmtime(o) for d in deps)

    def link_args(self, objs, out, upward=(), undefined=None):
        s, ctx = self.sec, self.ctx
        if self.kind == "tool":
            c = ["clang", "-arch", ctx.host_arch]
        else:
            c = ["clang", "-arch", GUEST["arch"], "-dynamiclib", "-nostdlib", "-mmacosx-version-min=11.0", "-install_name", self.install,
                 "-Wl,-no_fixup_chains", "-Wl,-not_for_dyld_shared_cache", "-L" + ctx.ls, "-lSystem"]
            c += ["-current_version", one(s, "current_version", "1"), "-compatibility_version", one(s, "compat_version", "1")]
            for e in s.get("exports", []):
                c += ["-Wl,-exported_symbols_list," + self.sub(e)]
        for d in words(s, "deps"):
            if not (undefined and d not in ctx.built and d not in ctx.extdeps):  # a scratch link leaves the cycle open
                c.append(ctx.dep(d))
        for d in words(s, "reexport"):
            if not (undefined and d not in ctx.built and d not in ctx.extdeps):
                c += ["-Wl,-reexport_library," + ctx.dep(d)]
        c += ["-Wl,-upward_library," + u for u in upward]
        c += [self.sub(f) for f in words(s, "ldflags")]
        if undefined:
            c += ["-Wl,-undefined," + undefined]
        return c + objs + ["-o", out]

    def link(self, objs, out, upward=()):
        os.makedirs(os.path.dirname(out), exist_ok=True)
        try:
            run(self.link_args(objs, out, upward), "link " + self.name)
        except Fail as e:
            if "Undefined symbols" in str(e):
                self.report_missing(objs, upward)
            raise
        if self.guest:
            run(["codesign", "-s", "-", "-f", out], "codesign " + self.name)

    def report_missing(self, objs, upward):
        probe = os.path.join(self.work, "probe.dylib")
        try:
            run(self.link_args(objs, probe, upward, "dynamic_lookup"), "probe link")
        except Fail:
            return
        have = tbd_symbols(os.path.join(self.ctx.ls, "libSystem.tbd"))
        for d in words(self.sec, "deps") + words(self.sec, "reexport"):
            path = self.ctx.dep(d)
            have |= tbd_symbols(path) if path.endswith(".tbd") else set(nm(path, "-gU"))
        miss = sorted(set(nm(probe, "-u")) - have)
        path = os.path.join(self.work, "missing-symbols.txt")
        with open(path, "w") as f:
            f.write("\n".join(miss) + "\n")
        print("%s: %d undefined symbols are in neither libSystem.tbd nor a declared dependency (%s)" % (self.name, len(miss), path),
              file=sys.stderr)


class Ctx:
    def __init__(self, a):
        self.out, self.ls = os.path.realpath(a.out), os.path.realpath(a.libsystem)
        if not os.path.isfile(os.path.join(self.ls, "libSystem.tbd")):
            raise Fail("%s has no libSystem.tbd, so -lSystem would resolve to the host SDK" % self.ls)
        self.darling_cmake = os.path.realpath(a.darling_cmake)
        self.libc_include = [os.path.realpath(d) for d in a.libc_include]
        if not self.libc_include:
            raise Fail("no --libc-include: the C headers come from the caller, never from a built-in path")
        self.host_arch = host_arch()
        self.res = os.path.join(run(["clang", "-print-resource-dir"], "clang").strip(), "include")
        self.jobs = int(os.environ.get("JOBS") or os.cpu_count() or 4)
        self.built, self.extdeps = {}, dict(d.split("=", 1) for d in a.dep)
        self.vars = {k: os.path.realpath(v) for k, v in (d.split("=", 1) for d in a.var)}

    def dep(self, name):
        if name in self.built:
            return self.built[name].bin
        if name in self.extdeps:
            return os.path.realpath(self.extdeps[name])
        raise Fail("dependency %s is neither built earlier in this run nor given with --dep" % name)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--arch", default=GUEST["arch"], help="the guest's architecture, %s (default) or x86_64; @ARCH@ in macos.cfg values. One output directory per architecture" % GUEST["arch"])
    ap.add_argument("--out", required=True)
    ap.add_argument("--libsystem", required=True, help="dir with libSystem.tbd (and the dylib to link against), e.g. the private libSystem or Darling's upstream one")
    ap.add_argument("--darling-cmake", required=True, help="Darling's cmake/ directory: its modules parse the arguments of add_framework and the rest")
    ap.add_argument("--libc-include", action="append", default=[], help="C header dir, repeatable, first match wins")
    ap.add_argument("--dep", action="append", default=[], help="NAME=PATH of a prebuilt dylib or .tbd that a macos.cfg lists in deps")
    ap.add_argument("--var", action="append", default=[], help="NAME=PATH, used as @NAME@ in macos.cfg values")
    ap.add_argument("libdirs", nargs="+", help="LIBDIR, or LIBDIR::CFG when macos.cfg lives elsewhere (a submodule is not edited)")
    args = ap.parse_args()
    set_guest(args.arch)
    ctx = Ctx(args)
    libs = [Lib(d, ctx) for d in args.libdirs]
    names = [l.name for l in libs]
    objs = {l.name: l.compile(l.sources()) for l in libs}
    for l in libs:
        tbds = []
        for u in words(l.sec, "upward"):
            if u not in names or names.index(u) <= names.index(l.name):
                raise Fail("%s: upward %s must be a library given after it" % (l.name, u))
            tbds.append(upper_tbd(ctx, libs[names.index(u)], objs[u]))
        l.link(objs[l.name], l.out, tbds)
        l.pass1 = sorted(nm(l.out, "-gU")) if l.kind != "tool" else []
        l.bin = layout(l, l.out, objs[l.name]) if l.kind == "framework" else l.out
        ctx.built[l.name] = l
    for l in libs:
        if words(l.sec, "upward"):
            relink(l, [ctx.built[u] for u in words(l.sec, "upward")], objs[l.name])
    for l in libs:
        print("built %s" % l.bin)


def upper_tbd(ctx, ul, objs):
    """Pass 1: a .tbd of the upper library's exports, from a scratch link that leaves the cycle's symbols to dyld."""
    scratch = os.path.join(ul.work, "scratch.dylib")
    os.makedirs(ul.work, exist_ok=True)
    run(ul.link_args(objs, scratch, (), "dynamic_lookup"), "scratch link " + ul.name)
    ul.tbd = os.path.join(ctx.out, "tbd", ul.name + ".tbd")
    os.makedirs(os.path.dirname(ul.tbd), exist_ok=True)
    write_tbd(ul.tbd, ul.install, nm(scratch, "-gU"))
    return ul.tbd


def check_tbd(u):
    same_symbols("%s: the .tbd its lower libraries were linked against, and its exports," % u.name, tbd_symbols(u.tbd), nm(u.bin, "-gU"))


def relink(l, uppers, objs):
    """Pass 2: l against the real upper libraries; both passes must export the same symbols, and each .tbd must have been right."""
    out = l.out + ".pass2"
    run(l.link_args(objs, out, [u.bin for u in uppers]), "pass 2 link " + l.name)
    same_symbols("%s: pass 1 and pass 2" % l.name, l.pass1, nm(out, "-gU"))
    for u in uppers:
        check_tbd(u)
    run(["codesign", "-s", "-", "-f", out], "codesign " + l.name)
    os.replace(out, l.bin)
    print("%s: pass 1 and pass 2 export the same %d symbols; %s match their .tbd" % (l.name, len(l.pass1), ", ".join(u.name for u in uppers)))


if __name__ == "__main__":
    try:
        main()
    except Fail as e:
        print("FAIL: %s" % e, file=sys.stderr)
        sys.exit(1)
