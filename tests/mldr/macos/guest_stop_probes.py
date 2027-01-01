#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Planted defects for tests/mldr/macos/guest_stop_run.sh: the unchanged tree must pass, and each mutant of guest_stop.c or
guest_thr.c must fail its row with exactly the stated text and status in every run. A run that ends any other way (a crash,
the alarm, no output) is an error, never a catch. Run with python3 -I; arguments name the mutants to run. Env: OUT as
for guest_stop_run.sh, GS_RUNS (default 5)."""
import os, re, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
MLDR = os.path.join(REPO, "src/startup/mldr/macos")
RUN = os.path.join(HERE, "guest_stop_run.sh")
RUNS = int(os.environ.get("GS_RUNS", "5"))
S, T = "guest_stop.c", "guest_thr.c"



def says(row, what):
    return (1, re.escape("%s: %s" % (row, what)))


def moved(row):
    return says(row, "counter moved during stop")


STATES = "if (s != GUEST_STOP_RUN && s != GUEST_STOP_SIG) continue;"

# (name, row, expected, file, [(old, new)...]); every old must occur exactly once
M = [
    ("stopper does not wait for running threads", "U1", moved("U1"), S, [(STATES, "continue;")]),
    ("flush gets another range", "U1", says("U1", "flush got another range"), S,
     [("g_engine.flush(engines, n, addr, len);", "g_engine.flush(engines, n, addr + 4096, len);")]),
]


def run(env, row):
    e = dict(os.environ, **env)
    return subprocess.run(["/bin/bash", "--noprofile", "--norc", RUN], env=dict(e, GS_ONLY=row), capture_output=True, text=True,
                          timeout=600)


def build(env):
    r = subprocess.run(["/bin/bash", "--noprofile", "--norc", RUN], env=dict(os.environ, **env, GS_BUILD_ONLY="1"),
                       capture_output=True, text=True, timeout=600)
    return None if r.returncode == 0 else r.stdout + r.stderr


def one(binary, *args):
    env = dict(os.environ, ASAN_OPTIONS="abort_on_error=0:exitcode=66")
    try:
        r = subprocess.run([binary, *args], env=env, capture_output=True, text=True, errors="replace", timeout=90)
    except subprocess.TimeoutExpired:
        return None, "hung"
    return r.returncode, r.stdout + r.stderr


def mutate(target, edits, out):
    """A copy of the sources with the edits applied to target, or None when an anchor does not match exactly once."""
    src = os.path.join(out, "mutant-src")
    shutil.rmtree(src, ignore_errors=True)
    os.makedirs(src)
    for f in ("guest_stop.c", "guest_stop.h", "guest_thr.c", "guest_thr.h"):
        shutil.copy(os.path.join(MLDR, f), src)
    path = os.path.join(src, target)
    with open(path) as f:
        text = f.read()
    if any(text.count(old) != 1 for old, _ in edits):
        return None
    for old, new in edits:
        text = text.replace(old, new)
    with open(path, "w") as f:
        f.write(text)
    return src


def main():
    only = sys.argv[1:]
    unknown = set(only) - {m[0] for m in M}
    if unknown:
        print("no such mutant: %s" % ", ".join(sorted(unknown)))
        return 2
    out = os.environ.get("OUT", os.path.join(REPO, "build-macos", "guest_stop"))
    seam = os.path.join(MLDR, "host/host_arch.sh")
    arch = subprocess.run(["/bin/bash", "-c", '. "$0"; echo "$HOST_ARCH"', seam], capture_output=True, text=True,
                          check=True).stdout.strip()
    control = os.path.join(out, "control")
    err = build({"OUT": control})
    if err:
        print("ERROR: the control build failed\n" + err)
        return 1
    rows = sorted({m[1] for m in M})
    for row in rows:
        b = os.path.join(control, arch, "guest_stop_unit" + ("_asan" if row == "U9" else ""))
        st, text = one(b, row)
        if st != 0 or not re.search(r"^ok %s checks=[1-9]" % row, text, re.M):
            print("ERROR: control %s failed (status %s)\n%s" % (row, st, text))
            return 1
    print("control: %d rows ok (%s)" % (len(rows), arch))
    bad = n = 0
    for name, row, (status, pattern), target, edits in M:
        if only and name not in only:
            continue
        n += 1
        src = mutate(target, edits, out)
        if src is None:
            print("FAIL %s: anchor does not match once" % name)
            bad += 1
            continue
        d = os.path.join(out, "mutant")
        err = build({"OUT": d, "GS_SRC": src})
        if err:
            print("FAIL %s: does not build\n%s" % (name, err))
            bad += 1
            continue
        b = os.path.join(d, arch, "guest_stop_unit" + ("_asan" if row == "U9" else ""))
        red = 0
        last = ""
        for _ in range(RUNS):
            st, got = one(b, row)
            if st == status and any(re.fullmatch(pattern, line) for line in got.splitlines()) and "guest ran too long" not in got:
                red += 1
            else:
                last = "status %s: %s" % (st, got[:600])
        print("%s %-4s %d/%d %s%s" % ("ok  " if red == RUNS else "FAIL", row, red, RUNS, name, "" if red == RUNS else "\n     " + last))
        sys.stdout.flush()
        bad += red != RUNS
    print("%d mutants, %d not caught as stated (%s)" % (n, bad, arch))
    return 1 if bad or not n else 0


if __name__ == "__main__":
    sys.exit(main())
