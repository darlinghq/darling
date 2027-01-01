/* SPDX-License-Identifier: GPL-3.0-only */
/* Fault injection and the any-thread rule of the dh_vdec loopback: DH_E_LIMIT, a swallowed token, a poisoned stream, a gone
 * provider, and destroy during a running call (memory-safe, that call returns DH_E_HANDLE). */
#ifndef LB_FAULTS_H
#define LB_FAULTS_H

#include "lb_test.h"
#include "vdec_engine.h"
#include <pthread.h>

static uint64_t tk(const dh_vdec_frame *f)
{
	return dh_u64(f->token_lo, f->token_hi);
}

static void fresh(void)
{
	dh_lb_reset();
	dh_lb_limit_sessions(~0u);
}

static void lb_faults(const char *clip)
{
	AVURLAsset *a = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@(clip)] options:nil];
	NSArray<ClipSample *> *smp = clip_samples(a);
	LT t;
	uint32_t s2;
	fresh();
	t = (LT){ 0, 0, DH_VPIX_420V, 0, 0, a, smp };
	uint32_t pv, pm;
	CHECK(!dh_connect(DH_API_VERSION, 0, &t.conn, &pv, &pm) && pv == DH_API_VERSION, @"connect");
	CHECK(dh_connect(1u << 16, 0, &s2, &pv, &pm) == DH_E_VERSION, @"another major version");

	/* Create limits. */
	dh_lb_fail_create(1, DH_E_LIMIT);
	CHECK(lt_create(&t, &s2) == DH_E_LIMIT && !dh_lb_live_sessions() && !vdec_engine_live_threads(), @"injected LIMIT");
	CHECK(!lt_create(&t, &t.s), @"create after the fault");
	dh_lb_limit_sessions(1);
	CHECK(lt_create(&t, &s2) == DH_E_LIMIT && dh_lb_live_sessions() == 1, @"second session over the limit");
	CHECK(!dh_vdec_destroy(t.conn, t.s) && !lt_create(&t, &t.s), @"a slot freed by destroy");
	CHECK(!dh_vdec_destroy(t.conn, t.s), @"destroy");
	fresh();
	dh_vdec_desc d = { DH_VCODEC_AVC1, 320, 180, DH_VPIX_420V, 0, 0, 0 };
	NSData *avcc = clip_avcc(a);
	const void *x = avcc.bytes;
	uint32_t xl = (uint32_t)avcc.length;
	dh_vdec_desc bad[6];
	for (int i = 0; i < 6; i++)
		bad[i] = d;
	bad[0].w = 0;
	bad[1].h = 8193;
	bad[2].ring_bytes = 65536 + 4096; // not a power of two
	bad[3].slots = 1;
	bad[4].slots = 17;
	bad[5].flags = 2;
	for (int i = 0; i < 6; i++)
		CHECK(dh_vdec_create(t.conn, &bad[i], x, xl, &s2) == DH_E_INVAL, @"bad desc %d", i);
	dh_vdec_desc u = d;
	u.codec = DH_VCODEC_HVC1;
	CHECK(dh_vdec_create(t.conn, &u, x, xl, &s2) == DH_E_UNSUPPORTED, @"codec");
	u = d;
	u.out_format = DH_FOURCC('x', 'x', 'x', 'x');
	CHECK(dh_vdec_create(t.conn, &u, x, xl, &s2) == DH_E_UNSUPPORTED, @"format");
	uint8_t junk[12] = { 2, 1, 2 };
	CHECK(dh_vdec_create(t.conn, &d, junk, 12, &s2) == DH_E_INVAL && !dh_lb_live_sessions() && !vdec_engine_live_threads(),
	    @"bad extradata leaves nothing running");

	/* A swallowed token: its frame never shows, and its slot is not lost (2 slots, 5 other frames still arrive). */
	t.ring = 65536;
	t.slots = 2;
	CHECK(!lt_create(&t, &t.s), @"create");
	dh_lb_swallow_token(2);
	NSMutableSet *seen = [NSMutableSet set];
	for (NSUInteger i = 0; i < 6; i++) {
		int32_t e;
		NSMutableArray<NSString *> *sink = [NSMutableArray array];
		while ((e = lt_submit(&t, i, 0, 0)) == DH_E_TIMEOUT)
			lt_drain(&t, sink, sink.count + 1, 0, 0, 1000);
		CHECK(!e, @"submit");
		for (NSString *l in sink)
			[seen addObject:@([[l componentsSeparatedByString:@" "][0] longLongValue])];
	}
	CHECK(!dh_vdec_flush(t.conn, t.s, 9, 0, DH_WAIT_FOREVER), @"flush");
	for (;;) {
		dh_vdec_frame f;
		CHECK(!dh_vdec_next(t.conn, t.s, &f, 5000000), @"next");
		if (f.kind == DH_VFRAME_BARRIER)
			break;
		[seen addObject:@(tk(&f))];
		CHECK(!dh_vdec_release(t.conn, t.s, f.slot), @"release");
	}
	CHECK(seen.count == 5 && ![seen containsObject:@2], @"%lu tokens, token 2 %d", (unsigned long)seen.count, [seen containsObject:@2]);
	CHECK(!dh_vdec_destroy(t.conn, t.s), @"destroy");
	/* a swallowed BARRIER: the flush is never answered */
	CHECK(!lt_create(&t, &t.s), @"create");
	dh_lb_swallow_token(77);
	CHECK(!dh_vdec_flush(t.conn, t.s, 77, 0, DH_WAIT_FOREVER), @"flush");
	dh_vdec_frame f;
	CHECK(dh_vdec_next(t.conn, t.s, &f, 500000) == DH_E_TIMEOUT, @"a swallowed barrier came back");
	CHECK(!dh_vdec_destroy(t.conn, t.s), @"destroy");

	/* A corrupt stream: the frames in flight, then one TERMINAL descriptor, then nothing. */
	t.ring = 0;
	t.slots = 0;
	CHECK(!lt_create(&t, &t.s), @"create");
	for (NSUInteger i = 0; i < 12; i++)
		CHECK(!lt_submit(&t, i, 0, 0), @"submit");
	CHECK(!dh_lb_poison(t.conn, t.s), @"poison");
	int frames = 0, terminal = 0;
	for (;;) {
		int32_t e = dh_vdec_next(t.conn, t.s, &f, 1500000);
		if (e == DH_E_TIMEOUT)
			break;
		CHECK(!e, @"next %d", e);
		CHECK(!terminal, @"a descriptor after the terminal one");
		if (f.kind == DH_VFRAME_FRAME) {
			frames++;
			CHECK(!dh_vdec_release(t.conn, t.s, f.slot), @"release");
		} else {
			CHECK(f.kind == DH_VFRAME_DROPPED && (f.flags & DH_VFF_TERMINAL) && (f.flags & DH_VFF_DROPPED) && f.status == DH_E_INVAL &&
			    !tk(&f), @"terminal: kind %u flags %x status %d", f.kind, f.flags, f.status);
			terminal++;
		}
	}
	CHECK(terminal == 1 && frames == 12, @"%d frames, %d terminal", frames, terminal);
	CHECK(!dh_vdec_destroy(t.conn, t.s), @"destroy");

	/* The provider is gone: a blocked next and, on a second session with a full ring, a blocked submit return, and every call after. */
	LT full = t;
	full.ring = 65536;
	full.slots = 2;
	CHECK(!lt_create(&full, &full.s) && !lt_create(&t, &t.s), @"create");
	lt_fill_ring(&full);
	static uint8_t pad[20000];
	dh_vdec_record rp = { sizeof pad, 0x8000 };
	__block int32_t blocked_submit = 1;
	dispatch_semaphore_t sdone = dispatch_semaphore_create(0);
	uint32_t fses = full.s;
	__block int32_t blocked = 1;
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	uint32_t conn = t.conn, ses = t.s;
	dispatch_async(dispatch_get_global_queue(0, 0), ^{
		dh_vdec_frame g;
		blocked = dh_vdec_next(conn, ses, &g, DH_WAIT_FOREVER);
		dispatch_semaphore_signal(done);
	});
	dispatch_async(dispatch_get_global_queue(0, 0), ^{
		blocked_submit = dh_vdec_submit(conn, fses, &rp, pad, sizeof pad, DH_WAIT_FOREVER);
		dispatch_semaphore_signal(sdone);
	});
	usleep(100000);
	CHECK(blocked == 1 && blocked_submit == 1, @"not blocked: next %d submit %d", blocked, blocked_submit);
	dh_lb_provider_gone();
	CHECK(!dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)), @"a blocked next did not return");
	CHECK(blocked == DH_E_PROVIDER_GONE, @"blocked next returned %d", blocked);
	CHECK(!dispatch_semaphore_wait(sdone, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)), @"a blocked submit did not return");
	CHECK(blocked_submit == DH_E_PROVIDER_GONE, @"blocked submit returned %d", blocked_submit);
	CHECK(lt_submit(&t, 0, 0, 0) == DH_E_PROVIDER_GONE && dh_vdec_flush(conn, ses, 1, 0, 0) == DH_E_PROVIDER_GONE &&
	    dh_vdec_next(conn, ses, &f, 0) == DH_E_PROVIDER_GONE && lt_create(&t, &s2) == DH_E_PROVIDER_GONE &&
	    dh_vdec_release(conn, ses, 0) == DH_E_PROVIDER_GONE && dh_connect(DH_API_VERSION, 0, &s2, &pv, &pm) == DH_E_PROVIDER_GONE,
	    @"calls on a gone provider");
	dh_lb_reset();
	CHECK(dh_vdec_next(conn, ses, &f, 0) == DH_E_PROVIDER_GONE, @"the old session stays gone after a restart");
	CHECK(!dh_vdec_destroy(conn, ses) && !dh_vdec_destroy(conn, fses) && !dh_disconnect(conn) && !dh_lb_live_sessions() && !vdec_engine_live_threads(), @"cleanup");
	printf("loopback faults OK: %u sessions created and freed\n", lt_all_freed());
}

typedef struct {
	LT *t;
	NSUInteger from, to;
	int32_t result;
	int count;
	uint32_t to_us;
} job;

static void *submitter(void *p)
{
	job *j = p;
	for (NSUInteger i = j->from; i < j->to; i++) {
		int32_t e;
		while ((e = lt_submit(j->t, i, 0, j->to_us)) == DH_E_TIMEOUT)
			;
		if (e) {
			j->result = e;
			return NULL;
		}
		j->count++;
	}
	return NULL;
}

static void *consumer(void *p)
{
	job *j = p;
	for (;;) {
		dh_vdec_frame f;
		int32_t e = dh_vdec_next(j->t->conn, j->t->s, &f, j->to_us);
		if (e == DH_E_TIMEOUT)
			continue;
		if (e) {
			j->result = e;
			return NULL;
		}
		if (f.kind == DH_VFRAME_FRAME) {
			/* A destroy may land between next and copy: that copy is DH_E_HANDLE, not a failure. */
			static _Thread_local uint8_t buf[1 << 20];
			dh_plane_layout lay = { f.n_planes };
			uint32_t off = 0;
			for (uint32_t p = 0; p < f.n_planes; p++) {
				lay.dst_offset[p] = off;
				lay.bytes_per_row[p] = f.plane_bytes_per_row[p];
				off += f.plane_bytes_per_row[p] * f.plane_height[p];
			}
			CHECK(off <= sizeof buf, @"frame bigger than the test buffer");
			e = dh_vdec_copy_frame(j->t->conn, j->t->s, f.slot, buf, sizeof buf, &lay);
			if (e) {
				j->result = e;
				return NULL;
			}
			j->count++;
		} else if (f.kind == DH_VFRAME_BARRIER) {
			j->result = 0;
			return NULL;
		}
	}
}

static void lb_threads(const char *clip)
{
	AVURLAsset *a = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@(clip)] options:nil];
	NSArray<ClipSample *> *smp = clip_samples(a);
	fresh();
	/* Created on this thread, fed by one, drained by another, in a tight configuration. */
	LT t;
	lt_open(&t, a, smp, DH_VPIX_420V, 65536, 2);
	job sj = { &t, 0, smp.count, 0, 0, 200000 }, cj = { &t, 0, 0, -1, 0, 200000 };
	pthread_t ts, tc;
	pthread_create(&tc, NULL, consumer, &cj);
	pthread_create(&ts, NULL, submitter, &sj);
	pthread_join(ts, NULL);
	CHECK(!dh_vdec_flush(t.conn, t.s, 5, 0, DH_WAIT_FOREVER), @"flush");
	pthread_join(tc, NULL);
	CHECK(!sj.result && !cj.result && cj.count == (int)smp.count, @"%d frames, results %d %d", cj.count, sj.result, cj.result);
	CHECK(!dh_vdec_destroy(t.conn, t.s), @"destroy");

	/* Destroy during an idle next(FOREVER). */
	lt_open(&t, a, smp, DH_VPIX_420V, 0, 0);
	cj = (job){ &t, 0, 0, -1, 0, DH_WAIT_FOREVER };
	pthread_create(&tc, NULL, consumer, &cj);
	usleep(100000);
	CHECK(!dh_vdec_destroy(t.conn, t.s), @"destroy");
	dispatch_semaphore_t dn = dispatch_semaphore_create(0);
	pthread_t waiter = tc;
	dispatch_async(dispatch_get_global_queue(0, 0), ^{
		pthread_join(waiter, NULL);
		dispatch_semaphore_signal(dn);
	});
	CHECK(!dispatch_semaphore_wait(dn, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)), @"destroy did not wake next");
	CHECK(cj.result == DH_E_HANDLE, @"next returned %d", cj.result);

	/* Destroy during a submit that waits for ring space (2 slots held by nobody: the engine stalls, the ring fills). */
	lt_open(&t, a, smp, DH_VPIX_420V, 65536, 2);
	static uint8_t pad[20000];
	dh_vdec_record rp = { sizeof pad, 0x8000 };
	lt_fill_ring(&t);
	__block int32_t r = 1;
	uint32_t conn = t.conn, ses = t.s;
	dispatch_semaphore_t dn2 = dispatch_semaphore_create(0);
	dispatch_async(dispatch_get_global_queue(0, 0), ^{
		r = dh_vdec_submit(conn, ses, &rp, pad, sizeof pad, DH_WAIT_FOREVER);
		dispatch_semaphore_signal(dn2);
	});
	usleep(100000);
	CHECK(!dh_vdec_destroy(conn, ses), @"destroy");
	CHECK(!dispatch_semaphore_wait(dn2, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)), @"destroy did not wake submit");
	CHECK(r == DH_E_HANDLE, @"submit returned %d", r);

	/* Destroy, or disconnect with the session open, at random moments under load: no crash, and the calls end in success, timeout or
	 * DH_E_HANDLE. */
	for (int round = 0; round < 12; round++) {
		lt_open(&t, a, smp, DH_VPIX_420V, 65536, 2 + round % 3);
		sj = (job){ &t, 0, smp.count, 0, 0, 200000 };
		cj = (job){ &t, 0, 0, -1, 0, 200000 };
		pthread_create(&tc, NULL, consumer, &cj);
		pthread_create(&ts, NULL, submitter, &sj);
		usleep((useconds_t)(round * 7000));
		CHECK(!(round % 2 ? dh_vdec_destroy(t.conn, t.s) : dh_disconnect(t.conn)), @"destroy under load");
		pthread_join(ts, NULL);
		pthread_join(tc, NULL);
		CHECK((!sj.result || sj.result == DH_E_HANDLE) && cj.result == DH_E_HANDLE, @"results %d %d", sj.result, cj.result);
	}
	CHECK(!dh_disconnect(t.conn) && !dh_lb_live_sessions() && !vdec_engine_live_threads(), @"cleanup");
	printf("loopback threads OK: %u sessions created and freed\n", lt_all_freed());
}

#endif
