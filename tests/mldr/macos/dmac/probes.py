#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Mutation probes for argv_test.sh, run.sh, libsys.sh, multidylib.sh and bundle.sh: each edits a scratch copy of dmac, rebuilds it, and its script must then fail.
Needs the engine (or built guest) each probe exercises; otherwise the probe prints SKIP and is not counted. Usage: probes.py SCRATCH_DIR (python3 -I)"""
import os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "../../../.."))
SRC = os.path.join(REPO, "src/startup/mldr/macos/dmac")
ENG = os.environ.get("ENGINES", os.path.join(REPO, "build-macos"))
scratch = sys.argv[1]

PROBES = [
    # name, engine or guest file it needs ("" for none), mutation (old, new), test script it must break[, source file, default dmac.c]
    ("ppc sent to fex_host", "ppc/build/ppcg_host", ("if (guest == DMAC_PPC) return native == DMAC_ARM64 ?", "if (guest == DMAC_PPC) return native ? &fex32 : native == DMAC_ARM64 ?"), "run.sh", "dmac_pick.c"),
    ("engine status 3 mapped to 0", "dyld/out/test/launch",
     ("execv(path, av);", "if (fork() == 0) execv(path, av);\n\tint w; wait(&w); return WEXITSTATUS(w) == 3 ? 0 : WEXITSTATUS(w);"), "run.sh"),
    ("i386 and x86_64 modes swapped", "fex/fex_host", ('NULL, "x86_64", fex_build }, fex32 = { fex, NULL, "i386",', 'NULL, "i386", fex_build }, fex32 = { fex, NULL, "x86_64",'), "run.sh", "dmac_pick.c"),
    ("x86 guests refused on an arm64 host", "fex/fex_host", ("native == DMAC_ARM64 && guest == DMAC_X86_64", "0"), "run.sh", "dmac_pick.c"),
    ("--libsystem not forwarded", "fex/fex_host", ('if (libsys) { av[n++] = "--libsystem";', 'if (0) { av[n++] = "--libsystem";'), "libsys.sh"),
    ("--root not forwarded", "dyld/out/test/launch", ('if (root) { av[n++] = "--root";', 'if (0) { av[n++] = "--root";'), "libsys.sh"),
    ("--dylib not forwarded", "", ("k < ndylib;", "k < 0;"), "argv_test.sh"),
    ("--dylib order reversed", "", ("(char *)dylibs[k];", "(char *)dylibs[ndylib - 1 - k];"), "argv_test.sh"),
    ("only the last --dylib kept", "", ("dst = &dylibs[ndylib++];", "dst = &dylibs[0], ndylib = 1;"), "argv_test.sh"),
    ("--dylib accepted for a native guest", "", ("(libsys || alarm || ndylib)", "(libsys || alarm)"), "argv_test.sh"),
    ("--vchroot not forwarded", "", ('if (vchroot) av[n++]', 'if (0) av[n++]'), "argv_test.sh"),
    ("--vchroot accepted without --root", "", ("if (vchroot && !root)", "if (0)"), "argv_test.sh"),
    ("--vchroot accepted for an emulated guest", "", ("if (!native && vchroot)", "if (0)"), "argv_test.sh"),
    ("real x86_64 run without its --dylib", "x86_64_multidylib/g/three64", ("k < ndylib;", "k < 0;"), "multidylib.sh"),
    ("real arm64 run without --vchroot", "tests/mach_m6/t_on.out", ('if (vchroot) av[n++]', 'if (0) av[n++]'), "multidylib.sh"),
    ("any engine status mapped to 0", "fex/fex_host",
     ("execv(path, av);", "if (fork() == 0) execv(path, av);\n\tint w; wait(&w); return 0;"), "libsys.sh"),
    ("'..' accepted as the executable name", "", ('strcmp(name, "..") == 0', '0'), "bundle.sh", "dmac_bundle.c"),
    ("bundle containment not checked", "", ("return strncmp(p, dir, n) == 0 && p[n] == '/';", "return n || p;"), "bundle.sh", "dmac_bundle.c"),
    ("bundle prefix compared without the '/'", "", ("p[n] == '/'", "1"), "bundle.sh", "dmac_bundle.c"),
    ("NUL bytes accepted", "", ("if (memchr(xml, 0, n))", "if (0)"), "bundle.sh", "dmac_bundle.c"),
    ("close tags not matched", "", ("if (o->n != t.n || memcmp(o->s, t.s, t.n) != 0)", "if (!o)"), "bundle.sh", "dmac_bundle.c"),
    ("nested dicts not skipped", "", ("\twhile (depth) {", "\twhile (0) {"), "bundle.sh", "dmac_bundle.c"),
]
# a probe whose engine or guest is missing SKIPs, or FAILs when REQUIRE names that engine's arch
REQ = set(a for a in os.environ.get("REQUIRE", "").split(",") if a)
HOST = subprocess.run(["/bin/bash", "-c", '. "$1"; echo "$HOST_ARCH"', "-", os.path.join(REPO, "src/startup/mldr/macos/host/host_arch.sh")],
                      capture_output=True, text=True, check=True).stdout.strip()
ARCHES = {"ppc/build/ppcg_host": {"ppc"}, "fex/fex_host": {"x86_64", "i386"}, "dyld/out/test/launch": {HOST},
          "x86_64_multidylib/g/three64": {"x86_64"}, "tests/mach_m6/t_on.out": {"arm64"}}

# an x86_64 host has no FEX, and no x86_64 guest dyld for the launcher yet
USABLE = {"ppc/build/ppcg_host"} if HOST == "x86_64" else set(ARCHES)

def probe(i):
    """Runs probe i; returns (failed, line)."""
    name, need, (old, new), script, *src = PROBES[i]
    why = need and ("has no guest on an %s host" % HOST if need not in USABLE else "" if os.path.exists(os.path.join(ENG, need)) else "not built")
    if why:
        if REQ & ARCHES[need]:
            return True, "FAIL probe '%s': %s %s and REQUIRE=%s" % (name, need, why, ",".join(sorted(REQ)))
        return False, "SKIP probe '%s': %s %s" % (name, need, why)
    d = os.path.join(scratch, "p%d" % i); os.makedirs(d, exist_ok=True)
    for f in os.listdir(SRC):
        if f.endswith((".c", ".h")):
            open(os.path.join(d, f), "w").write(open(os.path.join(SRC, f)).read())
    p = os.path.join(d, src[0] if src else "dmac.c"); s = open(p).read()
    assert old in s, name
    s = s.replace(old, new)
    if "wait(&w)" in new: s = s.replace("#include <unistd.h>", "#include <unistd.h>\n#include <sys/wait.h>")
    open(p, "w").write(s)
    env = dict(os.environ, DMAC_SRC=d, OUT=os.path.join(d, "o"))
    dm = subprocess.run([os.path.join(SRC, "build.sh")], env=env, capture_output=True, text=True, check=True).stdout.split()[-1]
    # the bundle probes need no engine: only part 1 of bundle.sh, the plist and refusal rows
    r = subprocess.run([os.path.join(HERE, script)], env=dict(os.environ, DMAC=dm, OUT=os.path.join(d, "e"), PART="plist"), capture_output=True, text=True)
    if r.returncode == 0:
        return True, "PROBE SURVIVED: %s" % name
    return False, "probe killed: %s (%s)" % (name, next((l for l in r.stdout.splitlines() if l.startswith("FAIL")), "")[:90])

fails = 0
with ThreadPoolExecutor(4) as pool: # each probe has its own dir and dmac
    for failed, line in pool.map(probe, range(len(PROBES))):
        print(line, flush=True); fails += failed
sys.exit(1 if fails else 0)
