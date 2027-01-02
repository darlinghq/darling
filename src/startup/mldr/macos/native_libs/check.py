#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""check.py ARCH LIBDIR --libsystem DIR --libz PATH [--framework CFG BINARY]...: reads what build.sh ARCH made (LIBDIR is OUT/ARCH/lib) and runs none of it.

Each library: one slice of ARCH, the install name, compatibility version 1.0.0 (what wrap_elf() gives, so what existing binaries ask for),
the version of pins.tsv, no chained fixups, no load command but libSystem, libz and each other, and every undefined name is exported by the very
library it is bound to. harfbuzz.o: ARCH, and it needs nothing but libSystem. A framework of fwbuild.py (CFG is its macos.cfg): ARCH, install name
and versions of the cfg, and the undefined names bound to one of these libraries or to another framework given here. Ends with 1 if something is wrong.
"""
import argparse
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "fwbuild"))
from util import Fail, one, read_cfg, run, set_guest, words  # noqa: E402

LIBS = {"png": "libpng", "jpeg": "libjpeg-turbo", "tiff": "tiff", "gif": "giflib", "FreeType": "freetype"}  # library: its package in pins.tsv
NATIVE = "/usr/lib/native/lib%s.dylib"
SYSTEM = {"/usr/lib/libSystem.B.dylib": "libSystem", "/usr/lib/libz.1.dylib": "libz"}


def tbd_exports_for(path, arch):
    target = "%s-macos" % arch
    text = open(path, encoding="utf-8").read()
    syms, matched = set(), False
    for m in re.finditer(r"targets:\s*\[([^\]]*)\]\s*\n\s*symbols:\s*\[(.*?)\]", text, re.S):
        if target in {t.strip() for t in m.group(1).split(",")}:
            matched = True
            syms |= {x.strip() for x in m.group(2).split(",") if x.strip()}
    if not matched:
        raise Fail("%s has no %s symbols" % (path, target))
    return syms


class Check:
    def __init__(self, arch):
        self.arch, self.bad, self.have = arch, 0, {}  # have: what each library exports, by the name `nm -m` has for it

    def wrong(self, what, why):
        self.bad += 1
        print("WRONG: %s: %s" % (what, why))

    def nm(self, path, *flags):
        r = subprocess.run(["nm", "-arch", self.arch, *flags, path], stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True)
        if r.returncode:
            raise Fail("nm failed on %s:\n%s" % (path, r.stderr.rstrip() or r.stdout.rstrip()))
        return r.stdout.splitlines()

    def exports(self, path):
        if path.endswith(".tbd"):
            return tbd_exports_for(path, self.arch)
        return {l.split()[-1] for l in self.nm(path, "-gUj") if l.strip() and not l.rstrip().endswith(":")}

    def is_arch(self, what, path):
        if not os.path.isfile(path):
            self.wrong(what, "%s is missing" % path)
            return False
        archs = run(["lipo", "-archs", path], "lipo").split()
        if archs != [self.arch]:
            self.wrong(what, "is for %s, not %s" % (" ".join(archs), self.arch))
        return archs == [self.arch]

    def dylib(self, what, path, install, compat, current):
        """Names and versions; the load commands of the other libraries."""
        text = run(["otool", "-L", path], "otool")
        loads = re.findall(r"^\t(\S+) \(compatibility version ([\d.]+), current version ([\d.]+)", text, re.M)
        if not loads:
            self.wrong(what, "no install name in otool -L")
            return []
        name, c, v = loads[0]
        if name != install:
            self.wrong(what, "install name %s, not %s" % (name, install))
        if c != compat:
            self.wrong(what, "compatibility version %s, not %s" % (c, compat))
        if v != current:
            self.wrong(what, "version %s, not %s" % (v, current))
        if "LC_DYLD_CHAINED_FIXUPS" in run(["otool", "-l", path], "otool"):
            self.wrong(what, "has chained fixups")
        return [l[0] for l in loads[1:]]

    def undefined(self, what, path, dynamic=()):
        """Every undefined name against the library it is bound to. Returns how many were looked at, and how many are bound to a library not known here."""
        seen = unknown = 0
        for l in self.nm(path, "-m"):
            m = re.search(r"\(undefined\) (weak )?.*?(\S+) \((?:from (\S+)|(dynamically looked up))\)", l)
            if not m:
                continue
            _weak, name, lib, lookup = m.groups()
            seen += 1
            if lookup:
                if name not in dynamic:
                    self.wrong(what, "%s is bound to no library" % name)
            elif lib not in self.have:
                unknown += 1
            elif name not in self.have[lib]:
                self.wrong(what, "%s does not export %s" % (lib, name))
        return seen, unknown


def dotted(v):  # 1 -> 1.0.0, as otool prints it
    return ".".join((v.split(".") + ["0", "0"])[:3])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("arch")
    ap.add_argument("libdir")
    ap.add_argument("--libsystem", required=True, help="directory with libSystem.tbd, as for build.sh")
    ap.add_argument("--libz", required=True, help="the guest's libz.1.dylib or a .tbd of it")
    ap.add_argument("--framework", nargs=2, action="append", default=[], metavar=("CFG", "BINARY"))
    a = ap.parse_args()
    set_guest(a.arch)
    c = Check(a.arch)
    with open(os.path.join(HERE, "pins.tsv"), encoding="utf-8") as f:
        next(f, None)
        pins = dict(l.rstrip("\n").split("\t")[:2] for l in f if l.strip())
    c.have["libSystem"] = tbd_exports_for(os.path.join(a.libsystem, "libSystem.tbd"), a.arch)
    c.have["libz"] = c.exports(a.libz)
    paths = {n: os.path.join(a.libdir, "lib%s.dylib" % n) for n in LIBS}
    paths = {n: p for n, p in paths.items() if c.is_arch("lib%s.dylib" % n, p)}
    c.have.update({"lib" + n: c.exports(p) for n, p in paths.items()})
    fws = []
    for cfg, path in a.framework:
        sec = {k: [x.replace("@ARCH@", a.arch) for x in v] for k, v in read_cfg(cfg)["library"].items()}
        if c.is_arch(one(sec, "name"), path):
            fws.append((one(sec, "name"), path, sec))
            c.have[one(sec, "name")] = c.exports(path)
    for n, p in paths.items():
        what = "lib%s.dylib" % n
        for l in c.dylib(what, p, NATIVE % n, "1.0.0", dotted(pins[LIBS[n]])):
            if l not in SYSTEM and l not in [NATIVE % o for o in LIBS]:
                c.wrong(what, "loads %s" % l)
        seen, unknown = c.undefined(what, p)
        if unknown:
            c.wrong(what, "%d undefined names are bound to a library that it may not load" % unknown)
        print("%s: %d exports, %d undefined names" % (what, len(c.have["lib" + n]), seen))
    hb = os.path.join(a.libdir, "harfbuzz.o")
    if c.is_arch("harfbuzz.o", hb):
        need = {l.split()[-1] for l in c.nm(hb, "-u") if l.strip() and not l.rstrip().endswith(":")}
        for name in sorted(need - c.have["libSystem"]):
            c.wrong("harfbuzz.o", "libSystem does not export %s" % name)
        if "_hb_shape" not in {l.split()[-1] for l in c.nm(hb, "-Uj") if l.strip()}:
            c.wrong("harfbuzz.o", "has no hb_shape")
        exported = sorted({
            l.split()[-1] for l in c.nm(hb, "-gm")
            if " external " in l and "private external " not in l and "(undefined)" not in l and not l.rstrip().endswith(":")
        })
        if exported:
            c.wrong("harfbuzz.o", "exports %s instead of staying hidden" % exported[0])
        print("harfbuzz.o: %d undefined names" % len(need))
    for name, path, sec in fws:
        c.dylib(name, path, one(sec, "install_name"), dotted(one(sec, "compat_version", "1")), dotted(one(sec, "current_version", "1")))
        late = {m.group(1) for w in words(sec, "ldflags") for m in [re.fullmatch(r"-Wl,-U,(\S+)", w)] if m}
        seen, unknown = c.undefined(name, path, late)
        print("%s: %d exports, %d undefined names, %d of them bound to libraries not checked here" % (name, len(c.have[name]), seen, unknown))
    print("check.py %s: %s" % (a.arch, "%d wrong" % c.bad if c.bad else "nothing wrong"))
    return 1 if c.bad else 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Fail as e:
        sys.exit("FAIL: %s" % e)
