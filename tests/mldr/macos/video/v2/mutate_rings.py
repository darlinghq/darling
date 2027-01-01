#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Planted bugs in vdec_rings.c: each is built into a scratch copy and must be killed by vdec_rings_test, by the case that is meant to see
# it (the case's name is the test's argument, and the failure text says why). Usage: mutate_rings.py [ARCH] [substring of a name].
# Exit 0 if every mutant was killed by the case meant for it; a mutant that applies to nothing is a failure too.
import os, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
DH = os.path.join(HERE, "../../../../../src/desktop-integration/darlinghost")
SRC = os.path.join(DH, "provider/vdec")
ARCH = sys.argv[1] if len(sys.argv) > 1 else subprocess.run(["uname", "-m"], capture_output=True, text=True).stdout.strip()
ONLY = sys.argv[2] if len(sys.argv) > 2 else ""

# name, case to run, expected text in the failure, (old, new)
M = [
    ("an unknown flag poisons the ring", "flags", "came back as flags",
     ("	if (len > r->buf_bytes || dh_ring_read(", "	if ((h.flags & ~0x1fu) || len > r->buf_bytes || dh_ring_read(")),
    ("a slot past the table has memory", "slot", "has memory",
     ("return slot < r->cfg.slots ? r->cfg.slots_base + (uint64_t)slot * r->cfg.slot_bytes : NULL;",
      "return r->cfg.slots_base + (uint64_t)slot * r->cfg.slot_bytes;")),
    ("the bell thread is not counted", "teardown", "not counted", ("	atomic_fetch_add(&g_bell_threads, 1);\n	if (pthread_create", "	if (pthread_create")),
    ("read the length again", "peek", "pop",
     ("	/* extra and len are private copies from this peek; nothing below reads them from the ring again */\n",
      "	memcpy(&len, r->bs.data + (r->bs.own & (r->bs.cap - 1)), 4);\n")),
    ("no bell after a pop", "roundtrip", "no space doorbell", ("	dh_bell_ring(r->cfg.space_tx); /* after EVERY release */\n", "\n")),
    ("no bell after a publish", "desc", "no descriptor doorbell", ("	dh_bell_ring(r->cfg.desc_tx); /* after EVERY publish */\n", "\n")),
    ("space bell only when the ring is over half full", "wake", "wait slices ran out",
     ("	dh_bell_ring(r->cfg.space_tx); /* after EVERY release */\n",
      "	{ uint32_t n_ = 0; dh_ring_avail(&r->bs, &n_); if (n_ > r->bs.cap / 2) dh_bell_ring(r->cfg.space_tx); }\n")),
    ("every 16th space bell is lost", "lockstep", "rounds ended by the slice",
     ("	dh_bell_ring(r->cfg.space_tx); /* after EVERY release */\n",
      "	{ static unsigned c_; if (++c_ % 16) dh_bell_ring(r->cfg.space_tx); }\n")),
    ("every 128th space bell is lost", "lockstep", "rounds ended by the slice",
     ("	dh_bell_ring(r->cfg.space_tx); /* after EVERY release */\n",
      "	{ static unsigned c_; if (++c_ % 128) dh_bell_ring(r->cfg.space_tx); }\n")),
    ("wake sends no message", "teardown", "the wake-up came by the slice",
     ("	dh_pbell_wake(&r->cfg.bitstream);\n	dh_pbell_wake(&r->cfg.release);\n", "\n")),
    ("unbind does not wake the bell thread", "teardown", "to unbind",
     ("	atomic_store_explicit(&r->bell_stop, 1, memory_order_release);\n	dh_pbell_wake(&r->cfg.release);\n",
      "	atomic_store_explicit(&r->bell_stop, 1, memory_order_release);\n")),
    ("wait not cut to the slice", "slices", "slices", ("left_ms > SLICE_MS ? SLICE_MS : (uint32_t)left_ms", "(uint32_t)left_ms")),
    ("credits are the free space, not the difference", "desc", "", ("uint32_t n = tail - r->prev_tail;", "uint32_t n = room; (void)tail;")),
    ("stop not looked at after a wait", "teardown", "came by the slice",
     ("if (atomic_load_explicit(&r->stop, memory_order_acquire) || timeout_ms <= 0)", "if (timeout_ms <= 0)")),
]

bad = 0
T = tempfile.mkdtemp(prefix="mutate_rings.")
try:
    for name, case, why, (old, new) in M:
        if ONLY not in name:
            continue
        d = os.path.join(T, "src")
        shutil.rmtree(d, ignore_errors=True)
        shutil.copytree(SRC, d)
        text = open(d + "/vdec_rings.c").read()
        if old not in text:
            print("%s: DID NOT APPLY" % name)
            bad += 1
            continue
        open(d + "/vdec_rings.c", "w").write(text.replace(old, new, 1))
        exe = os.path.join(T, "x")
        cc = ["clang", "-arch", ARCH, "-O1", "-g", "-w", "-DDH_TEST_HOOKS", "-I" + DH + "/include", "-I" + DH + "/provider", "-I" + d,
              HERE + "/vdec_rings_test.c", d + "/vdec_rings.c", "-framework", "CoreMedia", "-framework", "CoreFoundation", "-o", exe]
        b = subprocess.run(cc, capture_output=True, text=True)
        if b.returncode:
            print("%s: BUILD FAILED %s" % (name, b.stderr[:200]))
            bad += 1
            continue
        try:
            r = subprocess.run([exe, case], capture_output=True, text=True, timeout=200)
            out, rc = r.stderr.strip(), r.returncode
        except subprocess.TimeoutExpired:
            out, rc = "timeout", 1
        ok = rc != 0 and why in out
        print("%s: %s (case %s): %s" % (name, "killed" if ok else "NOT KILLED FOR THE EXPECTED REASON", case, out.splitlines()[-1][-150:] if out else "passed"))
        bad += not ok
finally:
    shutil.rmtree(T, ignore_errors=True)
sys.exit(1 if bad else 0)
