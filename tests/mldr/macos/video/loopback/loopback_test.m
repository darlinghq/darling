/* SPDX-License-Identifier: GPL-3.0-only */
/* The dh_vdec loopback against host VideoToolbox.
 *   loopback_test equiv 420v|420f|BGRA <clip> [tight]   frames in descriptor order, vref_nv12's line format; tight = 64 KiB ring, 2
 *                                                       slots, one thread: submit with timeout 0 and drain on DH_E_TIMEOUT
 *   loopback_test rules <clip>                          one descriptor per record, token echo, flush, limits and timeouts
 *   loopback_test faults <clip>                         injected faults, a poisoned stream, a gone provider
 *   loopback_test threads <clip>                        the any-thread rule, destroy during a running call */
#include "lb_test.h"

static void equiv(const char *fmt, const char *clip, int tight)
{
	AVURLAsset *a = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@(clip)] options:nil];
	NSArray<ClipSample *> *smp = clip_samples(a);
	LT t;
	lt_open(&t, a, smp, lt_fmt(fmt), tight ? 65536 : 0, tight ? 2 : 0);
	NSMutableArray<NSString *> *out = [NSMutableArray array];
	for (NSUInteger i = 0; i < smp.count; i++) {
		int32_t e;
		while ((e = lt_submit(&t, i, 0, 0)) == DH_E_TIMEOUT) {
			CHECK(tight, @"timeout on a roomy ring");
			CHECK(lt_drain(&t, out, out.count + 1, 0, 0, 2000) >= 0, @"no frame while the ring is full");
		}
		CHECK(!e, @"submit %d", e);
	}
	CHECK(!dh_vdec_flush(t.conn, t.s, 0xFFFF, 1, DH_WAIT_FOREVER), @"flush");
	CHECK(lt_drain(&t, out, 0, 1, (1ull << 32) | 0xFFFF, 5000) >= 0, @"no barrier");
	CHECK(out.count == smp.count, @"%lu frames for %lu samples", (unsigned long)out.count, (unsigned long)smp.count);
	for (NSString *l in out)
		printf("%s\n", l.UTF8String);
	CHECK(!dh_vdec_destroy(t.conn, t.s) && !dh_disconnect(t.conn) && !dh_lb_live_sessions(), @"destroy");
	lt_all_freed();
}

static uint64_t tok(const dh_vdec_frame *f)
{
	return dh_u64(f->token_lo, f->token_hi);
}

static void rules(const char *clip)
{
	AVURLAsset *a = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@(clip)] options:nil];
	NSArray<ClipSample *> *smp = clip_samples(a);
	NSUInteger n = smp.count;
	LT t;
	lt_open(&t, a, smp, DH_VPIX_420V, 0, 0);
	uint64_t hi = 0x5500000000ull; /* high token bits must survive */

	/* One descriptor per record: n samples, a rejected FORMAT (its own token), an accepted FORMAT (none), a flush. */
	for (NSUInteger i = 0; i < n; i++) {
		ClipSample *c = smp[i];
		dh_vdec_record r = { (uint32_t)c.data.length, c.sync ? DH_VREC_KEYFRAME : 0, (uint32_t)c.pts.value, 0, (uint32_t)c.dts.value,
			0, 0, 0, (uint32_t)c.pts.timescale, (uint32_t)(i + 1), (uint32_t)(hi >> 32) };
		CHECK(!dh_vdec_submit(t.conn, t.s, &r, c.data.bytes, (uint32_t)c.data.length, DH_WAIT_FOREVER), @"submit");
		if (i == 10) {
			NSData *avcc = clip_avcc(a);
			dh_vdec_record ok = { (uint32_t)avcc.length, DH_VREC_FORMAT, 0, 0, 0, 0, 0, 0, 0, 0xAAAA, 0 };
			CHECK(!dh_vdec_submit(t.conn, t.s, &ok, avcc.bytes, (uint32_t)avcc.length, DH_WAIT_FOREVER), @"format");
		}
		if (i == 20) {
			uint8_t junk[9] = { 2, 1, 2 };
			dh_vdec_record bad = { 9, DH_VREC_FORMAT, 0, 0, 0, 0, 0, 0, 0, 0xBBBB, 0 };
			CHECK(!dh_vdec_submit(t.conn, t.s, &bad, junk, 9, DH_WAIT_FOREVER), @"bad format");
		}
	}
	CHECK(!dh_vdec_flush(t.conn, t.s, 0x77, 0x88, DH_WAIT_FOREVER), @"flush");
	NSMutableSet<NSNumber *> *toks = [NSMutableSet set];
	int frames = 0, dropped = 0, barrier = 0, after_barrier = 0;
	for (;;) {
		dh_vdec_frame f;
		int32_t e = dh_vdec_next(t.conn, t.s, &f, 3000000);
		if (e == DH_E_TIMEOUT)
			break;
		CHECK(!e, @"next %d", e);
		if (barrier)
			after_barrier++;
		if (f.kind == DH_VFRAME_FRAME) {
			CHECK(!barrier, @"a frame after the barrier");
			CHECK((tok(&f) >> 32) == 0x55 && !f.status, @"token %llx status %d", (unsigned long long)tok(&f), f.status);
			CHECK(![toks containsObject:@(tok(&f))], @"token twice");
			[toks addObject:@(tok(&f))];
			frames++;
			CHECK(!dh_vdec_release(t.conn, t.s, f.slot), @"release");
			CHECK(dh_vdec_release(t.conn, t.s, f.slot) == DH_E_HANDLE, @"second release");
		} else if (f.kind == DH_VFRAME_DROPPED) {
			CHECK(tok(&f) == 0xBBBB && f.status == DH_E_INVAL && (f.flags & DH_VFF_DROPPED) && !(f.flags & DH_VFF_TERMINAL),
			    @"dropped token %llx status %d", (unsigned long long)tok(&f), f.status);
			dropped++;
		} else {
			CHECK(f.kind == DH_VFRAME_BARRIER && tok(&f) == (0x88ull << 32 | 0x77), @"barrier token");
			barrier = 1;
		}
	}
	CHECK(frames == (int)n && dropped == 1 && barrier && !after_barrier, @"frames %d dropped %d barrier %d (%d after)", frames,
	    dropped, barrier, after_barrier);
	CHECK(![toks containsObject:@0xAAAA], @"an accepted FORMAT produced a descriptor");

	/* All flag bits set is a bad record like any other: one DROPPED with its token, not TERMINAL, and the session goes on. */
	dh_vdec_record all = { 5, 0xFFFFFFFFu };
	all.token_lo = 0xCCCC;
	dh_vdec_frame af;
	CHECK(!dh_vdec_submit(t.conn, t.s, &all, "junk", 5, DH_WAIT_FOREVER) && !dh_vdec_flush(t.conn, t.s, 0xDDDD, 0, DH_WAIT_FOREVER),
	    @"submit with all flag bits");
	CHECK(!dh_vdec_next(t.conn, t.s, &af, 10000000) && af.kind == DH_VFRAME_DROPPED && tok(&af) == 0xCCCC && af.status == DH_E_INVAL &&
	    !(af.flags & DH_VFF_TERMINAL), @"all flag bits: kind %u flags %x token %llx", af.kind, af.flags, (unsigned long long)tok(&af));
	CHECK(!dh_vdec_next(t.conn, t.s, &af, 10000000) && af.kind == DH_VFRAME_BARRIER && tok(&af) == 0xDDDD,
	    @"all flag bits ended the session: kind %u", af.kind);

	/* Limits. */
	uint8_t big[40000] = { 0 };
	dh_vdec_record rz = { 5, 0 };
	CHECK(dh_vdec_submit(t.conn, t.s, &rz, big, 4, 0) == DH_E_INVAL, @"len != buf_bytes");
	CHECK(dh_vdec_destroy(t.conn, t.s) == 0, @"destroy");
	CHECK(dh_vdec_destroy(t.conn, t.s) == DH_E_HANDLE && dh_vdec_next(t.conn, t.s, &(dh_vdec_frame){ 0 }, 0) == DH_E_HANDLE &&
	    dh_vdec_submit(t.conn, t.s, &rz, big, 5, 0) == DH_E_HANDLE, @"a destroyed handle");

	/* Slot limit: 2 slots, none released. The third frame cannot be delivered, and next times out after the wait it was given. */
	lt_open(&t, a, smp, DH_VPIX_420V, 65536, 2);
	dh_vdec_record rb = { sizeof big, 0 };
	CHECK(dh_vdec_submit(t.conn, t.s, &rb, big, sizeof big, 0) == DH_E_TOO_BIG, @"record above half the ring");
	for (NSUInteger i = 0; i < 6; i++)
		CHECK(!lt_submit(&t, i, 0, 0), @"submit");
	int held = 0;
	uint32_t first_slot = 0;
	dh_vdec_frame f;
	struct timespec t0, t1;
	for (;;) {
		clock_gettime(CLOCK_MONOTONIC, &t0);
		int32_t e = dh_vdec_next(t.conn, t.s, &f, 300000);
		clock_gettime(CLOCK_MONOTONIC, &t1);
		if (e == DH_E_TIMEOUT) {
			double ms = (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
			CHECK(ms >= 290 && ms < 1500, @"next waited %.0f ms for 300", ms);
			break;
		}
		CHECK(!e && f.kind == DH_VFRAME_FRAME, @"next %d", e);
		first_slot = held ? first_slot : f.slot;
		held++;
	}
	CHECK(held == 2, @"%d frames delivered with 2 slots held", held);
	/* A refused copy still gives the slot back: the guest cannot keep a slot by passing a bad layout. */
	dh_plane_layout badlay = { 2, { 0, 1000 }, { 1, 1 } };
	uint8_t tiny[4096];
	CHECK(dh_vdec_copy_frame(t.conn, t.s, first_slot, tiny, sizeof tiny, &badlay) == DH_E_INVAL, @"a layout below the row bytes");
	CHECK(dh_vdec_release(t.conn, t.s, first_slot) == DH_E_HANDLE, @"the slot was kept after a refused copy");
	CHECK(dh_vdec_next(t.conn, t.s, &f, 3000000) == 0 && f.kind == DH_VFRAME_FRAME, @"a release frees the stalled frame");

	/* Ring limit: without anyone draining, submit ends in DH_E_TIMEOUT after its wait, not before. */
	for (NSUInteger i = 6; i < n && i < 12; i++)
		CHECK(!lt_submit(&t, i, 0, 0), @"submit");
	lt_fill_ring(&t);
	int32_t e;
	uint8_t pad[20000] = { 0 };
	dh_vdec_record rp = { sizeof pad, 0x8000 };
	clock_gettime(CLOCK_MONOTONIC, &t0);
	e = dh_vdec_submit(t.conn, t.s, &rp, pad, sizeof pad, 200000);
	clock_gettime(CLOCK_MONOTONIC, &t1);
	double ms = (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
	CHECK(e == DH_E_TIMEOUT && ms >= 190 && ms < 1500, @"full ring: %d after %.0f ms for 200", e, ms);
	CHECK(!dh_vdec_destroy(t.conn, t.s) && !dh_disconnect(t.conn) && !dh_lb_live_sessions(), @"destroy");
	printf("loopback rules OK: %u sessions created and freed\n", lt_all_freed());
}

#include "lb_faults.h"

int main(int argc, char **argv)
{
	@autoreleasepool {
		if (argc >= 4 && !strcmp(argv[1], "equiv"))
			equiv(argv[2], argv[3], argc > 4 && !strcmp(argv[4], "tight"));
		else if (argc == 3 && !strcmp(argv[1], "rules"))
			rules(argv[2]);
		else if (argc == 3 && !strcmp(argv[1], "faults"))
			lb_faults(argv[2]);
		else if (argc == 3 && !strcmp(argv[1], "threads"))
			lb_threads(argv[2]);
		else
			lbdie(@"usage: loopback_test equiv FMT CLIP [tight] | rules|faults|threads CLIP");
	}
	return 0;
}
