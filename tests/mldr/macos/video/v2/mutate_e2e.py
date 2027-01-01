#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Planted bugs that only the end-to-end path (e2e.sh: the real rings, engine and VideoToolbox behind the real channel core, with a guest that
# copies every frame) can see. Each is built into a scratch copy of provider/vdec and must make e2e.sh fail with the text that names the
# reason. Usage: mutate_e2e.py ARCH CLIPDIR VREF [substring of a name]. Exit 0 if every mutant was killed for its reason.
import os, re, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "../../../../../src/desktop-integration/darlinghost/provider/vdec")
ARCH, CLIPS, VREF = sys.argv[1:4]
ONLY = sys.argv[4] if len(sys.argv) > 4 else ""

# name, file, expected text (a regex) in the failure, (old, new)
M = [
    ("descriptor published before the frame copy has ended", "vdec_deliver.m", r"frame \d+ \(token \d+\).*want",
     ("		for (size_t y = 0; y < rows; y++)\n#if __has_feature(thread_sanitizer)",
      "		d->plane_offset[p] = (uint32_t)off; d->plane_bpr[p] = (uint32_t)bpr; d->plane_height[p] = (uint32_t)rows;\n"
      "		d->slot = (uint32_t)((slot - e->io.slot_base(e->io.ctx, 0)) / e->cfg.slot_bytes); d->gen = e->gen[d->slot] + 1;\n"
      "		if (p == d->n_planes - 1 && e->io.publish(e->io.ctx, d)) usleep(30000);\n"
      "		for (size_t y = 0; y < rows; y++)\n#if __has_feature(thread_sanitizer)")),
    ("a kernel object is taken as a doorbell", "vdec_ctl.m", r"as doorbell \d: status 0",
     ("	if (!BELL_OK(q->ports[0]) || !BELL_OK(q->ports[1]))\n		return DH_E_INVAL;\n", "")),
    ("a plain memcpy on the ring memory", "vdec_rings.c", r"Bus error",
     ("	dh_bell_ring(r->cfg.space_tx); /* after EVERY release */\n",
      "	{ uint64_t t_; static volatile uint64_t sink_ __attribute__((used)); memcpy(&t_, r->bs.data + ((r->bs.own + 1) & (r->bs.cap - 1)), 8); sink_ = t_; (void)sink_; }\n"
      "	dh_bell_ring(r->cfg.space_tx); /* after EVERY release */\n")),
    # The three rows below depend on the cache mode alone, and on x86_64 an unaligned access does not fault, so they run on arm64 only
    # (mutate_e2e.py x86_64 skips them); the kernel object row runs on both.
    ("a plain memcpy that writes to unused ring space", "vdec_rings.c", r"Bus error",
     ("	dh_bell_ring(r->cfg.desc_tx); /* after EVERY publish */\n",
      "	{ uint64_t z_ = 0; memcpy(r->desc.data + ((r->desc.own & (r->desc.cap - 1)) * LINE) + 1, &z_, 8); }\n"
      "	dh_bell_ring(r->cfg.desc_tx); /* after EVERY publish */\n")),
    ("an atomic add on the ring memory", "vdec_rings.c", r"Bus error|Illegal instruction",
     ("	dh_bell_ring(r->cfg.space_tx); /* after EVERY release */\n",
      "	__atomic_fetch_add((uint32_t *)(r->bs.data + 64), 0, __ATOMIC_RELAXED);\n"
      "	dh_bell_ring(r->cfg.space_tx); /* after EVERY release */\n")),
    ("an unknown flag ends the stream", "vdec_rings.c", r"a dropped descriptor that is not one of the junk records",
     ("	if (len > r->buf_bytes || dh_ring_read(", "	if ((h.flags & ~0x1fu) || len > r->buf_bytes || dh_ring_read(")),
    ("a release that returns the wrong slot", "vdec_rings.c", r"handed out again while this guest still holds it",
     ("	*slot = rec[0];", "	*slot = (rec[0] + 1) % r->cfg.slots;")),
    ("a held slot is handed out when none is free", "vdec_deliver.m", r"frame token \d+ came although every slot was held",
     ("		if (atomic_load(&e->stop))\n			return 0;\n#ifdef DH_TEST_HOOKS\n		if (vdec_engine_test_slot_wait)", "		*slot = 0;\n		return 1;\n#ifdef DH_TEST_HOOKS\n		if (vdec_engine_test_slot_wait)")),
    ("a dropped descriptor waits for a slot", "vdec_deliver.m", r"[01] of 2 junk records answered while every slot was held",
     ("	int framed = n->pb != NULL;\n", "	int framed = n->pb != NULL;\n	if (n->kind == VDEC_FRAME_DROPPED && !take_slot(e, &slot))\n		return;\n")),
    ("no space doorbell", "vdec_rings.c", r"no space doorbell in 30 s", ("	dh_bell_ring(r->cfg.space_tx); /* after EVERY release */\n", "\n")),
]

ARM_ONLY = ("plain memcpy", "an atomic add")
bad = 0
T = tempfile.mkdtemp(prefix="mutate_e2e.")
try:
    for name, f, why, (old, new) in M:
        if ONLY not in name or (ARCH != "arm64" and any(a in name for a in ARM_ONLY)):
            continue
        d = os.path.join(T, "src")
        shutil.rmtree(d, ignore_errors=True)
        shutil.copytree(SRC, d)
        text = open(os.path.join(d, f)).read()
        if old not in text:
            print("%s: DID NOT APPLY" % name)
            bad += 1
            continue
        open(os.path.join(d, f), "w").write(text.replace(old, new, 1))
        try:
            r = subprocess.run([os.path.join(HERE, "e2e.sh"), ARCH, CLIPS, VREF], capture_output=True, text=True, timeout=600,
                               env=dict(os.environ, VDEC_SRC=d, TMPDIR=T))
            out, rc = r.stderr.strip(), r.returncode
        except subprocess.TimeoutExpired:
            out, rc = "timeout", 1
        ok = rc != 0 and re.search(why, out) is not None
        print("%s: %s: %s" % (name, "killed" if ok else "NOT KILLED FOR THE EXPECTED REASON", out.splitlines()[0][-200:] if out else "passed"))
        bad += not ok
finally:
    shutil.rmtree(T, ignore_errors=True)
sys.exit(1 if bad else 0)
