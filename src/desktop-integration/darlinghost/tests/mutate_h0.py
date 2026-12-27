#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Proves the H0 tests catch each safety check being removed or weakened. Run with python3 -I.
Usage: mutate_h0.py [--list] [--only NAME]... [--jobs N] [--host arm64|x86_64]
Per probe: a fresh scratch tree outside the worktree, one exact text replacement (the anchor must occur exactly once), a build, then
the smallest existing test program and mode that covers it, which must print the expected FAIL line(s) and exit 1. Outcomes: caught;
survived (the tests stayed green: a gap in the tests, reported); error (anchor, build, timeout, or a different failure).
h0.sh has no case selection, so three dh-run cases repeat its checks here (same names, verified to still be in h0.sh).
Not probed: schema_ok's port class. Removing it changes nothing in H0, because each port's handler ignores the other port's ids.
Every child runs in its own process group with a time limit; only those groups are signalled, never a pid <= 1."""
import argparse, concurrent.futures as cf, fnmatch, os, re, shutil, signal, subprocess, sys, tempfile, threading, time
from pathlib import Path

D = Path(__file__).resolve().parents[1]; REPO = D.parents[2]; MS = REPO / "src/startup/mldr/macos/machsrv"
EXPECTED = 37  # the number of probes below; a full run must match
ARCH = subprocess.run(["bash", "-c", f". {REPO}/src/startup/mldr/macos/host/host_arch.sh && echo $HOST_ARCH"], capture_output=True, text=True).stdout.strip()
if not ARCH: sys.exit("mutate_h0: host_arch.sh gave no HOST_ARCH")
LIVE, ROOTS, MINE, LK = set(), set(), [], threading.RLock()  # RLock: the signal handler may interrupt its holder
STOPPING, SRC = False, None  # SRC: one copy of the sources, taken at the start, so an edit during a run cannot mix versions
PV, CL, DR = "provider/dh_provider.c", "client/dh_client.c", "provider/dh_run.c"

class Err(Exception): pass

def kill_group(pg, sig):
    if pg > 1:
        try: os.killpg(pg, sig)
        except OSError: pass

def stop(pgs):  # TERM, up to 20 s for the group to go (dh-run tears down its provider), then KILL
    for pg in pgs: kill_group(pg, signal.SIGTERM)
    end = time.time() + 20
    while time.time() < end and any(alive(pg) for pg in pgs): time.sleep(0.1)
    for pg in pgs: kill_group(pg, signal.SIGKILL)

def alive(pg):
    try: os.killpg(pg, 0); return True
    except OSError: return False

def on_signal(sig, _):
    global STOPPING
    with LK: STOPPING = True; pgs = list(LIVE)  # from here on run() starts nothing
    stop(pgs)
    for r in list(ROOTS): sweep(r)
    end = time.time() + 10  # a worker may still be copying sources into its directory
    while (left := [r for r in ROOTS if r.exists()]) and time.time() < end:
        for r in left: shutil.rmtree(r, ignore_errors=True)
        time.sleep(0.2)
    print(f"interrupted by signal {sig}; children stopped, scratch left: {[str(r) for r in left] or 'none'}", file=sys.stderr); os._exit(128 + sig)

def scratch(prefix, tmp):
    with LK:
        if STOPPING: raise Err("interrupted")
        r = Path(tempfile.mkdtemp(prefix=f"mutate_h0.{prefix}.", dir=tmp)); ROOTS.add(r); MINE.append(r); return r

def done(root):  # once stopping, the signal handler removes every directory
    with LK:
        if not STOPPING: ROOTS.discard(root)

def run(cmd, cwd, out, timeout, env=None, err=None):
    e = {k: v for k, v in os.environ.items() if not k.startswith(("DH_", "H0_"))}; e.update(env or {})
    with open(out, "wb") as o, open(err or str(out) + ".err", "wb") as x:
        with LK:
            if STOPPING: raise Err("interrupted")
            p = subprocess.Popen([str(c) for c in cmd], cwd=cwd, env=e, stdin=subprocess.DEVNULL, stdout=o, stderr=x, start_new_session=True); LIVE.add(p.pid)
        late = False
        try: p.wait(timeout)
        except subprocess.TimeoutExpired: late = True; stop([p.pid]); p.wait()
        kill_group(p.pid, signal.SIGKILL)  # whatever the command left in its group
        with LK: LIVE.discard(p.pid)
    return 124 if late else 128 - p.returncode if p.returncode < 0 else p.returncode

def cc(args, w, name, timeout=600):
    log = w / f"build-{name}.log"
    if run(["clang"] + args, w, log, timeout, err=str(log) + ".e"): raise Err(f"build {name} failed, see {log}.e")

def tree(root):  # only the sources the builds read; startup/ is shared read-only
    d = root / "src/desktop-integration/darlinghost"; d.mkdir(parents=True)
    for s in ("include", "provider", "client", "tests", "tools"): shutil.copytree((SRC or D) / s, d / s)
    (root / "src/startup").symlink_to(REPO / "src/startup"); return d

def mutate(path, anchor, repl):
    t = path.read_text(); n = t.count(anchor)
    if n != 1: raise Err(f"anchor occurs {n} times in {path.name}: {anchor!r}")
    path.write_text(t.replace(anchor, repl))

def cf_(t, opt="-O1 -g"): return ["-arch", ARCH, *opt.split(), "-Wall", "-Wextra", "-Wno-unused-parameter", "-Wno-error", f"-I{t}/include", f"-I{t}/provider", f"-I{MS}"]
def msrc(): return [str(MS / f) for f in ("machsrv.c", "xpc_lookup.c", "xpc_dict.c", "proxy.c")]

def v2inc(t, w):  # a copy of the headers whose API major is 2, first on the include path
    d = w / "v2inc"; shutil.copytree(t / "include", d); mutate(d / "darlinghost.h", "((0u << 16) | 1u)", "((2u << 16) | 1u)"); return d

def provider(t, w, out, v2=False):  # as tools/build_host.sh builds it (and h0.sh the v2 one)
    inc = [f"-I{v2inc(t, w)}"] if v2 else []
    cc(["-arch", ARCH, "-O2", "-Wall", "-Wextra", "-Wno-error", *inc, f"-I{t}/include", f"-I{t}/provider", f"-I{MS}", t / PV, t / "provider/dh_bootstrap_raw.c", "-o", out], w, out.name)
    subprocess.run(["codesign", "-s", "-", "-f", str(out)], capture_output=True)

def dhrun(t, w, out):
    cc(cf_(t, "-O2") + [t / DR, t / "provider/dh_bootstrap_raw.c", *msrc(), "-o", out], w, out.name); subprocess.run(["codesign", "-s", "-", "-f", str(out)], capture_output=True)

def hostlib(t, w, name="hostlib"):
    log = w / f"build-{name}.log"
    if run(["bash", t / "tools/build_client.sh", "host", ARCH, w / name, "-DDH_TEST_COUNTERS", "-Wno-error"], w, log, 600): raise Err(f"build {name} failed, see {log}.err")
    return w / name / "libdarlinghost_host.a"

def hclient(t, w, lib, out): cc(cf_(t) + [t / "tests/h0_host_client.c", lib, *msrc(), "-o", out], w, out.name)

def guest(t, w, lib, out):  # h0_guest CASE 1 built for the host: a constructor resolves the provider first, dh-run hosts it
    (w / "shim.c").write_text('#include "darlinghost_host.h"\n__attribute__((constructor)) static void init(void) { dh_host_resolve(); }\n')
    cc(["-arch", ARCH, "-O1", "-w", "-DCASE=1", f"-I{t}/include", t / "tests/h0_guest.c", w / "shim.c", lib, "-o", out], w, out.name)

def make_ctl(root, kinds):  # the unmutated binaries every probe borrows for the parts it does not mutate
    global SRC
    t = SRC = tree(root); B = root / "bin"; B.mkdir(); bn = {}
    log = root / "build-host.log"
    if run(["bash", t / "tools/build_host.sh", ARCH, B, "-Wno-error"], root, log, 900): raise Err(f"build_host.sh failed, see {log}.err")
    bn.update(prov=B / "dh-provider", drun=B / "dh-run")
    if "ptest" in kinds:
        cc(cf_(t) + [t / "tests/h0_provider_test.c", t / "provider/dh_bootstrap_raw.c", *msrc(), "-o", B / "h0_provider_test"], root, "ptest"); bn["ptest"] = B / "h0_provider_test"
        bn["prov_v2"] = B / "dh-provider-v2"; provider(t, root, bn["prov_v2"], True)
    if "squat" in kinds: cc(cf_(t) + [t / "tests/h0_fake_provider.c", t / "provider/dh_bootstrap_raw.c", "-o", B / "h0_fake_provider"], root, "fake"); bn["fake"] = B / "h0_fake_provider"
    if kinds & {"guest", "hclient"}:
        lib = hostlib(t, root); bn["lib"] = lib
        if "hclient" in kinds: hclient(t, root, lib, B / "h0_host_client"); bn["hclient"] = B / "h0_host_client"
        if "guest" in kinds: guest(t, root, lib, B / "g1"); bn["guest"] = B / "g1"
    return bn

def chk(name, got, want): return f"ok   {name}" if got == want else f"FAIL {name}: got {got}, want {want}"

def execute(kind, arg, bn, w):  # one run of the smallest covering test: (output lines, exit status)
    out, log = w / "out", w / "log"; H0 = (SRC / "tests/h0.sh").read_text()
    if kind == "ptest": rc = run([bn["ptest"], bn["prov_v2" if arg == "v2" else "prov"], log, arg, "1"], w, out, 900)
    elif kind == "hclient": rc = run([bn["hclient"], bn["prov"], arg], w, out, 300, {"H0_LOG": str(log)}, err=str(log))
    elif kind == "guest":
        n = len(re.findall(r"^int32_t dh_", (SRC / "include/darlinghost.h").read_text(), re.M)) - 2
        rc = run([bn["drun"], "--provider", bn["prov"], "--", bn["guest"]], w, out, 300, {"H0_NCALLS": str(n)}, err=str(log))
    else: lines = drun_case(kind, bn, w, out, log, H0); return lines, int(any(l.startswith("FAIL") for l in lines))
    return out.read_text(errors="replace").splitlines(), rc

def drun_case(kind, bn, w, out, log, H0):
    sl = w / "sleeper"; sl.symlink_to("/bin/sleep"); sh = w / "provider.sh"; B = "DH_PROVIDER_"
    if kind == "env":  # stale variables in dh-run's own environment must not reach the guest
        run([bn["drun"], "--provider", bn["prov"], "--", "/usr/bin/env"], w, out, 120, {B + "PIDVERSION": "1", "GUEST_" + B + "PIDVERSION": "2", B + "SERVICE": "x", B + "MODE": "test", "GUEST_" + B + "MODE": "test"}, err=str(log))
        o = out.read_text().splitlines(); pv = re.search(r"^dh-run: provider pid=\d+ pidversion=(\d+)", log.read_text(), re.M)
        got = [("dh-run: the guest gets the provider's pidversion despite DH_PROVIDER_* and GUEST_DH_PROVIDER_* in the parent", "|".join(l for l in o if l.startswith(B + "PIDVERSION=")), f"{B}PIDVERSION={pv and pv[1]}"),
               ("dh-run: a production run leaks no SERVICE, MODE or GUEST_ copy", sum(any(k in l for k in (B + "SERVICE", B + "MODE", "GUEST_" + B)) for l in o), 0)]
    elif kind == "pdeath":  # the provider kills itself 2 s after dh-run has verified it, while the guest runs
        sh.write_text(f"#!/bin/sh\n(n=0; until grep -q '^dh-run: provider pid=' {log} || [ $n -ge 600 ]; do {sl} 0.1; n=$((n + 1)); done; {sl} 2; kill -KILL $$) &\nexec {bn['prov']} \"$@\"\n"); sh.chmod(0o755)
        got = [("dh-run: the provider killed mid-run, exit status", run([bn["drun"], "--provider", sh, "--", sl, "15"], w, out, 120, err=str(log)), 6)]
    else:  # squat: a provider script that starts a fake provider holding the name
        sh.write_text(f"#!/bin/sh\n{bn['fake']} &\nexec {sl} 30\n"); sh.chmod(0o755)
        rc = run([bn["drun"], "--provider", sh, "--", sl, "1"], w, out, 120, err=str(log))
        got = [("dh-run: a squatter answers PING from another pid, exit status", rc, 5), ("dh-run: the reason is printed", log.read_text().count("PING reply came from pid"), 1)]
    if not all(n in H0 for n, _, _ in got): raise Err("h0.sh no longer has the dh-run checks this runner repeats")
    return [chk(*g) for g in got]

def leftovers(root):
    ps = subprocess.run(["ps", "-axo", "pid=,command="], capture_output=True, text=True).stdout
    # the program itself, or the script a shell runs, lies in root; a path elsewhere in the arguments (somebody's tail) does not count
    return [l.strip() for l in ps.splitlines() if any(str(root) in w for w in l.split()[1:3])]

def sweep(root):  # what still runs from this scratch directory (its path is unique to this run): stopped, and returned as text
    left = leftovers(root)
    for l in left:
        pid = int(l.split()[0])
        if pid > 1 and pid != os.getpid():
            try: os.kill(pid, signal.SIGKILL)
            except OSError: pass
    return left

# name, file, anchor, replacement, (kind, arg), expected FAIL lines (fnmatch), why this line
PROBES = [
 ("version", PV, "if ((q->body.api_version >> 16) != (DH_API_VERSION >> 16)) {", "if (0) {", ("ptest", "v2"), ['FAIL version: older client refused: got 0, want -3', 'FAIL version: newer client refused: got 0, want -3'], "major check in on_connect"),
 ("schema-size", PV, "h->msgh_size != s->size || ", "", ("ptest", "main"), ['FAIL hostile: wrong size: got 1, want 0'], "exact size in schema_ok"),
 ("schema-complex", PV, "|| !(h->msgh_bits & MACH_MSGH_BITS_COMPLEX) != !s->complex", "", ("ptest", "main"), ['FAIL hostile: raw port name, no complex bit: got 1, want 0'], "complex bit in schema_ok"),
 ("schema-ndesc", PV, "return !s->n_desc || ((const mach_msg_body_t *)(h + 1))->msgh_descriptor_count == s->n_desc;", "return 1;", ("ptest", "main"), ['FAIL hostile: raw port name, complex bit but no descriptors: got 1, want 0'], "descriptor count in schema_ok"),
 ("destroy-schema-reject", PV, "if (!schema_ok(h, DH_PORT_SERVICE)) { mach_msg_destroy(h); return; }", "if (!schema_ok(h, DH_PORT_SERVICE)) return;", ("ptest", "main"), ['FAIL hostile: raw port name, complex bit but no descriptors: got 1, want 0'], "destroy of a message the service port rejects"),
 ("destroy-connect", PV, "mach_msg_destroy(h); // what is left", "(void)0; // what is left", ("ptest", "main"), ['FAIL version, flags, gate: no connections, no port growth: got 1, want 0'], "destroy of what on_connect leaves (refused CONNECT rights)"),
 ("dead-name", PV, "kern_return_t k2 = mach_port_request_notification(t, client, MACH_NOTIFY_DEAD_NAME, 0, c->notify, MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev);", "kern_return_t k2 = 0;", ("ptest", "main"), ['FAIL dead client port: torn down by dead-name while the send right is held: got 0, want 1'], "the dead-name request on the client port"),
 ("no-senders", PV, "kern_return_t k1 = mach_port_request_notification(t, c->port, MACH_NOTIFY_NO_SENDERS, 1, c->notify, MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev);", "kern_return_t k1 = 0;", ("ptest", "main"), ['FAIL dropped send right: torn down by no-senders: got 0, want 1'], "the no-senders request"),
 ("no-senders-sync0", PV, "c->port, MACH_NOTIFY_NO_SENDERS, 1,", "c->port, MACH_NOTIFY_NO_SENDERS, 0,", ("ptest", "main"), ['FAIL connect: one connection: got 0, want 1', 'FAIL client death: exactly one teardown: got 0, want 1'], "sync = 0 fires at once, before the reply's MAKE_SEND"),
 ("kept-send-right", PV, "dispatch_resume(c->src); dispatch_resume(c->nsrc);", "dispatch_resume(c->src); dispatch_resume(c->nsrc); mach_port_insert_right(t, c->port, c->port, MACH_MSG_TYPE_MAKE_SEND);", ("ptest", "main"), ['FAIL dropped send right: torn down by no-senders: got 0, want 1', 'FAIL dropped send right: no port growth: got [12], want 0'], "the provider keeps a send right to the connection port"),
 ("notify-on-conn-port", PV, "if (!schema_ok(h, DH_PORT_CONNECTION)) { mach_msg_destroy(h); return; }", "if (h->msgh_id == MACH_NOTIFY_DEAD_NAME) { mach_msg_destroy(h); teardown(c, \"dead-name\"); return; }\n\tif (!schema_ok(h, DH_PORT_CONNECTION)) { mach_msg_destroy(h); return; }", ("ptest", "main"), ['FAIL hostile: forged dead-name on a connection port, both connections survive: got 2, want 0'], "closest: the schema reject is what drops a forged notice; here the connection port honours it"),
 ("client-pidversion", CL, "t->msgh_audit.val[7] != pidversion)", "0)", ("hclient", "rights"), ['FAIL 300 rounds: every result as expected (misses): got [56][0-9][0-9], want 0'], "reply audit pidversion check in await_reply"),
 ("pv-overflow", CL, "if (*s < '0' || *s > '9' || (v = v * 10 + (uint32_t)(*s - '0')) > 0xFFFFFFFFu) return -1;", "if (*s < '0' || *s > '9') return -1; v = v * 10 + (uint32_t)(*s - '0');", ("hclient", "resolve-big"), ['FAIL resolve-big: got 0, want -9'], "parse_pv without the 32-bit overflow test"),
 ("pv-trailing", CL, "if (*s < '0' || *s > '9' || (v = v * 10 + (uint32_t)(*s - '0')) > 0xFFFFFFFFu) return -1;", "if (*s < '0' || *s > '9') break; if ((v = v * 10 + (uint32_t)(*s - '0')) > 0xFFFFFFFFu) return -1;", ("hclient", "resolve-x"), ['FAIL resolve-x: got 0, want -9'], "parse_pv that stops at a trailing character"),
 ("run-spawned-pid", DR, "if (apid != ppid_) {", "if (0) {", ("squat", ""), ['FAIL dh-run: a squatter answers PING from another pid, exit status: got 0, want 5', 'FAIL dh-run: the reason is printed: got 0, want 1'], "dh-run's audit pid == spawned pid check"),
 ("cap-per-pid", PV, "if (mine >= MAX_PER_PID) {", "if (0) {", ("ptest", "main"), ['FAIL per-pid cap: 9th connect: got 0, want -4'], "per-pid connection cap"),
 ("cap-global", PV, "if (live >= MAX_CONNS) {", "if (0) {", ("ptest", "main"), ['FAIL global cap: the 65th connect: got 0, want -4'], "global connection cap"),
 ("gate-nondriver", PV, "|| pid != driver_pid || pv != driver_pidversion))", "))", ("ptest", "test"), ['FAIL test: DH_TEST from a non-driver refused: got 0, want -1', "FAIL test: an unnamed process's DH_TEST connects refused: got 0, want 1"], "the driver identity test (pid and pidversion together; the pid test alone is redundant with the pidversion test)"),
 ("gate-pidversion", PV, "|| pv != driver_pidversion))", "))", ("ptest", "test"), ["FAIL test: a re-executed driver's DH_TEST connects refused: got 0, want 1"], "the pidversion binding of the DH_TEST gate"),
 ("flags-unknown", PV, "if (q->body.flags & ~(DH_OFFSCREEN | DH_TEST)) {", "if (0) {", ("ptest", "main"), ['FAIL flags: unknown bits 0x4 refused: got 0, want -1', 'FAIL flags: unknown bits 0x80000000 refused: got 0, want -1'], "unknown flag bits in on_connect"),
 ("client-mode-bits", CL, "if (rep->body.provider_mode & ~allowed) {", "if (0) {", ("hclient", "mode"), ['FAIL flags 0 refused: got 0, want -9', 'FAIL DH_OFFSCREEN refused: got 0, want -9'], "client refusal of mode bits it did not ask for"),
 ("send-simple-release", CL, "if (kr == MACH_SEND_TIMED_OUT) drop_send(h.msgh_remote_port);", "(void)0;", ("hclient", "pingfull"), ['FAIL references after 120 pings to a stopped provider (drift): got 1[01][0-9], want 0'], "release of the right a timed-out send hands back"),
 ("max-rects", CL, "n_rects > DH_MAX_RECTS ? DH_E_LIMIT : ", "", ("guest", ""), ['FAIL dh_present rects: NULL with 1 or 17 is INVAL, 16 is the stub, 17 is LIMIT, 0 needs no array (misses): got 1, want 0'], "the DH_MAX_RECTS limit in dh_present (h0_guest case 1, built for the host)"),
 ("desc-type", PV, "q->client.type != MACH_MSG_PORT_DESCRIPTOR || q->client.disposition != MACH_MSG_TYPE_PORT_SEND || ", "", ("ptest", "main"), ['FAIL hostile: complex bit with an out-of-line descriptor: got [1-9]*, want 0', 'FAIL hostile: complex bit with a receive right: got [1-9]*, want 0'], "descriptor type and disposition of the client port"),
 ("desc-disposition", PV, "q->client.disposition != MACH_MSG_TYPE_PORT_SEND || ", "", ("ptest", "main"), ['FAIL hostile: complex bit with a receive right: got [1-9]*, want 0'], "disposition of the client port"),
 ("dup-client", PV, "if (conns[i].used && conns[i].client == client) {", "if (0) {", ("ptest", "main"), ['FAIL duplicate client port: refused: got 0, want -1'], "one connection per client port"),
 ("dead-name-refs", PV, "for (int i = 0; i < 8 && !mach_port_deallocate(mach_task_self(), c->client); i++) ;", "mach_port_deallocate(mach_task_self(), c->client);", ("ptest", "main"), ['FAIL caps: refusals leave no port growth: got 1, want 0'], "release of the references dead-name notices add"),
 ("conn-schema", PV, "if (!schema_ok(h, DH_PORT_CONNECTION)) { mach_msg_destroy(h); return; }", "", ("ptest", "main"), ['FAIL hostile: wrong-size disconnect on a connection port, both connections survive: got [12], want 0'], "the whole schema check on the connection port"),
 ("name-parent", PV, " && pid == getppid()", "", ("ptest", "test"), ['FAIL test: naming by a non-parent is ignored: got 0, want 1'], "only the launcher names the test driver"),
 ("name-once", PV, "test_mode && driver_pid < 0 && !any_connect", "test_mode && !any_connect", ("ptest", "test"), ['FAIL test: a second naming*'], "the driver is named once"),
 ("name-before-connect", PV, " && !any_connect", "", ("ptest", "test2"), ['FAIL test2: naming after*'], "the driver is named before any CONNECT"),
 ("name-test-mode", PV, "h->msgh_id == DH_MSG_TEST_DRIVER && test_mode && driver_pid", "h->msgh_id == DH_MSG_TEST_DRIVER && driver_pid", ("ptest", "main"), ['FAIL test gate: naming ignored*'], "naming needs --test"),
 ("connect-timeout-release", CL, "if (MACH_MSGH_BITS_LOCAL(q.h.msgh_bits) == MACH_MSG_TYPE_MOVE_SEND_ONCE) drop_send(q.h.msgh_local_port);", "", ("hclient", "stall"), ['FAIL dead names left (drift): got [1-9]*, want 0'], "release of the reply right a timed-out CONNECT hands back"),
 ("handle-generation", CL, "&& handle_of(i) == h ?", "?", ("guest", ""), ['FAIL the old handle stays stale after reuse: got 0, want -2'], "a stale handle must not reach a newer connection"),
 ("null-rects", CL, "!rects && n_rects ? DH_E_INVAL : ", "", ("guest", ""), ['FAIL dh_present rects: NULL with 1 or 17 is INVAL, 16 is the stub, 17 is LIMIT, 0 needs no array (misses): got 2, want 0'], "NULL rects with a count"),
 ("run-env-scrub", DR, "if (strncmp(*e, \"DH_PROVIDER_\", 12) && strncmp(*e, \"GUEST_DH_PROVIDER_\", 18)) v[k++] = *e;", "v[k++] = *e;", ("env", ""), ["FAIL dh-run: the guest gets the provider's pidversion*", 'FAIL dh-run: a production run leaks no SERVICE, MODE or GUEST_ copy: got [1-9], want 0'], "dh-run removes inherited provider variables"),
 ("run-provider-death", DR, "if (w != gpid && waitpid(ppid_, NULL, WNOHANG) == ppid_) {", "if (0) {", ("pdeath", ""), ['FAIL dh-run: the provider killed mid-run, exit status: got 0, want 6'], "dh-run ends when the provider dies"),
]

def judge(want, lines, rc, ptest):
    fails = [l for l in lines if l.startswith("FAIL")]
    if rc == 0 and not fails: return "survived", "tests stayed green"
    miss = [w for w in want if not any(fnmatch.fnmatchcase(f, w) for f in fails)]
    if ptest and "ok   provider alive at the end, and ended by SIGTERM" not in lines: miss.append("the provider lived to the end")  # a crash fails many cases
    if miss or rc != 1 or not want: return "error", f"rc={rc} missing={miss} fails={fails[:6]}"
    return "caught", "; ".join(fails[:2])

def borrow(bn, root):  # its own copy of the control binaries, so that whatever outlives a test is found by this directory's path
    (root / "bin").mkdir(); return {k: Path(shutil.copy2(v, root / "bin" / v.name)) for k, v in bn.items()}

def probe(p, bn, tmp):
    name, f, anchor, repl, (kind, arg), want, why = p; root = scratch(name, tmp); t0 = time.time()
    try:
        t = tree(root); w = root; mutate(t / f, anchor, repl); b = borrow(bn, root); B = root / "mut"; B.mkdir()
        if f == PV: b["prov_v2" if arg == "v2" else "prov"] = B / "dh-provider"; provider(t, w, b["prov_v2" if arg == "v2" else "prov"], arg == "v2")
        elif f == DR: b["drun"] = B / "dh-run"; dhrun(t, w, b["drun"])
        else:
            lib = hostlib(t, w)
            if kind == "hclient": b["hclient"] = B / "h0_host_client"; hclient(t, w, lib, b["hclient"])
            else: b["guest"] = B / "g1"; guest(t, w, lib, b["guest"])
        lines, rc = execute(kind, arg, b, w); how, msg = judge(want, lines, rc, kind == "ptest")
    except (Err, OSError) as e: how, msg = "error", str(e)
    left = sweep(root)
    if left: how, msg = "error", f"left running, now killed: {left[:3]}"
    done(root)
    if how == "caught": shutil.rmtree(root, ignore_errors=True)
    else: msg += f" [kept {root}]"
    return name, how, msg, time.time() - t0

def control(key, bn, tmp):
    kind, arg = key; root = scratch(f"control-{kind}-{arg or 'x'}", tmp)
    try: lines, rc = execute(kind, arg, borrow(bn, root), root); bad = [l for l in lines if l.startswith("FAIL")]
    except (Err, OSError) as e: lines, rc, bad = [], 99, [str(e)]
    bad += [f"left running: {l}" for l in sweep(root)]
    done(root)
    if rc or bad: return key, f"control {kind} {arg} not green: rc={rc} {bad[:4]} [kept {root}]"
    shutil.rmtree(root, ignore_errors=True); return key, None

def main(argv):
    global ARCH
    ap = argparse.ArgumentParser(); ap.add_argument("--list", action="store_true"); ap.add_argument("--only", action="append", default=[]); ap.add_argument("--jobs", type=int, default=1); ap.add_argument("--host", choices=("arm64", "x86_64"), default=ARCH)
    a = ap.parse_args(argv); ARCH = a.host; names = [p[0] for p in PROBES]
    if len(set(names)) != len(names): print("duplicate probe names", file=sys.stderr); return 2
    bad = [n for n in a.only if n not in names]
    if bad: print(f"unknown probe(s): {bad}", file=sys.stderr); return 2
    sel = [p for p in PROBES if not a.only or p[0] in a.only]
    if a.list:
        for p in sel: print(f"{p[0]:22} {p[1]:23} {p[4][0] + ':' + (p[4][1] or '-'):18} {p[6]}")
        print(f"{len(sel)} probes (host arch {ARCH})"); return 0
    for s in (signal.SIGINT, signal.SIGTERM, signal.SIGHUP): signal.signal(s, on_signal)
    t0 = time.time(); tmp = tempfile.gettempdir(); keys = sorted({p[4] for p in sel}); res = []
    base = scratch("ctl", tmp)
    try: bn = make_ctl(base, {k[0] for k in keys})
    except (Err, OSError) as e: print(f"control build failed: {e} [kept {base}]"); return 1
    bad = {}
    with cf.ThreadPoolExecutor(a.jobs) as ex:
        for key, msg in ex.map(lambda k: control(k, bn, tmp), keys):
            print(f"control {key[0]}:{key[1] or '-'}: {msg or 'green'}", flush=True)
            if msg: bad[key] = msg
        todo = [p for p in sel if p[4] not in bad]
        for p in sel:
            if p[4] in bad: res.append((p[0], "error", bad[p[4]], 0))
        for r in ex.map(lambda p: probe(p, bn, tmp), todo):
            print(f"{r[0]:22} {r[1].upper():9} {r[3]:6.1f}s  {r[2]}", flush=True); res.append(r)
    done(base); shutil.rmtree(base, ignore_errors=True)
    n = len(res); c = sum(r[1] == "caught" for r in res); s = sum(r[1] == "survived" for r in res); e = n - c - s
    time.sleep(1); left = [l for r in MINE for l in sweep(r)]
    print(f"wall time {time.time() - t0:.0f}s, left running: {left or 'nothing'}")
    full = not a.only and n == EXPECTED
    if not a.only and n != EXPECTED: print(f"FAIL probe count: ran {n}, expected {EXPECTED}")
    print(f"probes run {n}, caught {c}, survived {s}, errors {e}")
    return 0 if c == n and e == 0 and not left and (a.only or full) else 1

if __name__ == "__main__": sys.exit(main(sys.argv[1:]))
