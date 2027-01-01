#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Proves the ring tests catch each safety check of dh_ring.h being removed or weakened. Run with python3 -I.
Usage: mutate_ring.py [--list] [--only NAME]... [--jobs N] [--host arm64|x86_64]
Per probe: one exact text replacement in a private copy of the header (the anchor must occur exactly once), a build, then the smallest
mode of ring_test that covers it, which must print the expected FAIL line(s). Outcomes: caught; survived (the tests stayed green: a gap
in the tests, reported); error (anchor, build, or a different failure).
Kinds: plain is ring_test; script is the -DSCRIPT build, which sees each shared access and its memory order, so it catches ordering
mutants on every arch; tsan is ThreadSanitizer, which must report a race inside dh_shared_in or dh_shared_out; ir is ring_barrier.sh, which reads what
clang makes of the header and executes nothing.
Not probed: the compiler barrier at the end of dh_shared_out and dh_shared_in. The shared side is volatile, which clang neither repeats nor merges,
so without the barrier the tests stay green too; it only keeps the peer's writes out of the optimizer's view of the private copy.
Every child runs in its own process group with a time limit; only those groups are signalled, never a pid <= 1."""
import argparse, concurrent.futures as cf, fnmatch, os, shutil, signal, subprocess, sys, tempfile, threading, time
from pathlib import Path

if not hasattr(os, "waitid"): sys.exit("mutate_ring: this Python has no os.waitid; use a newer one")
D = Path(__file__).resolve().parents[1]; REPO = D.parents[2]
ARCH = subprocess.run(["bash", "-c", '. "$1/src/startup/mldr/macos/host/host_arch.sh" && echo $HOST_ARCH', "sh", str(REPO)], capture_output=True, text=True).stdout.strip()
if not ARCH: sys.exit("mutate_ring: host_arch.sh gave no HOST_ARCH")
LIVE, STARTED, LK, STOPPING = set(), set(), threading.Lock(), False  # only worker threads call run(), so the signal handler, which runs in the main thread, can wait for LK
ROOT = SRC = TEST = None  # one scratch directory, and one copy of the sources taken at the start
FLAGS = {"plain": ["-O2"], "script": ["-O2", "-DSCRIPT"], "tsan": ["-O1", "-fno-inline", "-fsanitize=thread"]}  # no inlining: a report must name dh_shared_in or dh_shared_out itself

class Err(Exception): pass

def kill_group(pg):
    if pg > 1:
        try: os.killpg(pg, signal.SIGKILL)
        except OSError: pass

def on_signal(sig, _):
    global STOPPING
    signal.pthread_sigmask(signal.SIG_BLOCK, (signal.SIGINT, signal.SIGTERM, signal.SIGHUP))  # a second signal must not wait for LK here
    with LK:  # from here on run() starts nothing; workers reap only under LK, so no number in LIVE is stale
        STOPPING = True
        for pg in LIVE: kill_group(pg)
    end = time.time() + 10  # a worker may still be writing its header
    while ROOT and ROOT.exists() and time.time() < end: shutil.rmtree(ROOT, ignore_errors=True); time.sleep(0.1)
    print(f"interrupted by signal {sig}; children stopped, scratch left: {ROOT if ROOT and ROOT.exists() else 'none'}", file=sys.stderr, flush=True); os._exit(128 + sig)

def run(cmd, out, timeout):
    with open(out, "wb") as o:
        with LK:
            if STOPPING: raise Err("interrupted")
            env = dict(os.environ, TSAN_OPTIONS="halt_on_error=0 abort_on_error=0 exitcode=66")
            p = subprocess.Popen([str(c) for c in cmd], cwd=ROOT, env=env, stdin=subprocess.DEVNULL, stdout=o, stderr=o, start_new_session=True); LIVE.add(p.pid); STARTED.add(p.pid)
        end = time.time() + timeout
        while not os.waitid(os.P_PID, p.pid, os.WEXITED | os.WNOHANG | os.WNOWAIT) and time.time() < end: time.sleep(0.02)
        with LK:  # WNOWAIT left the leader unreaped, so its number is still ours when the group is killed
            late = time.time() >= end; kill_group(p.pid); p.wait(); LIVE.discard(p.pid)
    return 124 if late and p.returncode < 0 else p.returncode

def leftovers():  # processes that still run in one of our groups; a group number that somebody else got since does not have ROOT in its command
    ps = subprocess.run(["ps", "-axo", "pgid=,pid=,command="], capture_output=True, text=True).stdout
    return [l.strip() for l in ps.splitlines() if int(l.split()[0]) in STARTED and str(ROOT) in l]

def build(header, kind, w):
    (w / "include").mkdir(parents=True); shutil.copy2(SRC / "darlinghost.h", w / "include"); shutil.copy2(SRC / "dh_shared.h", w / "include"); (w / "include/dh_ring.h").write_text(header)
    if kind == "ir": return
    cmd = ["clang", "-arch", ARCH, "-std=c11", "-g", "-D_DARWIN_C_SOURCE", *FLAGS[kind], f"-I{w}/include", TEST, "-o", w / "ring_test"]
    if run(cmd, w / "build.log", 300): raise Err("build failed: " + (w / "build.log").read_text(errors="replace")[:300])

def execute(kind, mode, w):  # the program's FAIL lines; a crash or a race becomes one too
    rc = run(["bash", TEST.parent / "ring_barrier.sh", w / "include"] if kind == "ir" else [w / "ring_test", mode], w / "out", 200); text = (w / "out").read_text(errors="replace"); lines = text.splitlines()
    fails = [l for l in lines if l.startswith("FAIL ")]
    if any("WARNING: ThreadSanitizer: data race" in l and any("#0 dh_shared_in " in x or "#0 dh_shared_out " in x for x in lines[i:i + 5]) for i, l in enumerate(lines)): fails.append("FAIL tsan: race in dh_shared")
    if rc and not fails: fails.append(f"FAIL {mode}: exit status {rc}")
    return fails

I, S, H, U = ("ir", "barrier"), ("script", "script"), ("plain", "hostile"), ("plain", "unit")
C = ("plain", "cache")
G, A, T, TS = ("plain", "guard"), ("plain", "attack"), ("plain", "threads"), ("tsan", "threads")
RACE = ["FAIL tsan: race in dh_shared"]
PUSH = "\tdh_ring_in(r, r->own, recs, n);\n\tr->own += n;\n\tdh_ring_store(r->mine, r->own);\n"
POP = "\tdh_ring_out(r, r->own, recs, n);\n\tr->own += n;\n\tdh_ring_store(r->mine, r->own);\n"
EARLY = "\tdh_ring_store(r->mine, r->own + n);\n"
WR = "\tdh_ring_in(r, r->own, &len, 4);\n"
RD = "\tdh_ring_out(r, r->own + r->fixed, payload, len);\n"
LIMIT = "limit = r->side == DH_RING_PRODUCER ? r->own - r->seen : r->cap - (r->seen - r->own);"
OUT2 = "\tif (n > first) dh_shared_out((uint8_t *)dst + (size_t)first * r->unit, r->data, (size_t)(n - first) * r->unit);\n"
IN2 = "\tif (n > first) dh_shared_in(r->data, (const uint8_t *)src + (size_t)first * r->unit, (size_t)(n - first) * r->unit);\n"
CLAMP_IN = "\tif (first > n) first = n;\n\tdh_shared_in(r->data"
CLAMP_OUT = "\tif (first > n) first = n;\n\tdh_shared_out(dst"
def init(want): return [f"FAIL init: {want}: got 0, want -1"]

# name, anchor, replacement, (kind, mode), expected FAIL lines (fnmatch), what is weakened
PROBES = [
 # ordering
 ("acquire-script", "__ATOMIC_ACQUIRE", "__ATOMIC_RELAXED", S, ["FAIL order: push: got load-weak in store-release, want load-acquire in store-release"], "load of the peer's index"),
 ("acquire-tsan", "__ATOMIC_ACQUIRE", "__ATOMIC_RELAXED", TS, RACE, "the same, by ThreadSanitizer"),
 ("release-script", "__ATOMIC_RELEASE", "__ATOMIC_RELAXED", S, ["FAIL order: push: got load-acquire in store-weak, want load-acquire in store-release"], "store of the own index"),
 ("release-tsan", "__ATOMIC_RELEASE", "__ATOMIC_RELAXED", TS, RACE, "the same, by ThreadSanitizer"),
 ("push-early", PUSH, EARLY + PUSH, S, ["FAIL order: push: got load-acquire store-release in store-release, want *"], "head stored before the data"),
 ("push-early-tsan", PUSH, EARLY + PUSH, TS, RACE, "the same, by ThreadSanitizer"),
 ("pop-early", POP, EARLY + POP, S, ["FAIL order: pop: got load-acquire store-release out store-release, want *"], "tail stored before the data is read"),
 ("pop-early-tsan", POP, EARLY + POP, TS, RACE, "the same, by ThreadSanitizer"),
 ("write-early", WR, "\tdh_ring_store(r->mine, r->own + r->fixed + len);\n" + WR, S, ["FAIL order: write: got load-acquire store-release in in in store-release, want *"], "head stored before a byte record"),
 ("write-early-tsan", WR, "\tdh_ring_store(r->mine, r->own + r->fixed + len);\n" + WR, TS, RACE, "the same, by ThreadSanitizer"),
 ("read-early", RD, "\tdh_ring_store(r->mine, r->own + r->cur);\n" + RD, S, ["FAIL order: read: got store-release out store-release, want out store-release"], "tail stored before the payload is read"),
 ("read-early-tsan", RD, "\tdh_ring_store(r->mine, r->own + r->cur);\n" + RD, TS, RACE, "the same, by ThreadSanitizer"),
 # the peer's index
 ("producer-any-tail", LIMIT, LIMIT.replace("r->own - r->seen :", "UINT32_MAX :"), H, ["FAIL hostile: bad tail accepted by the producer (times): got *, want 0"], "producer's index check"),
 ("consumer-any-head", LIMIT, LIMIT.replace("r->cap - (r->seen - r->own)", "UINT32_MAX"), H, ["FAIL hostile: bad head accepted by the consumer (times): got *, want 0"], "consumer's index check"),
 ("consumer-any-head-guard", LIMIT, LIMIT.replace("r->cap - (r->seen - r->own)", "UINT32_MAX"), A, ["FAIL attack: record consumer: got 10[0-9]*, want 0"], "the same: the stray access hits an unmapped page"),
 ("producer-to-cap", LIMIT, LIMIT.replace("r->own - r->seen :", "r->cap :"), H, ["FAIL hostile: bad tail accepted by the producer (times): got *, want 0"], "tail may pass head by up to the capacity"),
 ("consumer-from-seen", LIMIT, LIMIT.replace("r->cap - (r->seen - r->own)", "r->cap"), H, ["FAIL hostile: bad head accepted by the consumer (times): got *, want 0"], "head may be a capacity past the last seen one"),
 ("index-off-by-one", "if (v - r->seen > limit)", "if (v - r->seen > limit + 1)", H, ["FAIL hostile: bad tail accepted by the producer (times): got *, want 0", "FAIL hostile: bad head accepted by the consumer (times): got *, want 0"], "one step too many"),
 ("index-not-modular", "if (v - r->seen > limit)", "if (v < r->seen || v > r->seen + limit)", U, ["FAIL records: counts (misses): got *, want 0"], "plain instead of modular comparison"),
 ("seen-not-kept", "\tr->seen = v;\n", "", H, ["FAIL hostile: tail moves back: got 0, want -7", "FAIL hostile: head moves back: got 0, want -7"], "the last valid index is forgotten"),
 ("index-reread", "\tr->seen = v;\n", "\tr->seen = v = dh_ring_load(r->theirs);\n", S, ["FAIL order: push: got load-acquire load-acquire in store-release, want *"], "the index is read again after its check"),
 ("own-from-shared", PUSH, "\tr->own = dh_ring_load(r->mine);\n" + PUSH, H, ["FAIL hostile: the producer ignores what the peer wrote into head: got 0, want 1"], "the producer takes its own index from shared memory"),
 ("own-from-shared-pop", POP, "\tr->own = dh_ring_load(r->mine);\n" + POP, H, ["FAIL hostile: the consumer ignores what the peer wrote into tail: got 0, want 1"], "the consumer takes its own index from shared memory"),
 ("not-sticky", "\tif (r->err) return r->err;\n\tv = dh_ring_load", "\tv = dh_ring_load", H, ["FAIL hostile: a repaired index does not repair the ring: got 0, want -7"], "a broken ring recovers"),
 ("fail-forgets", "{ return r->err = DH_E_DISCONNECTED; }", "{ (void)r; return DH_E_DISCONNECTED; }", H, ["FAIL hostile: a repaired index does not repair the ring: got 0, want -7"], "the error is returned but not kept"),
 ("read-when-broken", "\tif (r->err) return r->err;\n\tif (!r->cur)", "\tif (!r->cur)", H, ["FAIL hostile: read after the ring broke: got 0, want -7", "FAIL hostile: and it released nothing: got 13, want 0"], "read ignores the sticky error"),
 # space and copying
 ("push-no-room-check", "\tif (n > room) n = room;\n", "", U, ["FAIL records: counts (misses): got *, want 0"], "push overwrites unread records"),
 ("pop-no-ready-check", "\tif (n > ready) n = ready;\n", "", U, ["FAIL records: counts (misses): got *, want 0"], "pop hands out records that are not there"),
 ("write-no-room-check", "\tif (r->fixed + len > room) return DH_OK;\n", "", U, ["FAIL bytes: counts (misses): got *, want 0"], "write overwrites unread records"),
 ("write-room-without-header", "if (r->fixed + len > room)", "if (len > room)", U, ["FAIL bytes: counts (misses): got *, want 0"], "the header is not counted"),
 ("in-no-split", CLAMP_IN, CLAMP_IN.replace("if (first > n) first = n;", "first = n;"), G, ["FAIL guard: records, unmapped page after the data: got 10[0-9]*, want 0", "FAIL guard: bytes, unmapped page after the data: got 10[0-9]*, want 0"], "write past the end of the data"),
 ("out-no-split", CLAMP_OUT, CLAMP_OUT.replace("if (first > n) first = n;", "first = n;"), G, ["FAIL guard: records, unmapped page after the data: got 10[0-9]*, want 0", "FAIL guard: bytes, unmapped page after the data: got 10[0-9]*, want 0"], "read past the end of the data"),
 ("in-no-split-region", CLAMP_IN, CLAMP_IN.replace("if (first > n) first = n;", "first = n;"), U, ["FAIL records: bytes outside the ring (misses): got *, want 0", "FAIL bytes: bytes outside the ring (misses): got *, want 0"], "the same, inside a larger region"),
 ("in-no-second-piece", IN2, "", U, ["FAIL records: contents (misses): got *, want 0", "FAIL bytes: contents (misses): got *, want 0"], "the piece after the wrap is not written"),
 ("out-no-second-piece", OUT2, "", U, ["FAIL records: contents (misses): got *, want 0", "FAIL bytes: contents (misses): got *, want 0"], "the piece after the wrap is not read"),
 # memory whose cache mode a guest changed
 ("cache-in-memcpy", "\tdh_shared_in(r->data + (size_t)pos * r->unit, src, (size_t)first * r->unit);", "\t__builtin_memcpy(r->data + (size_t)pos * r->unit, src, (size_t)first * r->unit);", C, ["FAIL cache: * ring in memory of cache mode 2, odd addresses and sizes: got 10, want 0"], "a memcpy into the data area"),
 ("cache-out-memcpy", "\tdh_shared_out(dst, r->data + (size_t)pos * r->unit, (size_t)first * r->unit);", "\t__builtin_memcpy(dst, r->data + (size_t)pos * r->unit, (size_t)first * r->unit);", C, ["FAIL cache: * ring in memory of cache mode 2, odd addresses and sizes: got 10, want 0"], "a memcpy out of the data area"),
 # lengths
 ("write-no-max", "if (len > r->cap / 2 - r->fixed) return DH_E_TOO_BIG;", "", U, ["FAIL limits: one byte more: got 0, want -5", "FAIL limits: length 2^32 - 1: got *, want 0"], "a record over capacity/2 is written"),
 ("write-max-off-by-one", "if (len > r->cap / 2 - r->fixed) return DH_E_TOO_BIG;", "if (len > r->cap / 2 - r->fixed + 1) return DH_E_TOO_BIG;", U, ["FAIL limits: one byte more: got 0, want -5"], "one byte over capacity/2"),
 ("write-max-minus-one", "if (len > r->cap / 2 - r->fixed) return DH_E_TOO_BIG;", "if (len >= r->cap / 2 - r->fixed) return DH_E_TOO_BIG;", U, ["FAIL limits: payload of exactly capacity/2 with its header: got 0, want 1"], "exactly capacity/2 is refused"),
 ("write-max-overflow", "if (len > r->cap / 2 - r->fixed) return DH_E_TOO_BIG;", "if (r->fixed + len > r->cap / 2) return DH_E_TOO_BIG;", U, ["FAIL limits: length 2^32 - 1: got *, want 0"], "the sum wraps at 2^32"),
 ("peek-no-max", "l > r->cap / 2 - r->fixed || ", "", H, ["FAIL hostile: length 25, over capacity/2: got 0, want -7"], "the consumer takes a record over capacity/2"),
 ("peek-no-have", " || l > have - r->fixed", "", H, ["FAIL hostile: length one more than published: got 0, want -7"], "the consumer takes a record that is not all published"),
 ("peek-no-check", "\tif (l > r->cap / 2 - r->fixed || l > have - r->fixed) return dh_ring_fail(r);\n", "", H, ["FAIL hostile: length 2^32 - 1: got 0, want -7"], "no length check at all"),
 ("peek-short-header", "\tif (have < r->fixed) return dh_ring_fail(r); // a producer publishes whole records only\n", "", H, ["FAIL hostile: only 7 bytes of the 8 before the payload: got 0, want -7", "FAIL hostile: only 1 byte published: got 0, want -7"], "less than a header is published"),
 ("read-rereads-length", "\tlen = r->cur - r->fixed;\n", "\tdh_ring_out(r, r->own, &len, 4); r->cur = r->fixed + len;\n", S, ["FAIL refetch: read takes the length that was checked: got -5, want 0"], "read fetches the prefix again"),
 ("read-no-size", "\tif (len > payload_bytes) return DH_E_TOO_BIG;\n", "\t(void)payload_bytes;\n", U, ["FAIL bytes: counts (misses): got *, want 0"], "read overruns the caller's buffer"),
 ("read-keeps-cur", "\tr->own += r->cur;\n\tr->cur = 0;\n", "\tr->own += r->cur;\n", U, ["FAIL misuse: a second read needs a new peek: got 0, want -1"], "a second read releases unchecked bytes"),
 # slots
 ("slot-not-held", "|| !(s->held >> v & 1)", "", U, ["FAIL slots: never lent is refused: got 0, want -7", "FAIL slots: double release is refused: got 0, want -7"], "a slot the peer does not hold"),
 ("slot-range", "if (v >= s->count || ", "if (", U, ["FAIL slots: 32 is refused: got 0, want -7"], "a slot number past the end"),
 ("slot-stays-held", "\ts->held &= ~(1u << v);\n", "", U, ["FAIL slots: and can be lent again: got -1, want 0", "FAIL slots: double release is refused: got 0, want -7"], "a released slot stays held"),
 ("slot-not-sticky", "(s->held >> v & 1)) return dh_ring_fail(r);", "(s->held >> v & 1)) return DH_E_DISCONNECTED;", U, ["FAIL slots: and the ring stays broken: got 0, want -7"], "a bad slot does not break the ring"),
 ("slot-lend-twice", "|| (s->held >> slot & 1)", "", U, ["FAIL slots: lend 0 again: got 0, want -1"], "a held slot is lent again"),
 ("slot-lend-range", "if (slot >= s->count || ", "if (", U, ["FAIL slots: lend 3 of 3: got 0, want -1"], "a slot past the end is lent"),
 ("slot-count-range", "|| count > DH_SLOTS_MAX", "", U, ["FAIL slots: init 33: got 0, want -1"], "more slots than bits"),
 ("slot-record-size", "(!r->err && r->unit != 4)", "0", U, ["FAIL slots: a ring of 8-byte records is refused: got 0, want -1"], "a release ring with larger records overruns the local"),
 ("slot-count-kept", "\tif (done) *done = 0;\n", "", U, ["FAIL slots: the count is 0 after a refusal: got 9, want 0"], "a refused pop_slot leaves the caller's count"),
 # init
 ("init-pow2", "(cap & (cap - 1))", "0", U, init("capacity 6"), "capacity must be a power of two"),
 ("init-cap0", "if (!cap || ", "if (", U, init("capacity 0"), "capacity 0"),
 ("init-rec0", " || !unit) return", ") return", U, init("record size 0"), "record size 0"),
 ("init-side", "|| (side != DH_RING_PRODUCER && side != DH_RING_CONSUMER)", "", U, init("side 3"), "an unknown side"),
 ("init-null-head", "if (!head || ", "if (", U, init("NULL head"), "NULL head"),
 ("init-null-tail", "|| !tail ", "", U, init("NULL tail"), "NULL tail"),
 ("init-null-data", "|| !data ", "", U, init("NULL data"), "NULL data"),
 ("init-align", "(h | t) % sizeof(uint32_t) || ", "", U, init("head not aligned") + init("tail not aligned"), "alignment of the index words"),
 ("init-one-line", " || (h & line) == (t & line)", "", U, init("both words on one line"), "separate lines"),
 ("init-over-head", "\tif (!dh_ring_clear(h, d, bytes)) return DH_E_INVAL; // the data must stay off both index lines\n", "", U, init("data runs into the head line"), "data over head"),
 ("init-over-tail", "\tif (!dh_ring_clear(t, d, bytes)) return DH_E_INVAL;\n", "", U, init("data starts on the tail line"), "data over tail"),
 ("init-over-last-line", "return d >= l ? d - l >= DH_RING_LINE : l - d >= bytes;", "return l >= d + bytes || d >= l + DH_RING_LINE;", U, init("data and head on the last line of the address space"), "the overlap check wraps at the end of the address space"),
 ("init-address-wrap", "\tif (bytes > UINTPTR_MAX - d) return DH_E_INVAL;\n", "", U, init("data past the end of the address space"), "the data area wraps round the address space"),
 ("init-extra", "extra > cap / 2 - 4", "0", U, ["FAIL init bytes: extra one more than half the ring: got 0, want -1"], "header over half the ring"),
 ("init-extra-overflow", "if (cap / 2 < 4 || extra > cap / 2 - 4)", "if (4 + extra > cap / 2)", U, ["FAIL init bytes: extra 2^32 - 1: got 0, want -1"], "the sum wraps at 2^32"),
 ("init-tiny", "cap / 2 < 4 || ", "", U, ["FAIL init bytes: capacity 4 cannot hold a prefix: got *, want -1"], "a byte ring too small for a prefix"),
 ("init-extra-sticky", "return r->err = DH_E_INVAL;", "return DH_E_INVAL;", U, ["FAIL init bytes: and that ring refuses write: got *, want -1"], "a refused byte ring stays usable"),
 ("init-fail-usable", "\tr->err = DH_E_INVAL; // an object", "\tr->err = DH_OK; // an object", U, ["FAIL init: a ring whose init failed refuses push: got 10[0-9]*, want 0"], "an object whose init failed is usable"),
 # wrong side, flavour or pointer
 ("push-side", "if (r->side != DH_RING_PRODUCER || r->fixed || ", "if (r->fixed || ", U, ["FAIL misuse: push on the consumer side: got 0, want -1"], "push on the consumer side"),
 ("push-flavour", "if (r->side != DH_RING_PRODUCER || r->fixed || ", "if (r->side != DH_RING_PRODUCER || ", U, ["FAIL misuse: push on a byte ring: got 0, want -1"], "push on a byte ring"),
 ("pop-side", "if (r->side != DH_RING_CONSUMER || r->fixed || ", "if (r->fixed || ", U, ["FAIL misuse: pop on the producer side: got 0, want -1"], "pop on the producer side"),
 ("pop-flavour", "if (r->side != DH_RING_CONSUMER || r->fixed || ", "if (r->side != DH_RING_CONSUMER || ", U, ["FAIL misuse: pop on a byte ring: got 0, want -1"], "pop on a byte ring"),
 ("write-side", "if (r->side != DH_RING_PRODUCER || !r->fixed || ", "if (!r->fixed || ", U, ["FAIL misuse: write on the consumer side: got 0, want -1"], "write on the consumer side"),
 ("write-flavour", "if (r->side != DH_RING_PRODUCER || !r->fixed || ", "if (r->side != DH_RING_PRODUCER || ", U, ["FAIL misuse: write on a record ring: got *, want 0"], "write on a record ring"),
 ("peek-side", "if (r->side != DH_RING_CONSUMER || !r->fixed || ", "if (!r->fixed || ", U, ["FAIL misuse: peek on the producer side: got *, want -1"], "peek on the producer side"),
 ("peek-flavour", "if (r->side != DH_RING_CONSUMER || !r->fixed || ", "if (r->side != DH_RING_CONSUMER || ", U, ["FAIL misuse: peek on a record ring: got 0, want -1"], "peek on a record ring"),
 ("read-without-peek", "\tif (!r->cur) return DH_E_INVAL;\n", "", U, ["FAIL misuse: read without peek: got *, want -1"], "read without a checked record"),
]
EXPECTED = 84  # the number of probes above; a full run must match

def probe(p):
    name, anchor, repl, (kind, mode), want, _ = p; t0 = time.time(); w = ROOT / name; src = (SRC / "dh_ring.h").read_text()
    try:
        if src.count(anchor) != 1: raise Err(f"anchor occurs {src.count(anchor)} times")
        build(src.replace(anchor, repl), kind, w); fails = execute(kind, mode, w)
        miss = [x for x in want if not any(fnmatch.fnmatchcase(f, x) for f in fails)]
        how, msg = ("survived", "tests stayed green") if not fails else ("error", f"missing={miss} fails={fails[:4]}") if miss or not want else ("caught", next(f for f in fails if fnmatch.fnmatchcase(f, want[0])))
    except (Err, OSError) as e: how, msg = "error", str(e)
    shutil.rmtree(w, ignore_errors=True)
    return name, how, f"{kind}:{mode}  {msg}", time.time() - t0

def control(key):
    w = ROOT / f"control-{key[0]}-{key[1]}"; build((SRC / "dh_ring.h").read_text(), key[0], w); return key, execute(*key, w)

def main(argv):
    global ARCH, ROOT, SRC, TEST
    ap = argparse.ArgumentParser(); ap.add_argument("--list", action="store_true"); ap.add_argument("--only", action="append", default=[]); ap.add_argument("--jobs", type=int, default=1); ap.add_argument("--host", choices=("arm64", "x86_64"), default=ARCH)
    a = ap.parse_args(argv); ARCH = a.host; names = [p[0] for p in PROBES]
    unknown = [n for n in a.only if n not in names]
    if unknown or len(set(names)) != len(names): print(f"unknown or duplicate probes: {unknown}", file=sys.stderr); return 2
    sel = [p for p in PROBES if not a.only or p[0] in a.only]
    if a.list:
        for p in sel: print(f"{p[0]:26} {':'.join(p[3]):15} {p[5]}")
        print(f"{len(sel)} probes (host arch {ARCH})"); return 0
    sigs = (signal.SIGINT, signal.SIGTERM, signal.SIGHUP); signal.pthread_sigmask(signal.SIG_BLOCK, sigs)  # so ROOT is known once a signal arrives
    for s in sigs: signal.signal(s, on_signal)
    ROOT = Path(tempfile.mkdtemp(prefix="mutate_ring.")); signal.pthread_sigmask(signal.SIG_UNBLOCK, sigs)
    t0 = time.time(); res = []; red = {}
    try:
        SRC = ROOT / "src"; SRC.mkdir(); (ROOT / "test").mkdir(); TEST = ROOT / "test/ring_test.c"; shutil.copy2(D / "tests/ring_test.c", TEST); shutil.copy2(D / "tests/dh_hostile.h", TEST.parent); shutil.copy2(D / "tests/ring_barrier.sh", TEST.parent)  # not beside the headers: #include "" would find the unchanged one
        for h in ("dh_ring.h", "darlinghost.h", "dh_shared.h"): shutil.copy2(D / "include" / h, SRC)
        with cf.ThreadPoolExecutor(a.jobs) as ex:
            for key, fails in ex.map(control, sorted({p[3] for p in sel})):  # the unchanged header must be green first
                print(f"control {':'.join(key)}: {fails[:3] or 'green'}", flush=True)
                if fails: red[key] = fails
            res = [(p[0], "error", "its control is not green", 0) for p in sel if p[3] in red]
            for r in ex.map(probe, [p for p in sel if p[3] not in red]): print(f"{r[0]:26} {r[1].upper():9} {r[3]:6.1f}s  {r[2]}", flush=True); res.append(r)
    except (Err, OSError) as e: print(f"FAIL {e}"); return 1
    finally: shutil.rmtree(ROOT, ignore_errors=True)
    left = leftovers(); n = len(res); c = sum(r[1] == "caught" for r in res); s = sum(r[1] == "survived" for r in res)
    print(f"wall time {time.time() - t0:.0f}s, processes left: {left or 'none'}, scratch left: {ROOT if ROOT.exists() else 'none'}\nprobes run {n}, caught {c}, survived {s}, errors {n - c - s}")
    if not a.only and n != EXPECTED: print(f"FAIL probe count: ran {n}, expected {EXPECTED}"); return 1
    return 0 if c == n and not left else 1

if __name__ == "__main__": sys.exit(main(sys.argv[1:]))
