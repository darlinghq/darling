#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Planted defects for guest_thr_run.sh: each mutant of guest_thr.c must fail its row with the stated text in every run.
Run with python3 -I. Env: OUT, GS_RUNS (default 5)."""
import os, re, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
MLDR = os.path.join(REPO, "src/startup/mldr/macos")
RUN = os.path.join(HERE, "guest_thr_run.sh")
RUNS = int(os.environ.get("GS_RUNS", "5"))
LOOP = "for (unsigned i = 0; i < GUEST_THR_MAX; i++) {"

# (name, row, status, output line, old, new); old must occur exactly once (the engine's, twice: claim and release)
M = [
    ("claim stops at slot 63", "C1", 1, "C1: a free slot was not claimed", LOOP, "for (unsigned i = 0; i < GUEST_THR_MAX - 1; i++) {"),
    ("claim runs to slot 64", "C1", 66, ".*AddressSanitizer: global-buffer-overflow.*", LOOP,
     "for (unsigned i = 0; i <= GUEST_THR_MAX; i++) {"),
    ("ids reused", "C1", 1, "C1: an id was used again", "t->id = g_next_id++;", "t->id = i + 1 + 0 * g_next_id;"),
    ("exit frees no slot", "C2", 1, "C2: exit freed no slot", "\tguest_thr_release(t);\n\tguest_thr_set_current(NULL);",
     "\t(void)t;\n\tguest_thr_set_current(NULL);"),
    ("current left set", "C2", 1, "C2: current is left set after exit", "\tguest_thr_set_current(NULL);\n", ""),
    ("current cleared after the unlock", "C3", 1, "C3: the slot is given up with current still set",
     "\tguest_thr_set_current(NULL);\n\tguest_thr_unlock();\n", "\tguest_thr_unlock();\n\tguest_thr_set_current(NULL);\n"),
    ("port kept on release", "C4", 1, "C4: a released slot is still found", "\tt->used = 0;\n\tt->engine = NULL;\n\tt->port = 0;\n",
     "\tt->engine = NULL;\n"),
    ("lookup ignores the port", "C4", 1, "C4: a port found the wrong slot", "g_slot[i].used && g_slot[i].port == port",
     "g_slot[i].used && port"),
    ("slot ports not thread ports", "C4", 1, "C4: a live thread's port is not known",
     "return guest_thr_by_port(port) || handed_out(port);", "return handed_out(port);"),
    ("port added twice", "C5", 1, "C5: a port added again takes a second place", "if (!port || handed_out(port)) return 0;",
     "if (!port) return 0;"),
    ("one port too many", "C5", 66, ".*AddressSanitizer: global-buffer-overflow.*", "g_ports == GUEST_THR_PORTS",
     "g_ports == GUEST_THR_PORTS + 1"),
    ("sweep keeps the dead", "C5", 1, "C5: a dead port is still known", "if (live(g_port[i])) g_port[n++]",
     "if (live(g_port[i]) || 1) g_port[n++]"),
    ("release forgets the name", "C7", 1, "C7: a released slot's handed-out name was forgotten", "\tt->used = 0;\n",
     "\tguest_thr_port_forget(t->port);\n\tt->used = 0;\n"),
    ("forget does nothing", "C7", 1, "C7: a forgotten name is still known", "g_port[i] = g_port[--g_ports];", "(void)0;"),
    ("no table lock", "C6", 66, "WARNING: ThreadSanitizer: data race.*",
     "void guest_thr_lock(void) { if (pthread_mutex_lock(&g_lock)) abort(); }\nvoid guest_thr_unlock(void) { if (pthread_mutex_unlock(&g_lock)) abort(); }",
     "void guest_thr_lock(void) { (void)g_lock; }\nvoid guest_thr_unlock(void) { (void)pthread_mutex_unlock; }"),
    ("claim keeps the state", "C1", 1, "C1: a reused slot is not NEW", "\t\tatomic_store(&t->stop.state, GUEST_STOP_NEW);\n", ""),
    ("claim keeps pending", "C1", 1, "C1: a reused slot keeps pending", "\t\tatomic_store(&t->stop.pending, 0);\n", ""),
    ("engine never cleared", "C1", 1, "C1: a reused slot keeps its engine", "t->engine = NULL;", "(void)t;"),
]


def main():
    seam = os.path.join(MLDR, "host/host_arch.sh")
    arch = subprocess.run(["/bin/bash", "-c", '. "$0"; echo "$HOST_ARCH"', seam], capture_output=True, text=True,
                          check=True).stdout.strip()
    out = os.environ.get("OUT", os.path.join(REPO, "build-macos", "guest_thr"))
    env = dict(os.environ, ASAN_OPTIONS="abort_on_error=0:exitcode=66:symbolize=0", TSAN_OPTIONS="abort_on_error=0:exitcode=66:symbolize=0")

    def build(where, src=None):
        e = dict(os.environ, OUT=where, GS_BUILD_ONLY="1", **({"GS_SRC": src} if src else {}))
        r = subprocess.run(["/bin/bash", "--noprofile", "--norc", RUN], env=e, capture_output=True, text=True, timeout=600)
        if r.returncode:
            raise SystemExit("ERROR: does not build\n" + r.stdout + r.stderr)
        return os.path.join(where, arch, "guest_thr_unit")

    def one(binary, row):
        binary += "_tsan" if row == "C6" else ""
        r = subprocess.run([binary, row], env=env, capture_output=True, text=True, errors="replace", timeout=90)
        return r.returncode, r.stdout + r.stderr

    control = build(os.path.join(out, "control"))
    rows = ("C1", "C2", "C3", "C4", "C5", "C6", "C7")
    for row in rows:
        st, text = one(control, row)
        if st or not re.search(r"^ok %s checks=[1-9]" % row, text, re.M):
            print("ERROR: control %s failed (status %s)\n%s" % (row, st, text))
            return 1
    print("control: %d rows ok (%s)" % (len(rows), arch))
    bad = 0
    for name, row, status, line, old, new in M:
        src = os.path.join(out, "mutant-src")
        shutil.rmtree(src, ignore_errors=True)
        os.makedirs(src)
        for f in ("guest_stop.h", "guest_thr.c", "guest_thr.h"):
            shutil.copy(os.path.join(MLDR, f), src)
        with open(os.path.join(src, "guest_thr.c")) as f:
            text = f.read()
        if text.count(old) != (2 if old == "t->engine = NULL;" else 1):
            print("FAIL %s: anchor does not match once" % name)
            bad += 1
            continue
        with open(os.path.join(src, "guest_thr.c"), "w") as f:
            f.write(text.replace(old, new))
        b = build(os.path.join(out, "mutant"), src)
        red, last = 0, ""
        for _ in range(RUNS):
            st, got = one(b, row)
            if st == status and any(re.fullmatch(line, x) for x in got.splitlines()):
                red += 1
            else:
                last = "status %s: %s" % (st, got[:600])
        print("%s %s %d/%d %s%s" % ("ok  " if red == RUNS else "FAIL", row, red, RUNS, name, "" if red == RUNS else "\n     " + last))
        bad += red != RUNS
    print("%d mutants, %d not caught as stated (%s)" % (len(M), bad, arch))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
