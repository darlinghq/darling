/* SPDX-License-Identifier: GPL-3.0-only */
/* Cases of vdec_ctl_test.m: what a guest is given (memory, doorbells), decode, refusals, limits and leaks. */
#ifndef VDEC_CTL_CASES_H
#define VDEC_CTL_CASES_H

/* The guest maps the entries: the ring read-write and shared with the provider, a slot read-only and no more, however it asks. */
static void check_maps(Sess *s)
{
	vdec_rings_cfg c = s->rings->cfg;
	uint64_t rt = s->b.ring_total_bytes, sb = s->b.slot_bytes;
	uint8_t *ring, *slot, *bad, v = 5;
	CHECK(!map_entry(s->p[VDEC_RP_RING], rt, VM_PROT_DEFAULT, VM_PROT_DEFAULT, &ring) && ring[0] == 0xA5,
	    @"the ring does not map read-write");
	ring[rt - 1] = 0x42;
	CHECK(c.ring_base[rt - 1] == 0x42, @"a guest write to the ring is not visible to the provider");
	unmap(ring, rt);
	for (uint32_t i = 0; i < s->b.slots; i++) {
		mach_port_t e = s->p[VDEC_RP_SLOT0 + i];
		c.slots_base[(i + 1) * sb - 17] = 0x30 + i;
		CHECK(!map_entry(e, sb, VM_PROT_READ, VM_PROT_READ, &slot) && slot[sb - 17] == 0x30 + i,
		    @"slot %u: not mapped, short, or another memory", i);
		CHECK(mach_vm_write(mach_task_self(), (mach_vm_address_t)(uintptr_t)slot, (vm_offset_t)&v, 1) &&
		    mach_vm_protect(mach_task_self(), (mach_vm_address_t)(uintptr_t)slot, sb, FALSE, VM_PROT_DEFAULT),
		    @"slot %u: writable", i);
		CHECK(map_entry(e, sb, VM_PROT_DEFAULT, VM_PROT_DEFAULT, &bad) && map_entry(e, sb, VM_PROT_READ, VM_PROT_DEFAULT, &bad),
		    @"slot %u: a mapping that is or may become writable was granted", i);
		unmap(slot, sb);
	}
}

/* The format and the flags reach the engine, and eight frames come back through the guest's own read-only view of the slots. */
static void t_decode(AVURLAsset *a, NSArray<ClipSample *> *smp, uint32_t fmt, uint32_t flags)
{
	Sess s = { 0 };
	dh_vdec_desc d = desc_of(a);
	d.out_format = fmt, d.flags = flags;
	CHECK(!sess_open(&s, &d), @"open");
	check_maps(&s);
	push_format(s.rings);
	CHECK(!call(&s, DH_MSG_VDEC_START, NULL), @"start");
	vdec_engine_cfg cfg = vdec_ctl_test_last_cfg();
	CHECK(cfg.low_latency == (int)flags && cfg.slots == 8 && cfg.slot_bytes == s.b.slot_bytes &&
	    cfg.fmt == (fmt == DH_VPIX_BGRA ? VDEC_OUT_BGRA : fmt == DH_VPIX_420F ? VDEC_OUT_420F : VDEC_OUT_420V), @"engine config");
	push_clip(s.rings, smp, 8);
	int frames = 0;
	for (vdec_desc f;; frames++) {
		CHECK(rings_consume(s.rings, &f), @"no descriptor");
		if (f.kind == VDEC_FRAME_BARRIER)
			break;
		uint8_t *g;
		CHECK(f.kind == VDEC_FRAME_FRAME && f.slot < 8 && f.w == d.w && f.h == d.h && f.pixel_format == fmt &&
		    f.n_planes == (fmt == DH_VPIX_BGRA ? 1u : 2u), @"descriptor: kind %u slot %u format %x", f.kind, f.slot,
		    f.pixel_format);
		CHECK(!map_entry(s.p[VDEC_RP_SLOT0 + f.slot], s.b.slot_bytes, VM_PROT_READ, VM_PROT_READ, &g), @"map");
		CHECK(!memcmp(g, s.rings->cfg.slots_base + (uint64_t)f.slot * s.b.slot_bytes, s.b.slot_bytes),
		    @"slot %u: the guest's view differs", f.slot);
		unsigned nz = 0;
		for (uint32_t x = 0; x < f.w; x++)
			nz += g[f.plane_offset[0] + x] != 0;
		CHECK(nz > f.w / 4, @"slot %u: the first row is empty", f.slot);
		unmap(g, s.b.slot_bytes);
	}
	CHECK(frames == 8, @"%d frames", frames);
	unsigned bad = stat_of("bad_release="); /* a release the guest got wrong is counted, and the count outlives the session */
	rings_release(s.rings, 99, 0);
	WAIT(stat_of("bad_release=") == bad + 1);
	sess_end(&s);
	CHECK(stat_of("bad_release=") == bad + 1, @"lost at close");
	CHECK(!stat_of("sessions=") && !stat_of("threads=") && !stat_of("vt_sessions=") && !g_reserved, @"left behind after close");
}

/* A request the provider refuses, or the core does (a NULL or dead right): the status, one full-size reply, nothing left. */
static void t_refuse(AVURLAsset *a)
{
	dh_vdec_desc g = desc_of(a);
#define MUT(f, v) ({ dh_vdec_desc x = g; x.f = (v); x; })
	const struct { const char *what; dh_vdec_desc d; int quirk; int32_t want; } bad[] = {
		{ "codec hvc1", MUT(codec, DH_VCODEC_HVC1), Q_NONE, DH_E_UNSUPPORTED },
		{ "out_format 0", MUT(out_format, 0), Q_NONE, DH_E_UNSUPPORTED },
		{ "unknown flag", MUT(flags, 2), Q_NONE, DH_E_INVAL },
		{ "w 0", MUT(w, 0), Q_NONE, DH_E_INVAL },
		{ "w 8193", MUT(w, 8193), Q_NONE, DH_E_INVAL },
		{ "ring not a power of two", MUT(ring_bytes, 0x10000 + VDEC_REGION_GRANULE), Q_NONE, DH_E_INVAL },
		{ "ring 32 KiB", MUT(ring_bytes, 0x8000), Q_NONE, DH_E_INVAL },
		{ "ring 256 MiB", MUT(ring_bytes, 0x10000000u), Q_NONE, DH_E_INVAL },
		{ "slots 1", MUT(slots, 1), Q_NONE, DH_E_INVAL },
		{ "slots 17", MUT(slots, 17), Q_NONE, DH_E_INVAL },
		{ "slot over 64 MiB", ({ dh_vdec_desc x = g; x.w = x.h = 8192; x.out_format = DH_VPIX_BGRA; x; }), Q_NONE, DH_E_LIMIT },
		{ "NULL right", g, Q_NULL_RIGHT, DH_E_INVAL },
		{ "dead right", g, Q_DEAD_RIGHT, DH_E_INVAL },
		{ "body too short", g, Q_SHORT_BODY, DH_E_INVAL },
	};
	for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
		Sess s = { .quirk = bad[i].quirk };
		int32_t st = sess_open(&s, &bad[i].d);
		CHECK(st == bad[i].want && !s.ch && !g_reserved && !atomic_load(&g_rings_live) && !stat_of("sessions="),
		    @"%s: status %d", bad[i].what, st);
		sess_end(&s);
	}
}

/* The same send right as both of the guest's doorbells: the channel holds two references to that name, and releases both at the
 * close (sess_end checks that none is left). */
/* A guest that supplies a send right to a kernel object as a doorbell: the first ring would end the provider. Refused at CREATE. */
static void t_kobject_bell(AVURLAsset *a)
{
	for (int q = Q_KOBJECT_MEMORY; q <= Q_KOBJECT_HOST; q++) {
		Sess s = { .quirk = q };
		dh_vdec_desc d = desc_of(a);
		CHECK(sess_open(&s, &d) == DH_E_INVAL, @"quirk %d: a kernel object as a doorbell was accepted", q);
		CHECK(!g_reserved, @"quirk %d: bytes stay reserved", q);
		sess_end(&s);
	}
}

static void t_same_port(AVURLAsset *a)
{
	dh_vdec_desc d = desc_of(a);
	Sess s = { .quirk = Q_SAME_PORT };
	CHECK(!sess_open(&s, &d), @"open");
	CHECK(refs(s.space, 1) == 2, @"references of the shared doorbell: %u", refs(s.space, 1)); /* one for each doorbell the channel holds */
	sess_end(&s);
}

/* A guest can change the cache mode of every memory entry it may write, under the provider's mapping. The ring memory is writable for
 * it and is accessed by the ring code only (aligned, see dh_shared.h). The slots are where the provider itself copies rows with memcpy, so
 * they must stay out of reach: read-only entries, and a memory object of their own, not a slice of the ring's. Then a mode change on the
 * ring entry must not reach the slots, and a mode change on a slot entry must be refused. Unaligned copies into the slots afterwards
 * end the test with SIGBUS if they were reachable. */
static void t_mode_change(AVURLAsset *a)
{
	static const int modes[] = { (MAP_MEM_IO << 24), (MAP_MEM_WCOMB << 24), (MAP_MEM_INNERWBACK << 24), (MAP_MEM_POSTED << 24),
	    (MAP_MEM_WTHRU << 24), (MAP_MEM_COPYBACK << 24) };
	dh_vdec_desc d = desc_of(a);
	Sess s = { 0 };
	CHECK(!sess_open(&s, &d), @"open");
	uint8_t *slots = s.rings->cfg.slots_base;
	uint32_t sb = s.rings->cfg.slot_bytes;
	for (unsigned m = 0; m < sizeof modes / sizeof *modes; m++) {
		memory_object_size_t n = 16384;
		mach_port_t e = MACH_PORT_NULL;
		CHECK(!mach_make_memory_entry_64(mach_task_self(), &n, 0, MAP_MEM_ONLY | modes[m] | VM_PROT_READ | VM_PROT_WRITE, &e,
		    s.p[VDEC_RP_RING]), @"the test cannot change the mode of the ring entry (mode %x)", modes[m]);
		for (uint32_t i = 0; i < d.slots ? i < d.slots : i < VDEC_SLOTS_DEFAULT; i++) {
			mach_port_t x = MACH_PORT_NULL;
			n = 16384;
			CHECK(mach_make_memory_entry_64(mach_task_self(), &n, 0, MAP_MEM_ONLY | modes[m] | VM_PROT_READ | VM_PROT_WRITE, &x,
			    s.p[VDEC_RP_SLOT0 + i]) != KERN_SUCCESS, @"a guest changed the mode %x of slot %u", modes[m], i);
			n = 16384; /* also when it asks with read protection only: the copy into the slots depends on this refusal */
			CHECK(mach_make_memory_entry_64(mach_task_self(), &n, 0, MAP_MEM_ONLY | modes[m] | VM_PROT_READ, &x,
			    s.p[VDEC_RP_SLOT0 + i]) != KERN_SUCCESS, @"a guest changed the mode %x of slot %u with read protection", modes[m], i);
		}
		/* what the engine does to a slot: an unaligned memcpy of a row */
		uint8_t row[61];
		memset(row, 0x5a, sizeof row);
		memcpy(slots + 1, row, sizeof row);
		memcpy(slots + (uint64_t)(s.rings->cfg.slots - 1) * sb + 3, row, sizeof row);
	}
	sess_end(&s);
}

/* A refused CREATE charges nothing; and the sizes the plan allows map whole (above 128 MiB a memory entry made over an allocation
 * comes back short). */
static void t_limits(AVURLAsset *a)
{
	dh_vdec_desc d = desc_of(a);
	Sess s = { 0 };
	g_cap = 0x80000;
	CHECK(sess_open(&s, &d) == DH_E_LIMIT && !g_reserved, @"connection cap");
	sess_end(&s);
	g_cap = UINT64_MAX;
	static const struct { uint32_t w, h, fmt, ring, slots; } big[] = {
		{ 3840, 2160, DH_VPIX_BGRA, 32u << 20, 8 },
		{ 1280, 720, DH_VPIX_420V, 128u << 20, 2 }, /* with its header the ring is above 128 MiB */
		{ 3840, 2160, DH_VPIX_420V, 0x10000, 16 },
	};
	for (size_t i = 0; i < sizeof big / sizeof big[0]; i++) {
		Sess b = { 0 };
		dh_vdec_desc bd = { DH_VCODEC_AVC1, big[i].w, big[i].h, big[i].fmt, 0, big[i].ring, big[i].slots };
		CHECK(!sess_open(&b, &bd) && b.b.ring_total_bytes > big[i].ring, @"case %zu: open", i);
		check_maps(&b);
		sess_end(&b);
	}
}

/* VDEC_MAX_PER_CONN sessions per connection and VDEC_MAX_TOTAL in all: one more is refused with nothing created, and a close frees a place. The live list is
 * doubly linked: the middle, its neighbour, the oldest and the newest go, and the count stays right. */
static void t_caps(AVURLAsset *a)
{
	enum { P = VDEC_MAX_PER_CONN, T = VDEC_MAX_TOTAL };
	static const int order[] = { P, P - 1, 0, T - 1, T / 2 - 1 };
	dh_vdec_desc d = desc_of(a);
	Sess v[T] = { 0 }, y = { 0 }, z = { 0 };
	for (int i = 0; i < T; i++) {
		g_conn = 1 + i / P;
		CHECK(!sess_open(&v[i], &d), @"connection %u, session %d", g_conn, i % P);
		if (i == P - 1) { /* connection 1 is full, the total far from it: one more is refused, and the next connection still opens one */
			Sess x = { 0 };
			g_conn = 1;
			CHECK(sess_open(&x, &d) == DH_E_LIMIT && stat_of("sessions=") == P, @"one session too many on a connection");
			sess_end(&x);
		}
	}
	g_conn = 1 + T / P;
	CHECK(sess_open(&y, &d) == DH_E_LIMIT && stat_of("sessions=") == T, @"one session too many in all");
	sess_end(&y);
	for (int k = 0; k < 5; k++) {
		sess_end(&v[order[k]]);
		CHECK(stat_of("sessions=") == (unsigned)(T - 1 - k), @"after %d closes", k + 1);
	}
	CHECK(!sess_open(&z, &d), @"a close must free a place");
	sess_end(&z);
	for (int i = 0; i < T; i++)
		if (i != order[0] && i != order[1] && i != order[2] && i != order[3] && i != order[4])
			sess_end(&v[i]);
	CHECK(!stat_of("sessions=") && !g_reserved, @"left over");
}

/* Every allocation step of open() fails in turn: DH_E_PROVIDER and nothing behind. When an open fails the test cannot see the
 * names it made, so the passes also watch what the process holds: a leak per pass grows with the passes, noise does not. */
static void t_leaks(AVURLAsset *a)
{
	dh_vdec_desc d = desc_of(a);
	unsigned names0 = 0;
	uint64_t vm0 = 0;
	d.ring_bytes = 1u << 20; /* a leaked mapping shows in the size */
	for (int pass = 0; pass < 13; pass++) { /* 12 counted passes: one leaked name in each exceeds the slack of 8 */
		if (pass == 1) { /* the first pass runs every path once; then its teardown threads must be gone */
			for (int i = 0, same = 0; i < 3000 && same < 25; i++, usleep(20000)) {
				unsigned n = n_names();
				same = n == names0 ? same + 1 : 0, names0 = n;
			}
			vm0 = vm_size();
		}
		int n, st = DH_E_PROVIDER;
		for (n = 1; n < 100 && st; n++) {
			Sess s = { 0 };
			g_fail_at = n;
			st = sess_open(&s, &d);
			g_fail_at = 0;
			CHECK(!st || (st == DH_E_PROVIDER && !g_reserved && !atomic_load(&g_rings_live)), @"step %d: status %d", n, st);
			sess_end(&s);
		}
		CHECK(n == 17, @"%d allocation steps, expected 15 (2 regions of 2 steps, 2 doorbells, rings, 8 slot entries)", n - 2);
		for (int i = 0; i < 20; i++) { /* the success path too */
			Sess s = { 0 };
			CHECK(!sess_open(&s, &d), @"open");
			sess_end(&s);
		}
	}
	/* Exiting teardown threads still hold names and stacks for a while: a leak does not shrink back, so wait for the bound. */
	CHECK(wait_for(^int { return n_names() <= names0 + 8 && vm_size() < vm0 + (8u << 20); }, WAIT_MS),
	    @"names %u -> %u, size +%lld", names0, n_names(), (long long)vm_size() - (long long)vm0);
}

/* The reply of CREATE cannot be delivered (the guest is gone): the core releases the unsent rights and closes the channel. */
static void t_undelivered(AVURLAsset *a)
{
	dh_vdec_desc d = desc_of(a);
	Sess s = { .quirk = Q_DEAD_REPLY };
	CHECK(sess_open(&s, &d) == DH_E_PROVIDER_GONE, @"open");
	sess_end(&s);
	CHECK(!g_reserved && !atomic_load(&g_rings_live), @"left behind");
}

/* The live session's 8 frames and the barrier after them, each with status 0. */
static void check_frames(Sess *s)
{
	int frames = 0;
	for (vdec_desc f;; frames++) {
		CHECK(rings_consume(s->rings, &f), @"no descriptor");
		if (f.kind == VDEC_FRAME_BARRIER)
			break;
		CHECK(f.kind == VDEC_FRAME_FRAME && !f.status, @"frame %d: kind %u status %d", frames, f.kind, f.status);
	}
	CHECK(frames == 8, @"%d frames", frames);
}

/* With every place taken, all but one close at once while the last decodes. Every close completes, and the
 * live session loses no frame. */
static void t_close_many(AVURLAsset *a, NSArray<ClipSample *> *smp)
{
	dh_vdec_desc d = desc_of(a);
	Sess v[VDEC_MAX_TOTAL] = { 0 };
	for (int i = 0; i < (int)VDEC_MAX_TOTAL; i++) {
		g_conn = 1 + i / VDEC_MAX_PER_CONN;
		open_fmt(&v[i], &d, 1);
	}
	g_conn = 1;
	push_clip(v[VDEC_MAX_TOTAL - 1].rings, smp, 8);
	for (int i = 0; i < (int)VDEC_MAX_TOTAL - 1; i++)
		core_close(&v[i]); /* each returns at once; the shutdowns overlap */
	check_frames(&v[VDEC_MAX_TOTAL - 1]);
	for (int i = 0; i < (int)VDEC_MAX_TOTAL; i++)
		sess_end(&v[i]); /* waits for every dh_chan_closed */
	CHECK(!stat_of("sessions=") && !stat_of("threads=") && !g_reserved, @"left behind");
}

/* A place is held until the teardown has ended, so a guest that loops CREATE, START, DESTROY (or connects, creates, starts and
 * disconnects, with a new conn_id each round) cannot pass the caps while its old sessions are still closing. A live session decodes
 * beside the loop. Phase A parks every engine at the start gate, so each close leaves a running teardown: the creates must be
 * refused at the cap. Phase B runs 1000 fast rounds and watches the engine threads. */
static void t_churn(AVURLAsset *a, NSArray<ClipSample *> *smp, int reconnect)
{
	enum { ROUNDS = 1000, HELD = 40 };
	dh_vdec_desc d = desc_of(a);
	Sess live = { 0 }, *v = calloc(ROUNDS, sizeof *v);
	int n = 0, refused = 0;
	unsigned most = 0;
	g_conn = 900;
	open_fmt(&live, &d, 1);
	push_clip(live.rings, smp, 8);
	vdec_engine_test_hold_start();
	for (; n < HELD; n++) {
		g_conn = reconnect ? 1000 + n : 1000;
		int32_t st = sess_open(&v[n], &d);
		if (st) {
			CHECK(st == DH_E_LIMIT, @"round %d: status %d", n, st);
			sess_end(&v[n]);
			break;
		}
		push_format(v[n].rings);
		core_control(&v[n], DH_MSG_VDEC_START, once_of(v[n].rr));
		WAIT(vdec_engine_test_start_parked() == (unsigned)n + 1);
		core_close(&v[n]);
		CHECK(reply_status(&v[n], DH_MSG_VDEC_START, NULL) == DH_E_DISCONNECTED, @"round %d", n);
		most = MAX(most, stat_of("threads="));
	}
	CHECK(n == (int)(reconnect ? VDEC_MAX_TOTAL - 1 : VDEC_MAX_PER_CONN) && most <= 2 * VDEC_MAX_TOTAL, @"refused at %d (expected the cap), %u threads", n, most);
	vdec_engine_test_release_start();
	for (int i = 0; i < n; i++)
		sess_end(&v[i]);
	CHECK(stat_of("sessions=") == 1, @"%u places held with only the live session open", stat_of("sessions="));
	for (int r = 0; r < ROUNDS; r++) {
		g_conn = reconnect ? 5000 + r : 1000;
		v[r] = (Sess){ 0 };
		int32_t st = sess_open(&v[r], &d);
		if (st) {
			CHECK(st == DH_E_LIMIT, @"round %d: status %d", r, st);
			sess_end(&v[r]), refused++;
			continue;
		}
		push_format(v[r].rings);
		CHECK(!call(&v[r], DH_MSG_VDEC_START, NULL), @"round %d: start", r);
		core_close(&v[r]);
		most = MAX(most, stat_of("threads="));
	}
	CHECK(most <= 2 * VDEC_MAX_TOTAL, @"%u engine threads", most);
	check_frames(&live);
	for (int r = 0; r < ROUNDS; r++)
		if (v[r].ch)
			sess_end(&v[r]);
	sess_end(&live);
	CHECK(!stat_of("sessions=") && !stat_of("threads=") && !g_reserved, @"left behind (%d refused)", refused);
	free(v);
}

/* dh_take_reply() gives MACH_PORT_NULL when the guest's reply right was dead on arrival: START is then refused with DH_E_INVAL, the
 * session is not marked as started, and a later START with a live right goes through. */
static void t_start_dead_reply(AVURLAsset *a)
{
	dh_vdec_desc d = desc_of(a);
	Sess s = { 0 };
	open_fmt(&s, &d, 0);
	atomic_store(&g_reply_dead, 1);
	CHECK(core_control(&s, DH_MSG_VDEC_START, once_of(s.rr)) == DH_E_INVAL, @"START with a dead reply right was not refused");
	CHECK(reply_status(&s, DH_MSG_VDEC_START, NULL) == DH_E_INVAL, @"the core's answer to a dead reply right");
	atomic_store(&g_reply_dead, 0);
	CHECK(!core_control(&s, DH_MSG_VDEC_START, once_of(s.rr)) && reply_status(&s, DH_MSG_VDEC_START, NULL) == 0,
	    @"START after a dead one did not start");
	sess_end(&s);
}

#if __has_feature(thread_sanitizer)
/* START against close, in the order the scheduler picks (a short spin shifts it): the answer swap must be race-free. Only
 * TSan can see a race, so only that build runs it. */
static void t_start_close_race(AVURLAsset *a)
{
	dh_vdec_desc d = desc_of(a);
	int by_close = 0;
	for (int i = 0; i < 100; i++) {
		Sess s = { 0 };
		open_fmt(&s, &d, 0);
		core_control(&s, DH_MSG_VDEC_START, once_of(s.rr));
		for (volatile int k = 0; k < i * 50; k++)
			;
		core_close(&s);
		int32_t st = reply_status(&s, DH_MSG_VDEC_START, NULL);
		CHECK(st == 0 || st == DH_E_DISCONNECTED, @"round %d: status %d", i, st);
		by_close += st != 0;
		sess_end(&s);
		CHECK(atomic_load(&g_late) == 1, @"round %d: %d answers", i, atomic_load(&g_late));
	}
	printf("start race: %d rounds answered by the engine, %d by close\n", 100 - by_close, by_close);
}
#endif

#endif
