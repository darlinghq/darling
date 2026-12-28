#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Mutation probes of the hostlib bridge: each mutant is applied to a scratch copy of the sources and tests, the named
script runs on it, and it must fail with the named check in its output (a mutant that fails for another reason, or
does not build, is an error). Run with python3 -I. Exit 1 if the baseline fails or any mutant survives.
Env: HOST_LEGS (default native here: the mutants are host-neutral) is passed on to host_legs.sh."""
import os, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", "..", ".."))
MLDR = "src/startup/mldr"
M = MLDR + "/macos/hostlib/"
T = "tests/mldr/macos/hostlib"

# (name, file, old, new, script, text the failing run must print); old must occur exactly once
MUT = [
 ("the struct copy is ppc only again", M + "hl_flat.c", "\t\t\tif (h) {\n", "\t\t\tif (h && b->abi == EMU_HL_ABI_PPC32) {\n", "host_legs.sh", "*last != m + 0x5000"),
 ("a pin range recorded on failure", M + "hl_pin.h", "(void)gmem_host_sync(a, len, 0);\n\t\treturn 0;", "(void)gmem_host_sync(a, len, 0);\n\t\tp->addr[p->n] = a; p->len[p->n++] = len;\n\t\treturn 0;", "host_legs.sh", "p.n == 1"),
 ("a pin range unpinned twice", M + "hl_pin.h", "while (p->n) {\n\t\tp->n--;\n\t\t(void)gmem_host_sync(p->addr[p->n], p->len[p->n], 0);\n\t}", "for (unsigned i = p->n; i--;) (void)gmem_host_sync(p->addr[i], p->len[i], 0);", "host_legs.sh", "nlog == 4"),
 ("no undo after a partial pin failure", M + "hl_pin.h", "\t\t(void)gmem_host_sync(a, len, 0);\n\t\treturn 0;", "\t\treturn 0;", "host_legs.sh", "nlog == 3"),
 ("five ONE arguments are allowed", M + "hl_flat.c", "if (++nbuf > HL_COPY_BUFS) return refuse", "if (++nbuf > HL_COPY_BUFS + 1) return refuse", "host_legs.sh", "why[i][abi]"),
 ("the pin check ignores the access", M + "hl_pin.h", "gmem_check(a, len, (unsigned)acc)", "gmem_check(a, len, (unsigned)acc & 1)", "host_legs.sh", "!hl_pin_check(&p, P(RO_A), 8, HL_ACC_W)"),
 ("a const struct is written back", M + "hl_flat.c", "		if (!(b->p[si[k]].acc & HL_ACC_W)) continue;\n", "", "host_legs.sh", "rd32(0x1500) == 0x11"),
]

def sh(cmd, env, cwd):
    return subprocess.run(cmd, env=env, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=1800)

def scratch():
    d = tempfile.mkdtemp(prefix="hlprobe.")
    for rel in (MLDR + "/macos", MLDR + "/emu", T, "tests/mldr/macos/winalloc_test.c"):
        src, dst = os.path.join(ROOT, rel), os.path.join(d, rel)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        if os.path.isdir(src):
            shutil.copytree(src, dst, ignore=shutil.ignore_patterns("libcxx", "libcxxabi", "libdispatch", "libsystem", "dyld-port", "machsrv", "*.o"))
        else:
            shutil.copy(src, dst)
    return d

def main():
    env = dict(os.environ, HOST_LEGS=os.environ.get("HOST_LEGS", "native"))
    d = scratch()
    try:
        env["SRC_ROOT"] = d
        r = sh(["bash", os.path.join(d, T, "host_legs.sh")], env, d)
        if r.returncode != 0:
            print("baseline FAILED\n" + r.stdout[-3000:]); return 1
        print("baseline ok")
    finally:
        shutil.rmtree(d, ignore_errors=True)
    survived = 0
    for name, rel, old, new, script, want in MUT:
        d = scratch()
        try:
            p = os.path.join(d, rel)
            s = open(p).read()
            if s.count(old) != 1:
                print("ERROR %s: pattern occurs %d times" % (name, s.count(old))); survived += 1; continue
            open(p, "w").write(s.replace(old, new))
            env["SRC_ROOT"] = d
            r = sh(["bash", os.path.join(d, T, script)], env, d)
            if r.returncode == 0:
                print("SURVIVED %s" % name); survived += 1
            elif want not in r.stdout:
                print("ERROR %s: failed, but not at %r\n%s" % (name, want, r.stdout[-1500:])); survived += 1
            else:
                print("killed   %s (%s: %s)" % (name, script, want))
        finally:
            shutil.rmtree(d, ignore_errors=True)
    print("%d mutants, %d not killed" % (len(MUT), survived))
    return 1 if survived else 0

sys.exit(main())
