#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Planted defects for tests/mldr/macos/guest_stop_run.sh: the unchanged tree must pass, and each mutant of guest_stop.c or
guest_thr.c must fail its row with exactly the stated text and status in every run. A run that ends any other way (a crash,
the alarm, no output) is an error, never a catch. Run with python3 -I; arguments name the mutants to run, --stress runs
the S1 part alone. Env: OUT as for guest_stop_run.sh, GS_RUNS (default 5), GS_STRESS_RUNS (default 20)."""
import os, re, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
MLDR = os.path.join(REPO, "src/startup/mldr/macos")
RUN = os.path.join(HERE, "guest_stop_run.sh")
RUNS = int(os.environ.get("GS_RUNS", "5"))
S, T = "guest_stop.c", "guest_thr.c"

TIMEOUT = (70, r"fex_host: stop-the-world: guest thread \d+ did not stop")
FAULT = (70, r"fex_host: guest memory fault: signal .*pc in JIT code buffer: 0")
ASAN = (66, r".*AddressSanitizer: heap-use-after-free.*")


def says(row, what):
    return (1, re.escape("%s: %s" % (row, what)))


def moved(row):
    return says(row, "counter moved during stop")


STATES = "if (s != GUEST_STOP_RUN && s != GUEST_STOP_SIG) continue;"
SEND_IF = "if (!atomic_load(&t->stop.pending)) {"
SPIN = "while (atomic_load(&t->stop.pending)) {"
LOOP_SIG = "if (atomic_load(&t->stop.state) != GUEST_STOP_SIG) return; /* never CAS on a state read later */"
CLEAR = "atomic_store(&t->stop.pending, 0); /* first, before any state change */\n\tGS_HOOK(GS_HANDLER_CLEARED, t);\n"
MISSED = "atomic_compare_exchange_strong(&t->stop.state, &sig, GUEST_STOP_RUN); /* missed: the stopper signals again */"
FLUSH = "g_engine.flush(engines, n, addr, len);\n"
WAKE = "atomic_fetch_add(&g_epoch, 1);\n\tha_stop_wake_all(&g_epoch);\n"
PREV = "const uint32_t prev = self ? leave_run(self, GUEST_STOP_STOPPER) : GUEST_STOP_HOST;\n"
NESTED = "\tif (prev == GUEST_STOP_STOPPER) die(self->id, \"started a stop inside a stop\"); /* it would wait for its own lock */\n"
FOREIGN_IF = "if (!t || !atomic_load(&t->stop.pending)) {"

# (name, row, expected, file, [(old, new)...]); every old must occur exactly once
M = [
    ("stopper does not wait for running threads", "U1", moved("U1"), S, [(STATES, "continue;")]),
    ("PARK required of a thread in the host", "U2", TIMEOUT, S,
     [(STATES, "if (s != GUEST_STOP_RUN && s != GUEST_STOP_SIG && s != GUEST_STOP_HOST) continue;")]),
    ("no gate in leave_host", "U3", moved("U3"), S,
     [("if (t) leave_host(t);", "if (t) atomic_store(&t->stop.state, GUEST_STOP_RUN);")]),
    ("compile gate empty", "U4", TIMEOUT, S, [("if (t) gate(t);\n}", "(void)t;\n}")]),
    ("lock taken before leave_run", "U5", TIMEOUT, S,
     [(PREV + NESTED + "\tguest_thr_lock();\n", "guest_thr_lock();\n\t" + PREV + NESTED)]),
    ("signalled once only", "U6", TIMEOUT, S,
     [(SEND_IF, "static uint32_t sent[GUEST_THR_MAX];\n\t\t\tif (!atomic_load(&t->stop.pending) && sent[i] != atomic_load(&g_epoch)) {\n\t\t\t\tsent[i] = atomic_load(&g_epoch);")]),
    ("resend only from RUN", "U15", TIMEOUT, S,
     [(SEND_IF, "if (!atomic_load(&t->stop.pending) && s == GUEST_STOP_RUN) {")]),
    ("leave_run does not wait", "U7", says("U7", "EINTR"), S, [(SPIN, "while (0) {")]),
    ("late signal: CAS before clear, send while pending, wait only from SIG", "U12", says("U12", "late signal treated as foreign"), S,
     [(CLEAR, ""),
      (LOOP_SIG, "if (atomic_load(&t->stop.state) != GUEST_STOP_SIG) { atomic_store(&t->stop.pending, 0); return; }"),
      (MISSED, MISSED + "\n\t\tGS_HOOK(GS_HANDLER_CLEARED, t);\n\t\tatomic_store(&t->stop.pending, 0);"),
      (SEND_IF, "if (1) {"),
      (SPIN, "while (old == GUEST_STOP_SIG && atomic_load(&t->stop.pending)) {")]),
    ("leave_run waits only if old was SIG", "U12", says("U12", "EINTR"), S,
     [(SPIN, "while (old == GUEST_STOP_SIG && atomic_load(&t->stop.pending)) {")]),
    ("stopper sends while pending", "U13", says("U13", "own signal treated as foreign"), S, [(SEND_IF, "if (1) {")]),
    ("foreign signal ignored", "U14", says("U14", "survived a foreign SIGEMT"), S,
     [("signal(HA_STOP_SIGNAL, SIG_DFL);\n\t\traise(HA_STOP_SIGNAL);\n", "")]),
    ("new thread skips the gate", "U8", moved("U8"), S,
     [("\tleave_host(t);\n}", "\tatomic_store(&t->stop.state, GUEST_STOP_RUN);\n}")]),
    ("slot removed without the table lock", "U9", ASAN, T,
     [("\tguest_thr_lock();\n\tguest_thr_release(t);\n", "\tguest_thr_release(t);\n"),
      ("\tguest_thr_set_current(NULL);\n\tguest_thr_unlock();\n", "\tguest_thr_set_current(NULL);\n")]),
    ("parked thread does not reread the epoch", "U10", moved("U10"), S, [("} while (e & 1);", "} while (0);")]),
    ("timeout returns success", "U11", says("U11", "stop returned with a running thread"), S,
     [('die(waiting, "did not stop");', "return;")]),
    ("timeout after 5 ms", "U11", says("U11", "died before the timeout"), S,
     [("waited > GS_TIMEOUT_MS * 1000000ull", "waited > 5 * 1000000ull")]),
    ("timeout names another thread", "U11", says("U11", "died naming another thread"), S,
     [('die(waiting, "did not stop");', 'die(waiting - 1, "did not stop");')]),
    ("inherited mask left in place", "U18", TIMEOUT, S, [("\tpthread_sigmask(SIG_UNBLOCK, &s, NULL);\n", "\t(void)s;\n")]),
    ("timeout is a wall-clock deadline", "U19", says("U19", "a stopped process counted against the timeout"), S,
     [("now - last < 100000000ull ? now - last : 100000000ull", "now - last")]),
    ("handler without SA_RESTART", "U20", says("U20", "EINTR in a blocked read"), S, [(" | SA_RESTART", "")]),
    ("handler without SA_ONSTACK", "U21", says("U21", "handler not on the alternate stack"), S, [(" | SA_ONSTACK", "")]),
    ("nested stop not refused", "U22", says("U22", "a nested stop was not refused"), S,
     [('if (prev == GUEST_STOP_STOPPER) die(self->id, "started a stop inside a stop");', "")]),
    ("pending set after the mark", "U7", says("U7", "EINTR"), S,
     [("\t\t\t\tatomic_store(&t->stop.pending, 1);\n", ""),
      ("GS_HOOK(GS_BEFORE_KILL, t);\n", "GS_HOOK(GS_BEFORE_KILL, t);\n\t\t\t\t\tatomic_store(&t->stop.pending, 1);\n")]),
    ("unblocked only after the first gate", "U23", TIMEOUT, S,
     [("\tpthread_sigmask(SIG_UNBLOCK, &s, NULL);\n\tleave_host(t);\n",
       "\tleave_host(t);\n\tpthread_sigmask(SIG_UNBLOCK, &s, NULL);\n")]),
    ("woken before the epoch moves", "X3", says("X3", "a parked thread was not resumed"), S,
     [("atomic_fetch_add(&g_epoch, 1);\n\tha_stop_wake_all(&g_epoch);\n",
       "ha_stop_wake_all(&g_epoch);\n\tusleep(10000);\n\tatomic_fetch_add(&g_epoch, 1);\n")]),
    ("flush gets another range", "U1", says("U1", "flush got another range"), S,
     [("g_engine.flush(engines, n, addr, len);", "g_engine.flush(engines, n, addr + 4096, len);")]),
    ("fault_entry ignores where the context is", "F1", (1, r"F1: check .*forged\(tr, h, SIGEMT\)\) == 0"), S,
     [("if (translated_at(guest_thr_current(), pc)) return 0;", "")]),
    ("fault_entry takes any signal", "F1", (1, r"F1: check .*SIGALRM, forged\(no, h, SIGEMT\)\) == 0"), S,
     [("if (sig != SIGSEGV && sig != SIGBUS && sig != SIGILL && sig != SIGTRAP) return 0;", "(void)sig;")]),
    ("fault_entry ignores the signal number", "F1", (1, r"F1: check .*forged\(no, h, SIGBUS\)\) == 0"), S,
     [(" && a2 == HA_STOP_SIGNAL)", " && a2 != 0)")]),
    ("fault_entry rejects the handler's own entry", "F1", (1, r"F1: check .*forged\(h, 0, 0\)\) == 1"), S,
     [(" || pc == (uint64_t)(uintptr_t)on_stop_signal;", ";")]),
    ("fault_gate gates anywhere", "F2", says("F2", "fault_gate gated outside translated code"), S,
     [("if (translated_at(t, pc)) gate(t);", "(void)pc;\n\tif (t) gate(t);")]),
    ("stop stops at slot 63", "T2", says("T2", "counter moved during stop"), S,
     [("for (unsigned i = 0; i < GUEST_THR_MAX; i++) {\n\t\t\tstruct guest_thr *t = guest_thr_slot(i);",
       "for (unsigned i = 0; i < GUEST_THR_MAX - 1; i++) {\n\t\t\tstruct guest_thr *t = guest_thr_slot(i);")]),
    ("flush stops at slot 63", "T2", says("T2", "flush did not get every engine"), S,
     [("for (unsigned i = 0; i < GUEST_THR_MAX; i++) {\n\t\tstruct guest_thr *t = guest_thr_slot(i);\n\t\tif",
       "for (unsigned i = 0; i < GUEST_THR_MAX - 1; i++) {\n\t\tstruct guest_thr *t = guest_thr_slot(i);\n\t\tif")]),
    ("no pending-entry test in the fault handler", "U16", FAULT, S,
     [("return (a0 == (uint64_t)(uintptr_t)on_stop_signal", "return 0;\n\treturn (a0 == (uint64_t)(uintptr_t)on_stop_signal")]),
    ("failed send ignored", "U17", says("U17", "stop returned without a delivery"), S,
     [('if (GS_KILL(t) != 0) die(t->id, "could not be signalled");', "(void)GS_KILL(t);")]),
    # state restore, wake, flush and caller cases
    ("stopper asked to park returns without a gate", "X1", moved("X1"), S,
     [("if (prev == GUEST_STOP_RUN || prev == GUEST_STOP_SIG) leave_host(self);", "if (prev == GUEST_STOP_RUN) leave_host(self);")]),
    ("gate waits for one epoch only", "X2", moved("X2"), S,
     [("while ((e = atomic_load(&g_epoch)) & 1) {", "if ((e = atomic_load(&g_epoch)) & 1) {")]),
    ("end wakes nobody", "X3", says("X3", "a parked thread was not resumed"), S, [("ha_stop_wake_all(&g_epoch);", "")]),
    ("caller's engine not flushed", "X4", says("X4", "the caller's engine was not flushed"), S,
     [("if (t->used && t->engine) engines", "if (t != self && t->used && t->engine) engines")]),
    ("threads resumed before the flush", "X5", moved("X5"), S, [(FLUSH + "\t" + WAKE, WAKE + "\t" + FLUSH)]),
    ("parks outside translated code", "X6", says("X6", "a thread was parked holding a lock"), S,
     [("& 1) && translated_at(t, pc)) {", "& 1)) {")]),
    ("no gate at the end of the fault handler", "X7", TIMEOUT, S, [("if (translated_at(t, pc)) gate(t);", "(void)t;")]),
    ("stopper from the host left running", "X8", says("X8", "a caller in the host was left running"), S,
     [("else atomic_store(&self->stop.state, prev);", "else leave_host(self);")]),
    ("unregistered thread ignores a foreign signal", "U14", says("U14", "survived a foreign SIGEMT"), S,
     [(FOREIGN_IF, "if (!t) return;\n\t" + FOREIGN_IF)]),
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
    env = dict(os.environ, ASAN_OPTIONS="abort_on_error=0:exitcode=66:symbolize=0")
    try:
        r = subprocess.run([binary, *args], env=env, capture_output=True, text=True, errors="replace", timeout=90)
    except subprocess.TimeoutExpired:
        return None, "hung"
    return r.returncode, r.stdout + r.stderr


# S1 finds these by chance: they are counted over STRESS_RUNS runs, not required in every one. (name, [(old, new)...])
RELAXED = """#undef atomic_load
#undef atomic_store
#undef atomic_exchange
#undef atomic_fetch_add
#undef atomic_compare_exchange_strong
#define atomic_load(p) atomic_load_explicit(p, memory_order_relaxed)
#define atomic_store(p, v) atomic_store_explicit(p, v, memory_order_relaxed)
#define atomic_exchange(p, v) atomic_exchange_explicit(p, v, memory_order_relaxed)
#define atomic_fetch_add(p, v) atomic_fetch_add_explicit(p, v, memory_order_relaxed)
#define atomic_compare_exchange_strong(p, e, v) atomic_compare_exchange_strong_explicit(p, e, v, memory_order_relaxed, memory_order_relaxed)
"""
UNLOCK = "atomic_fetch_add(&g_epoch, 1);\n\tha_stop_wake_all(&g_epoch);\n\tguest_thr_unlock();\n"
STRESS = [
    ("all atomics relaxed", [("static struct guest_stop_engine g_engine;", RELAXED + "static struct guest_stop_engine g_engine;")]),
    ("epoch made even after the unlock",
     [(UNLOCK, "guest_thr_unlock();\n\tatomic_fetch_add(&g_epoch, 1);\n\tha_stop_wake_all(&g_epoch);\n")]),
    ("previous state stored before the lock", [("guest_thr_lock();\n\tg_prev = prev;", "g_prev = prev;\n\tguest_thr_lock();")]),
]
STRESS_RUNS = int(os.environ.get("GS_STRESS_RUNS", "20"))


def s1(binary):
    """One run of S1 as the run script does it: 'ok', the kind of failure, or an error."""
    for threads in ("8", "70"):
        st, text = one(binary, threads, "1500")
        if st == 1 and "S1: counter moved during stop" in text.splitlines():
            return "moved"
        if st == 70 and re.search(r"stop-the-world: guest thread \d+ did not stop", text):
            return "timeout"
        if st != 0 or ("ok S1 threads=%s " % threads) not in text:
            return "error: status %s %s" % (st, text[:200])
    return "ok"


def stress(out, arch):
    """The control must pass every run; prints how many runs catch each mutant. An error run is not a catch."""
    bad = 0
    for name, edits in [("control", [])] + STRESS:
        env = {"OUT": os.path.join(out, "stress")}
        if edits:
            src = mutate("guest_stop.c", edits, out)
            if src is None:
                print("FAIL %s: anchor does not match once" % name)
                bad += 1
                continue
            env["GS_SRC"] = src
        err = build(env)
        if err:
            print("FAIL %s: does not build\n%s" % (name, err))
            bad += 1
            continue
        got = [s1(os.path.join(env["OUT"], arch, "guest_stop_stress")) for _ in range(STRESS_RUNS)]
        errors = [g for g in got if g.startswith("error")]
        print("S1 %s: %d/%d moved, %d/%d timeout, %d/%d ok, %d errors%s" %
              (name, got.count("moved"), STRESS_RUNS, got.count("timeout"), STRESS_RUNS, got.count("ok"), STRESS_RUNS, len(errors),
               "  " + errors[0] if errors else ""))
        sys.stdout.flush()
        bad += bool(errors) or (not edits and got.count("ok") != STRESS_RUNS)
    return bad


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
    run_stress = not only or only == ["--stress"]
    only = [] if only == ["--stress"] else only
    unknown = set(only) - {m[0] for m in M}
    if unknown:
        print("no such mutant: %s" % ", ".join(sorted(unknown)))
        return 2
    out = os.environ.get("OUT", os.path.join(REPO, "build-macos", "guest_stop"))
    seam = os.path.join(MLDR, "host/host_arch.sh")
    arch = subprocess.run(["/bin/bash", "-c", '. "$0"; echo "$HOST_ARCH"', seam], capture_output=True, text=True,
                          check=True).stdout.strip()
    if sys.argv[1:] == ["--stress"]:
        return 1 if stress(out, arch) else 0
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
    if run_stress:
        bad += stress(out, arch)
    return 1 if bad or not n else 0


if __name__ == "__main__":
    sys.exit(main())
