/* SPDX-License-Identifier: GPL-3.0-only */
/* The guest of the end-to-end test: a small client over the helpers a guest library uses (dh_ring.h, dh_bell.h, dh_client_region) that
 * talks to vdec_ctl.m, vdec_rings.c, the engine and VideoToolbox, either behind the real channel core in this process (vdec_core_test.m
 * built with -DVDEC_E2E) or in the shipped dh-provider (vdec_shipped_test.m). The includer defines CHECK, g_argc, g_argv, e2e_load (a
 * clip's samples, avcC and size), e2e_create, e2e_start and e2e_destroy, and e2e_closed, which waits for the channel to be gone.
 * Usage: 420v|BGRA CLIP REF [CLIP REF]...   REF: the lines of `vref reader` without the token. Clips are sent back to
 * back, with a FORMAT record between them. Every frame is copied out of the read-only slot, the slot released, and the copy's hash
 * compared with the reference by pts. Small ring, few slots: the ring fills, wraps and the slots run out, and the test counts each. */
#import <AVFoundation/AVFoundation.h>
#include "dh_bell.h"
#include "dh_client_region.h"
#include "dh_ring.h"

enum { E2E_SLOTS = 3, E2E_RING = 64 << 10, E2E_STALL_US = 30 * 1000000u }; /* nothing for 30 s is a lost wake-up or a stall */

enum { E2E_JUNK_FLAG = 0x100, E2E_JUNK_TOKEN = 900001, E2E_JUNK_FORMAT_TOKEN = 900002 };

static struct {
	dh_ring bs, desc, rel;
	mach_port_t bs_tx, rel_tx, space, junk_right;
	NSArray<NSArray<ClipSample *> *> *smp;
	NSArray<NSData *> *avcc;
	atomic_int done;
	atomic_uint flood, ring_full;
	atomic_int all_held; /* the guest holds every slot for the first time, and keeps them until the junk's answers are there */
} g;

static void e2e_submit(uint32_t flags, uint64_t token, CMTime pts, CMTime dts, const void *p, uint32_t len)
{
	dh_vdec_record h = { .len = len, .flags = flags };
	if (CMTIME_IS_NUMERIC(pts) && CMTIME_IS_NUMERIC(dts) && pts.timescale > 0) {
		dh_set_u64(&h.pts_lo, &h.pts_hi, (uint64_t)pts.value);
		dh_set_u64(&h.dts_lo, &h.dts_hi, (uint64_t)CMTimeConvertScale(dts, pts.timescale, kCMTimeRoundingMethod_Default).value);
		h.timescale = (uint32_t)pts.timescale;
	}
	dh_set_u64(&h.token_lo, &h.token_hi, token);
	for (uint32_t done = 0;;) {
		CHECK(!dh_ring_write(&g.bs, &h.flags, p, len, &done), @"write of a %u byte record", len);
		if (done)
			break;
		atomic_fetch_add(&g.ring_full, 1); /* no room: wait for the provider's space doorbell, and for nothing else */
		CHECK(dh_bell_wait(g.space, E2E_STALL_US) == DH_OK, @"no space doorbell in 30 s");
	}
	dh_bell_ring(g.bs_tx);
}

static void *e2e_writer(void *arg)
{
	(void)arg;
	for (NSUInteger k = 0; k < g.smp.count; k++) {
		if (k)
			e2e_submit(DH_VREC_FORMAT, 0, kCMTimeInvalid, kCMTimeInvalid, g.avcc[k].bytes, (uint32_t)g.avcc[k].length);
		for (NSUInteger i = 0; i < g.smp[k].count; i++) {
			ClipSample *s = g.smp[k][i];
			e2e_submit(s.sync ? DH_VREC_KEYFRAME : 0, k * 1000 + i, s.pts, s.dts, s.data.bytes, (uint32_t)s.data.length);
			if (!k && i == E2E_SLOTS - 1) { /* records with sound framing and flags that do not go together: each is dropped, the decode goes on */
				/* sent while the guest holds every slot: a dropped descriptor needs none, so it comes all the same */
				for (uint32_t ms = 0; !atomic_load(&g.all_held); ms++) {
					CHECK(ms < E2E_STALL_US / 1000, @"the guest never held every slot");
					usleep(1000);
				}
				e2e_submit(E2E_JUNK_FLAG, E2E_JUNK_TOKEN, kCMTimeInvalid, kCMTimeInvalid, "junk", 4);
				e2e_submit(DH_VREC_FORMAT | DH_VREC_KEYFRAME, E2E_JUNK_FORMAT_TOKEN, kCMTimeInvalid, kCMTimeInvalid, g.avcc[0].bytes, (uint32_t)g.avcc[0].length);
			}
		}
	}
	e2e_submit(DH_VREC_BARRIER, 100000, kCMTimeInvalid, kCMTimeInvalid, NULL, 0);
	return NULL;
}

/* A message that is no doorbell: a right, and a body far too large for the provider's receive buffer. */
static void e2e_junk(mach_port_t to)
{
	struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t d; char pad[1000]; } m;
	memset(&m, 0, sizeof m);
	m.h.msgh_bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
	m.h.msgh_size = sizeof m, m.h.msgh_remote_port = to, m.h.msgh_id = 77;
	m.b.msgh_descriptor_count = 1;
	m.d = (mach_msg_port_descriptor_t){ g.junk_right, 0, 0, MACH_MSG_TYPE_COPY_SEND, MACH_MSG_PORT_DESCRIPTOR };
	if (mach_msg(&m.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof m, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL))
		mach_msg_destroy(&m.h); /* the queue holds one: the rest come back */
}

static void *e2e_flood(void *arg) /* release doorbells, and junk on both of the provider's bells, as fast as they can be sent, for the whole decode */
{
	(void)arg;
	while (!atomic_load(&g.done)) {
		for (int i = 0; i < 16; i++)
			dh_bell_ring(g.rel_tx), atomic_fetch_add(&g.flood, 1);
		e2e_junk(g.rel_tx), e2e_junk(g.bs_tx);
		sched_yield();
	}
	return NULL;
}

static uint64_t e2e_gcd(uint64_t a, uint64_t b)
{
	while (b) {
		uint64_t t = a % b;
		a = b, b = t;
	}
	return a ? a : 1;
}

/* One line as `vref reader` prints it, without the token; *key is its pts. Only the bytes of each row are hashed, never the padding. */
static NSString *e2e_line(const dh_vdec_frame *f, const uint8_t *b, uint32_t slot_bytes, NSString **key)
{
	uint64_t h = 0xcbf29ce484222325ULL, v = dh_u64(f->pts_lo, f->pts_hi), d = e2e_gcd(v, f->timescale);
	CHECK(f->n_planes == 1 || f->n_planes == 2, @"%u planes", f->n_planes);
	for (uint32_t p = 0; p < f->n_planes; p++) {
		size_t row = f->n_planes == 1 ? f->w * 4 : p ? ((f->w + 1) / 2) * 2 : f->w;
		CHECK(row <= f->plane_bytes_per_row[p] && (uint64_t)f->plane_offset[p] + (uint64_t)f->plane_bytes_per_row[p] * f->plane_height[p] <= slot_bytes,
		    @"plane %u lies outside the slot", p);
		for (uint32_t y = 0; y < f->plane_height[p]; y++)
			for (size_t x = 0; x < row; x++)
				h = (h ^ b[f->plane_offset[p] + (size_t)y * f->plane_bytes_per_row[p] + x]) * 0x100000001b3ULL;
	}
	uint32_t be = CFSwapInt32HostToBig(f->pixel_format);
	*key = [NSString stringWithFormat:@"%llu/%u", (unsigned long long)(v / d), (unsigned)(f->timescale / d)];
	return [NSString stringWithFormat:@"%@ %u %u %.4s %u-%u-%u %016llx", *key, f->w, f->h, (const char *)&be, f->cicp_primaries,
	    f->cicp_transfer, f->cicp_matrix, (unsigned long long)h];
}

static void e2e_release(uint32_t slot, uint32_t gen)
{
	uint32_t v[2] = { slot, gen }, done = 0;
	CHECK(!dh_ring_push(&g.rel, v, 1, &done) && done == 1, @"release ring");
	dh_bell_ring(g.rel_tx);
}

static mach_port_t e2e_port(void) /* a receive right, and a send right to it under the same name */
{
	mach_port_t p;
	CHECK(!mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &p) &&
	    !mach_port_insert_right(mach_task_self(), p, p, MACH_MSG_TYPE_MAKE_SEND), @"port");
	return p;
}

/* The includer may act as a hostile guest: after CREATE with the reply (before START), after START, and at the end. */
#ifndef E2E_AFTER_CREATE
#define E2E_AFTER_CREATE(r) ((void)0)
#define E2E_AFTER_START(r) ((void)0)
#define E2E_AT_END() ((void)0)
#endif

static void e2e_run(void)
{
	int bgra = !strcmp(g_argv[1], "BGRA");
	NSMutableArray *smp = [NSMutableArray array], *avcc = [NSMutableArray array], *want = [NSMutableArray array];
	uint32_t w = 0, h = 0, total = 0;
	for (int i = 2; i + 1 < g_argc; i += 2) {
		NSArray *cs;
		NSData *ac;
		uint32_t cw, ch;
		e2e_load(g_argv[i], &cs, &ac, &cw, &ch);
		w = MAX(w, cw), h = MAX(h, ch);
		[smp addObject:cs], [avcc addObject:ac];
		NSMutableDictionary *m = [NSMutableDictionary dictionary]; /* pts -> the reference line */
		NSString *txt = [NSString stringWithContentsOfFile:@(g_argv[i + 1]) encoding:NSUTF8StringEncoding error:NULL];
		for (NSString *l in [txt componentsSeparatedByString:@"\n"])
			if (l.length)
				m[[l componentsSeparatedByString:@" "][0]] = l;
		CHECK(m.count == [smp.lastObject count], @"reference %s has %lu frames", g_argv[i + 1], (unsigned long)m.count);
		[want addObject:m];
		total += (uint32_t)m.count;
	}
	CHECK(smp.count, @"usage: 420v|BGRA CLIP REF...");
	g.smp = smp, g.avcc = avcc;

	dh_vdec_desc d = { DH_VCODEC_AVC1, w, h, bgra ? DH_VPIX_BGRA : DH_VPIX_420V, 0, E2E_RING, E2E_SLOTS };
	mach_port_t sp = e2e_port(), ds = e2e_port();
	g.space = sp;
	dh_msg_vdec_create_reply r;
	CHECK(e2e_create(&d, sp, ds, &r) == DH_OK && r.body.slots == E2E_SLOTS && r.body.ring_bytes == E2E_RING, @"CREATE: %d", r.body.status);
	uint32_t slot_bytes = r.body.slot_bytes, ring_total = r.body.ring_total_bytes, handle = r.body.handle;
	g.bs_tx = r.ports[VDEC_RP_BITSTREAM].name, g.rel_tx = r.ports[VDEC_RP_RELEASE].name;

	/* the ring read-write and the slots read-only, through the client's region helper */
	uint64_t ring, slot[E2E_SLOTS];
	CHECK(!dh_cregion_map(r.ports[VDEC_RP_RING].name, ring_total, DH_MAP_READ | DH_MAP_WRITE, &ring), @"map the ring");
	for (uint32_t i = 0; i < E2E_SLOTS; i++)
		CHECK(!dh_cregion_map(r.ports[VDEC_RP_SLOT0 + i].name, slot_bytes, DH_MAP_READ, &slot[i]), @"map slot %u", i);
	vdec_ring_layout l;
	uint8_t *m = (uint8_t *)(uintptr_t)ring;
	CHECK(!vdec_rings_layout(E2E_RING, E2E_SLOTS, &l) &&
	    !dh_ring_init_bytes(&g.bs, DH_RING_PRODUCER, (uint32_t *)(m + l.bs_head), (uint32_t *)(m + l.bs_tail), m + l.bs_off, E2E_RING, 40) &&
	    !dh_ring_init(&g.desc, DH_RING_CONSUMER, (uint32_t *)(m + l.desc_head), (uint32_t *)(m + l.desc_tail), m + l.desc_off, l.desc_cap, 128) &&
	    !dh_ring_init(&g.rel, DH_RING_PRODUCER, (uint32_t *)(m + l.rel_head), (uint32_t *)(m + l.rel_tail), m + l.rel_off, l.rel_cap, 8), @"rings");

	E2E_AFTER_CREATE(&r);
	e2e_submit(DH_VREC_FORMAT, 0, kCMTimeInvalid, kCMTimeInvalid, [avcc[0] bytes], (uint32_t)[avcc[0] length]); /* record 0, then START */
	int32_t host = 0, st = e2e_start(handle, &host);
	CHECK(st == DH_OK, @"START: status %d host %d", st, host);
	E2E_AFTER_START(&r);

	g.junk_right = e2e_port();
	mach_port_urefs_t junk0 = 0, junk1 = 0;
	mach_port_get_refs(mach_task_self(), g.junk_right, MACH_PORT_RIGHT_SEND, &junk0);
	pthread_t wt, ft;
	pthread_create(&wt, NULL, e2e_writer, NULL);
	pthread_create(&ft, NULL, e2e_flood, NULL);
	uint8_t *copy = malloc(slot_bytes);
	uint32_t gen[E2E_SLOTS] = { 0 }, held[E2E_SLOTS][2], n_held = 0, frames = 0, stalls = 0, dropped = 0;
	uint8_t early[8][128]; /* what came while every slot was held, looked at next */
	uint32_t n_early = 0, at_early = 0;
	for (int barrier = 0; !barrier;) {
		uint8_t rec[128];
		uint32_t done = 0;
		if (at_early < n_early)
			memcpy(rec, early[at_early++], sizeof rec), done = 1;
		else
			CHECK(!dh_ring_pop(&g.desc, rec, 1, &done), @"descriptor ring");
		if (!done) {
			CHECK(dh_bell_wait(ds, E2E_STALL_US) == DH_OK, @"no descriptor doorbell in 30 s: %u frames of %u, %u held", frames, total, n_held);
			continue;
		}
		dh_bell_ring(g.rel_tx); /* after every pop */
		dh_vdec_frame f;
		memcpy(&f, rec, sizeof f);
		if (f.kind == DH_VFRAME_BARRIER) {
			barrier = 1;
			break;
		}
		if (f.kind == DH_VFRAME_DROPPED) {
			uint64_t t = dh_u64(f.token_lo, f.token_hi);
			CHECK((t == E2E_JUNK_TOKEN || t == E2E_JUNK_FORMAT_TOKEN) && f.status == DH_E_INVAL && !(f.flags & DH_VFF_TERMINAL),
			    @"a dropped descriptor that is not one of the junk records: token %llu status %d flags %x", (unsigned long long)t, f.status, f.flags);
			dropped++;
			continue;
		}
		CHECK(f.kind == DH_VFRAME_FRAME && !f.status && !f.host_status && f.slot < E2E_SLOTS, @"descriptor kind %u slot %u status %d", f.kind, f.slot,
		    f.status);
		uint64_t tok = dh_u64(f.token_lo, f.token_hi);
		CHECK(tok / 1000 < smp.count, @"stray token %llu", (unsigned long long)tok);
		for (uint32_t i = 0; i < n_held; i++)
			CHECK(held[i][0] != f.slot, @"slot %u was handed out again while this guest still holds it", f.slot);
		memcpy(copy, (void *)(uintptr_t)slot[f.slot], slot_bytes);
		held[n_held][0] = f.slot, held[n_held++][1] = ++gen[f.slot]; /* the provider's count of hand-outs, counted here too */
		NSString *key, *line = e2e_line(&f, copy, slot_bytes, &key);
		CHECK([want[tok / 1000][key] isEqual:line], @"frame %u (token %llu): %@, want %@", frames, (unsigned long long)tok, line, want[tok / 1000][key]);
		frames++;
		/* Give back the oldest slot, but only when all are held: the provider then has none for its next frame. Now and then the
		 * guest waits before it does, and no frame may come meanwhile. Descriptors without a slot (dropped, barrier) may: the first
		 * time the junk is sent now, and both its answers must come, before the writer gives up waiting for space. */
		if (n_held == E2E_SLOTS) {
			if (stalls % 8 == 0) {
				atomic_store(&g.all_held, 1);
				n_early = at_early = 0;
				uint32_t want_early = stalls ? 0 : 2;
				for (int waited = 0;;) {
					CHECK(n_early < 8 && !dh_ring_pop(&g.desc, early[n_early], 1, &done), @"descriptor ring, %u early", n_early);
					if (done) {
						dh_vdec_frame e;
						memcpy(&e, early[n_early++], sizeof e);
						CHECK(e.kind != DH_VFRAME_FRAME, @"frame token %llu came although every slot was held", (unsigned long long)dh_u64(e.token_lo, e.token_hi));
						if (e.flags & DH_VFF_TERMINAL)
							want_early = 0; /* nothing follows it: the check above says what is wrong */
					} else if (n_early < want_early) {
						CHECK(dh_bell_wait(ds, E2E_STALL_US / 3) == DH_OK, @"%u of 2 junk records answered while every slot was held", n_early);
					} else if (!waited++) {
						usleep(30000);
					} else {
						break;
					}
				}
			}
			stalls++;
			e2e_release(held[0][0], held[0][1]);
			memmove(held, held + 1, --n_held * sizeof held[0]);
		}
	}
	while (n_held--) /* the flush: the rest go back */
		e2e_release(held[n_held][0], held[n_held][1]);
	atomic_store(&g.done, 1);
	pthread_join(wt, NULL);
	pthread_join(ft, NULL);
	uint32_t n = 0, wraps = g.bs.own / E2E_RING;
	CHECK(frames == total && !dh_ring_avail(&g.desc, &n) && !n, @"%u frames of %u, %u descriptors left", frames, total, n);
	CHECK(dropped == 2, @"%u junk records dropped", dropped);
	CHECK(atomic_load(&g.ring_full) && wraps && stalls, @"not shown: ring full %u, wraps %u, slots used up %u", atomic_load(&g.ring_full), wraps, stalls);

	E2E_AT_END();
	CHECK(e2e_destroy(handle) == DH_OK, @"DESTROY");
	e2e_closed();
	for (int i = 0; i < 200 && junk1 != junk0; i++) { /* the junk still queued is destroyed with the provider's doorbells */
		mach_port_get_refs(mach_task_self(), g.junk_right, MACH_PORT_RIGHT_SEND, &junk1);
		usleep(10000);
	}
	CHECK(junk1 == junk0, @"%u references of the right in the junk, was %u: the provider did not release them", junk1, junk0);
	printf("vdec_e2e OK %s: %u frames, ring full %u, wraps %u, slots used up %u, release doorbells %u\n", g_argv[1], frames,
	    atomic_load(&g.ring_full), wraps, stalls, atomic_load(&g.flood));
	exit(0);
}
