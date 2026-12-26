#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Mutation probes for run.sh, libsys.sh and bundle.sh: each edits a scratch copy of dmac, rebuilds it, and its script must then fail.
Needs the engine each probe exercises; otherwise the probe prints SKIP and is not counted. Usage: probes.py SCRATCH_DIR (python3 -I)"""
import os, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "../../../.."))
SRC = os.path.join(REPO, "src/startup/mldr/macos/dmac")
ENG = os.environ.get("ENGINES", os.path.join(REPO, "build-macos"))
scratch = sys.argv[1]

PROBES = [
    # name, engine file it needs ("" for none), mutation (old, new), test script it must break[, source file, default dmac.c]
    ("ppc sent to fex_host", "ppc/build/ppcg_host", ("else if (c.arch == DMAC_PPC) {", "else if (0) {"), "run.sh"),
    ("engine status 3 mapped to 0", "dyld/out/test/launch",
     ("execv(path, eargv);", "if (fork() == 0) execv(path, eargv);\n\tint w; wait(&w); return WEXITSTATUS(w) == 3 ? 0 : WEXITSTATUS(w);"), "run.sh"),
    ("i386 and x86_64 modes swapped", "fex/fex_host", ('c.arch == DMAC_I386 ? "i386" : "x86_64"', 'c.arch == DMAC_I386 ? "x86_64" : "i386"'), "run.sh"),
    ("--libsystem not forwarded", "fex/fex_host", ('if (libsys) { av[n++] = "--libsystem";', 'if (0) { av[n++] = "--libsystem";'), "libsys.sh"),
    ("--root not forwarded", "dyld/out/test/launch", ('if (root) { av[n++] = "--root";', 'if (0) { av[n++] = "--root";'), "libsys.sh"),
    ("any engine status mapped to 0", "fex/fex_host",
     ("execv(path, eargv);", "if (fork() == 0) execv(path, eargv);\n\tint w; wait(&w); return 0;"), "libsys.sh"),
    ("'..' accepted as the executable name", "", ('strcmp(name, "..") == 0', '0'), "bundle.sh", "dmac_bundle.c"),
    ("bundle containment not checked", "", ("return strncmp(p, dir, n) == 0 && p[n] == '/';", "return n || p;"), "bundle.sh", "dmac_bundle.c"),
    ("bundle prefix compared without the '/'", "", ("p[n] == '/'", "1"), "bundle.sh", "dmac_bundle.c"),
    ("NUL bytes accepted", "", ("if (memchr(xml, 0, n))", "if (0)"), "bundle.sh", "dmac_bundle.c"),
    ("close tags not matched", "", ("if (o->n != t.n || memcmp(o->s, t.s, t.n) != 0)", "if (!o)"), "bundle.sh", "dmac_bundle.c"),
    ("nested dicts not skipped", "", ("\twhile (depth) {", "\twhile (0) {"), "bundle.sh", "dmac_bundle.c"),
]
# a probe whose engine is missing SKIPs, or FAILs when REQUIRE names that engine's arch
REQ = set(a for a in os.environ.get("REQUIRE", "").split(",") if a)
ARCHES = {"ppc/build/ppcg_host": {"ppc"}, "fex/fex_host": {"x86_64", "i386"}, "dyld/out/test/launch": {"arm64"}}
fails = 0
for i, (name, need, (old, new), script, *src) in enumerate(PROBES):
    if need and not os.path.exists(os.path.join(ENG, need)):
        if REQ & ARCHES[need]:
            print("FAIL probe '%s': %s not built and REQUIRE=%s" % (name, need, ",".join(sorted(REQ)))); fails += 1
        else:
            print("SKIP probe '%s': %s not built" % (name, need))
        continue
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
    r = subprocess.run([os.path.join(HERE, script)], env=dict(os.environ, DMAC=dm, OUT=os.path.join(d, "e")), capture_output=True, text=True)
    if r.returncode == 0:
        print("PROBE SURVIVED: %s" % name); fails += 1
    else:
        print("probe killed: %s (%s)" % (name, next((l for l in r.stdout.splitlines() if l.startswith("FAIL")), "")[:90]))
sys.exit(1 if fails else 0)
