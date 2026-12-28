/* SPDX-License-Identifier: GPL-3.0-only */
/* The vdec engine against an in-process fake transport (no rings). Three modes:
 *   vdec_engine_test equiv 420v|420f|BGRA <clip>  frames through the engine, printed in vref_nv12's line format, descriptor order
 *   vdec_engine_test splice 420v|420f|BGRA <clip>...  clips back to back through FORMAT records, per segment sorted by pts
 *   vdec_engine_test self <clip>                  credit, stall, barrier order, format changes and close() under load
 * Build with -DDH_TEST_HOOKS: the barrier test holds every VT callback back through DH_VDEC_TEST_CB_DELAY_US. */

#import <AVFoundation/AVFoundation.h>

#include "clip_samples.h"
#include "vdec_engine.h"
#include <stdatomic.h>

@interface FRec : NSObject
@property NSData *data;
@property uint32_t flags;
@property uint64_t token;
@property CMTime pts, dts;
@end
@implementation FRec
@end

@interface Fake : NSObject {
@public
	NSCondition *c;
	NSMutableArray<FRec *> *recs;
	FRec *cur;
	unsigned popped;
	vdec_desc *ring;
	unsigned cap, cnt, head, tailp, nrel;
	uint32_t rel[256][2];
	uint8_t *mem;
	uint32_t slot_bytes, slots;
	vdec_engine *eng;
	int woke;
}
@end
@implementation Fake
@end

#define F(ctx) ((__bridge Fake *)(ctx))
#define POISON 0xFFFFFFFFu /* a record flags value that makes pop report a poisoned ring */

static int f_pop(void *ctx, vdec_rec *r, int ms)
{
	Fake *f = F(ctx);
	[f->c lock];
	if (!f->recs.count && !f->woke)
		[f->c waitUntilDate:[NSDate dateWithTimeIntervalSinceNow:ms / 1000.0]];
	f->woke = 0;
	if (!f->recs.count) {
		[f->c unlock];
		return 0;
	}
	f->cur = f->recs.firstObject;
	[f->recs removeObjectAtIndex:0];
	f->popped++;
	/* Filled even when poisoned: a caller that tests pop's result as a boolean sees a FORMAT record with a valid avcC. */
	*r = (vdec_rec){ f->cur.flags, f->cur.token, f->cur.pts, f->cur.dts, f->cur.data.bytes, f->cur.data.length };
	[f->c unlock];
	return f->cur.flags == POISON ? -1 : 1;
}

static void f_wake(void *ctx)
{
	Fake *f = F(ctx);
	[f->c lock];
	f->woke = 1;
	[f->c broadcast];
	[f->c unlock];
}

static int f_publish(void *ctx, const vdec_desc *d)
{
	Fake *f = F(ctx);
	[f->c lock];
	int ok = f->cnt < f->cap;
	if (ok) {
		f->ring[(f->head + f->cnt++) % f->cap] = *d;
		[f->c broadcast];
	}
	[f->c unlock];
	return ok;
}

static uint32_t f_tail(void *ctx)
{
	Fake *f = F(ctx);
	[f->c lock];
	uint32_t t = f->tailp;
	f->tailp = 0;
	[f->c unlock];
	return t;
}

static int f_pop_release(void *ctx, uint32_t *slot, uint32_t *gen)
{
	Fake *f = F(ctx);
	[f->c lock];
	int ok = f->nrel > 0;
	if (ok) {
		*slot = f->rel[0][0];
		*gen = f->rel[0][1];
		memmove(f->rel[0], f->rel[1], (--f->nrel) * sizeof f->rel[0]);
	}
	[f->c unlock];
	return ok;
}

static uint8_t *f_slot(void *ctx, uint32_t slot)
{
	Fake *f = F(ctx);
	return f->mem + (size_t)slot * f->slot_bytes;
}

static void die(NSString *m)
{
	fprintf(stderr, "vdec_engine_test: %s\n", m.UTF8String);
	exit(1);
}

#define CHECK(c, ...) \
	do { \
		if (!(c)) \
			die([NSString stringWithFormat:@"%s:%d: %s: %@", __FILE__, __LINE__, #c, [NSString stringWithFormat:__VA_ARGS__]]); \
	} while (0)

#define GUARD 65536

static Fake *fake_new(unsigned ring_cap, uint32_t slots, uint32_t slot_bytes)
{
	Fake *f = [Fake new];
	f->c = [NSCondition new];
	f->recs = [NSMutableArray array];
	f->cap = ring_cap;
	f->ring = calloc(ring_cap, sizeof(vdec_desc));
	f->slot_bytes = slot_bytes;
	f->mem = malloc((size_t)slots * slot_bytes + GUARD);
	memset(f->mem, 0, (size_t)slots * slot_bytes);
	memset(f->mem + (size_t)slots * slot_bytes, 0xCD, GUARD);
	f->slots = slots;
	return f;
}

static void fake_free(Fake *f)
{
	for (size_t i = 0; i < GUARD; i++)
		CHECK(f->mem[(size_t)f->slots * f->slot_bytes + i] == 0xCD, @"a write past the last slot at +%zu", i);
	free(f->ring);
	free(f->mem);
}

static void submit(Fake *f, uint32_t flags, uint64_t token, ClipSample *s, NSData *data)
{
	FRec *r = [FRec new];
	r.flags = flags;
	r.token = token;
	r.data = data ?: s.data ?: [NSData data];
	r.pts = s ? s.pts : kCMTimeInvalid;
	r.dts = s ? s.dts : kCMTimeInvalid;
	[f->c lock];
	[f->recs addObject:r];
	[f->c broadcast];
	[f->c unlock];
}

static void submit_sample(Fake *f, NSArray<ClipSample *> *smp, NSUInteger i)
{
	submit(f, smp[i].sync ? VDEC_REC_KEYFRAME : 0, i, smp[i], nil);
}

/* 1 and a descriptor, or 0 after the timeout; consuming one returns its credit. */
static int consume(Fake *f, vdec_desc *d, double secs)
{
	[f->c lock];
	if (!f->cnt)
		[f->c waitUntilDate:[NSDate dateWithTimeIntervalSinceNow:secs]];
	if (!f->cnt) {
		[f->c unlock];
		return 0;
	}
	*d = f->ring[f->head];
	f->head = (f->head + 1) % f->cap;
	f->cnt--;
	f->tailp++;
	[f->c unlock];
	if (d->kind == VDEC_FRAME_FRAME) { // read every byte of the slot now held: a slot reused too early is a race TSan reports
		static _Atomic unsigned sink;
		unsigned sum = 0;
		const volatile uint8_t *b = f->mem + (size_t)d->slot * f->slot_bytes;
		for (uint32_t i = 0, n = d->plane_offset[d->n_planes - 1] + d->plane_bpr[d->n_planes - 1] * d->plane_height[d->n_planes - 1]; i < n; i++)
			sum += b[i];
		atomic_fetch_add(&sink, sum);
	}
	vdec_engine_poke(f->eng);
	return 1;
}

static void release_slot(Fake *f, const vdec_desc *d)
{
	[f->c lock];
	f->rel[f->nrel][0] = d->slot;
	f->rel[f->nrel++][1] = d->gen;
	[f->c unlock];
	vdec_engine_poke(f->eng);
}

/* Planes at 64-byte rows, as the engine lays them out, and nothing over, so a write past the last slot hits the guard. */
static uint32_t slot_bytes_for(AVURLAsset *a, vdec_out_fmt fmt)
{
	CGSize sz = clip_track(a).naturalSize;
	size_t w = (size_t)sz.width, h = (size_t)sz.height;
	size_t n = fmt == VDEC_OUT_BGRA ? ((w * 4 + 63) & ~63) * h
	                                : ((w + 63) & ~63) * h + ((((w + 1) / 2) * 2 + 63) & ~63) * ((h + 1) / 2);
	return (uint32_t)n;
}

typedef struct {
	dispatch_semaphore_t sem;
	int32_t status, host;
} started_box;

static void on_started(void *ctx, int32_t st, int32_t host)
{
	started_box *b = ctx;
	b->status = st;
	b->host = host;
	dispatch_semaphore_signal(b->sem);
}

/* create() returns at once; the outcome of record 0 comes through the hook. */
static int32_t start_ex(Fake *f, uint32_t slots, vdec_out_fmt fmt, vdec_engine **e)
{
	started_box b = { dispatch_semaphore_create(0), 0, 0 };
	vdec_io io = { (__bridge void *)f, f_pop, f_wake, f_publish, f_tail, f_pop_release, f_slot };
	vdec_engine_cfg cfg = { slots, f->slot_bytes, fmt, 0 };
	CHECK(!vdec_engine_create(&cfg, &io, on_started, &b, e), @"create");
	f->eng = *e;
	CHECK(!dispatch_semaphore_wait(b.sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)), @"no start report");
	int32_t st, host;
	CHECK(vdec_engine_started(*e, &st, &host) && st == b.status && host == b.host, @"poll disagrees with the hook");
	return b.status;
}

static vdec_engine *start(Fake *f, uint32_t slots, vdec_out_fmt fmt, AVURLAsset *a)
{
	submit(f, VDEC_REC_FORMAT, 0, nil, clip_avcc(a));
	vdec_engine *e;
	int32_t st = start_ex(f, slots, fmt, &e);
	CHECK(!st, @"start status %d", st);
	return e;
}

static uint64_t fnv1a(uint64_t h, const uint8_t *p, size_t n)
{
	for (size_t i = 0; i < n; i++) {
		h ^= p[i];
		h *= 0x100000001b3ULL;
	}
	return h;
}

static uint64_t gcd64(uint64_t a, uint64_t b)
{
	while (b) {
		uint64_t t = a % b;
		a = b;
		b = t;
	}
	return a;
}

static NSString *frame_line(Fake *f, const vdec_desc *d)
{
	const uint8_t *base = f->mem + (size_t)d->slot * f->slot_bytes;
	uint64_t h = 0xcbf29ce484222325ULL;
	for (uint32_t p = 0; p < d->n_planes; p++) {
		size_t row = d->n_planes == 1 ? d->w * 4 : p ? ((d->w + 1) / 2) * 2 : d->w;
		for (uint32_t y = 0; y < d->plane_height[p]; y++)
			h = fnv1a(h, base + d->plane_offset[p] + (size_t)y * d->plane_bpr[p], row);
	}
	uint64_t g = gcd64((uint64_t)d->pts.value, (uint64_t)d->pts.timescale);
	uint32_t be = CFSwapInt32HostToBig(d->pixel_format);
	return [NSString stringWithFormat:@"%llu %llu/%llu %u %u %.4s %u-%u-%u %016llx", (unsigned long long)d->token,
	    (unsigned long long)d->pts.value / g, (unsigned long long)d->pts.timescale / g, d->w, d->h, (const char *)&be,
	    d->cicp[0], d->cicp[1], d->cicp[2], (unsigned long long)h];
}

static NSArray<NSString *> *sort_by_pts(NSArray<NSString *> *in)
{
	return [in sortedArrayUsingComparator:^NSComparisonResult(NSString *x, NSString *y) {
		long long xn = 0, xd = 1, yn = 0, yd = 1;
		CHECK(sscanf([x componentsSeparatedByString:@" "][1].UTF8String, "%lld/%lld", &xn, &xd) == 2 &&
		    sscanf([y componentsSeparatedByString:@" "][1].UTF8String, "%lld/%lld", &yn, &yd) == 2, @"bad pts in a frame line");
		__int128 l = (__int128)xn * yd, r = (__int128)yn * xd;
		return l < r ? NSOrderedAscending : l > r ? NSOrderedDescending : NSOrderedSame;
	}];
}

/* Clips back to back, a FORMAT record with the next clip's avcC between them and tokens segment * 1000 + index. Prints, per
 * segment, its frames sorted by pts without the token ("-- k" first), then "-- stats accepted recreated". */
static void splice(vdec_out_fmt fmt, NSArray<NSString *> *paths)
{
	NSMutableArray<AVURLAsset *> *as = [NSMutableArray array];
	NSMutableArray<NSArray<ClipSample *> *> *sm = [NSMutableArray array];
	uint32_t sb = 0;
	for (NSString *pth in paths) {
		AVURLAsset *a = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:pth] options:nil];
		[as addObject:a];
		[sm addObject:clip_samples(a)];
		sb = MAX(sb, slot_bytes_for(a, fmt));
	}
	Fake *f = fake_new(64, 8, sb);
	submit(f, VDEC_REC_FORMAT, 0, nil, clip_avcc(as[0]));
	vdec_engine *e;
	CHECK(!start_ex(f, 8, fmt, &e), @"start");
	NSUInteger total = 0;
	for (NSUInteger k = 0; k < as.count; k++) {
		if (k)
			submit(f, VDEC_REC_FORMAT, 0, nil, clip_avcc(as[k]));
		for (NSUInteger i = 0; i < sm[k].count; i++)
			submit(f, sm[k][i].sync ? VDEC_REC_KEYFRAME : 0, k * 1000 + i, sm[k][i], nil);
		total += sm[k].count;
	}
	submit(f, VDEC_REC_BARRIER, 100000, nil, nil);
	NSMutableArray<NSMutableArray<NSString *> *> *seg = [NSMutableArray array];
	for (NSUInteger k = 0; k < as.count; k++)
		[seg addObject:[NSMutableArray array]];
	vdec_desc d;
	NSUInteger n = 0;
	for (;;) {
		CHECK(consume(f, &d, 30), @"timeout after %lu frames", (unsigned long)n);
		if (d.kind == VDEC_FRAME_BARRIER)
			break;
		CHECK(d.kind == VDEC_FRAME_FRAME && !d.status && !d.host_status, @"token %llu kind %u status %d", d.token, d.kind, d.status);
		CHECK(d.token / 1000 < as.count && d.token % 1000 < sm[d.token / 1000].count, @"stray token %llu", d.token);
		[seg[d.token / 1000] addObject:frame_line(f, &d)];
		release_slot(f, &d);
		n++;
	}
	CHECK(n == total, @"%lu of %lu frames", (unsigned long)n, (unsigned long)total);
	for (NSUInteger k = 0; k < as.count; k++) {
		CHECK(seg[k].count == sm[k].count, @"segment %lu has %lu of %lu frames", (unsigned long)k, (unsigned long)seg[k].count,
		    (unsigned long)sm[k].count);
		printf("-- %lu\n", (unsigned long)k);
		for (NSString *l in sort_by_pts(seg[k]))
			printf("%s\n", [l substringFromIndex:[l rangeOfString:@" "].location + 1].UTF8String);
	}
	vdec_engine_stats st;
	vdec_engine_stats_get(e, &st);
	printf("-- stats %u %u\n", st.fmt_accepted, st.fmt_recreated);
	vdec_engine_close(e);
	fake_free(f);
}

static void equiv(vdec_out_fmt fmt, NSString *path)
{
	AVURLAsset *a = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:path] options:nil];
	NSArray<ClipSample *> *smp = clip_samples(a);
	Fake *f = fake_new(64, 8, slot_bytes_for(a, fmt));
	vdec_engine *e = start(f, 8, fmt, a);
	for (NSUInteger i = 0; i < smp.count; i++)
		submit_sample(f, smp, i);
	submit(f, VDEC_REC_BARRIER, 100000, nil, nil);
	vdec_desc d;
	NSUInteger n = 0;
	for (;;) {
		CHECK(consume(f, &d, 30), @"timeout after %lu frames", (unsigned long)n);
		if (d.kind == VDEC_FRAME_BARRIER)
			break;
		CHECK(d.kind == VDEC_FRAME_FRAME && !d.status && !d.host_status, @"kind %u status %d", d.kind, d.status);
		printf("%s\n", frame_line(f, &d).UTF8String);
		release_slot(f, &d);
		n++;
	}
	CHECK(n == smp.count && d.token == 100000, @"%lu frames, barrier token %llu", (unsigned long)n, d.token);
	vdec_engine_close(e);
	CHECK(vdec_engine_live_threads() == 0, @"threads left");
	fake_free(f);
}

static void settle(double s)
{
	[NSThread sleepForTimeInterval:s];
}

/* Refreshes st until cond holds, for at most 30 s: a loaded machine is slow, and the CHECK that follows reports a failure. */
#define UNTIL(e, st, cond) \
	do { \
		vdec_engine_stats_get(e, &(st)); \
		for (int i_ = 0; i_ < 3000 && !(cond); i_++) { \
			settle(0.01); \
			vdec_engine_stats_get(e, &(st)); \
		} \
	} while (0)

/* A barrier takes a credit like a frame: with nothing draining, feed stops reading records at qcap and nothing overflows. */
static void t_flushes(AVURLAsset *a)
{
	Fake *f = fake_new(4, 4, slot_bytes_for(a, VDEC_OUT_420V));
	vdec_engine *e = start(f, 4, VDEC_OUT_420V, a);
	const unsigned qcap = 4 + 4, total = 100;
	for (unsigned i = 0; i < total; i++)
		submit(f, VDEC_REC_BARRIER, 1000 + i, nil, nil);
	vdec_engine_stats st;
	UNTIL(e, st, st.inflight == qcap && f->popped == 1 + qcap);
	settle(0.3); /* time to read a record too many */
	vdec_engine_stats_get(e, &st);
	CHECK(st.inflight == qcap && f->popped == 1 + qcap, @"inflight %u popped %u, want %u and %u", st.inflight, f->popped, qcap,
	    1 + qcap);
	vdec_desc d;
	for (unsigned i = 0; i < total; i++) {
		CHECK(consume(f, &d, 30), @"stuck at barrier %u", i);
		CHECK(d.kind == VDEC_FRAME_BARRIER && d.token == 1000 + i, @"barrier %u came as kind %u token %llu", i, d.kind, d.token);
	}
	UNTIL(e, st, st.inflight == 0);
	CHECK(st.inflight == 0, @"inflight %u after drain", st.inflight);
	vdec_engine_close(e);
	fake_free(f);
}

/* The guest reads descriptors but never releases a slot: feed stops decoding at the bound, then everything resumes. */
static void t_stall(AVURLAsset *a, NSArray<ClipSample *> *smp)
{
	const unsigned slots = 2, qcap = 6;
	Fake *f = fake_new(64, slots, slot_bytes_for(a, VDEC_OUT_420V));
	vdec_engine *e = start(f, slots, VDEC_OUT_420V, a);
	for (NSUInteger i = 0; i < smp.count; i++)
		submit_sample(f, smp, i);
	submit(f, VDEC_REC_BARRIER, 100000, nil, nil);
	vdec_desc d, held[2];
	unsigned nheld = 0;
	while (nheld < slots && consume(f, &d, 30)) { /* the bound is for a loaded machine, not a measure of speed */
		CHECK(d.kind == VDEC_FRAME_FRAME, @"kind %u with %u held", d.kind, nheld);
		held[nheld++] = d;
	}
	vdec_engine_stats st, st2;
	UNTIL(e, st, st.decode_calls >= slots + qcap);
	CHECK(!consume(f, &d, 0.5), @"kind %u delivered with every slot held", d.kind);
	CHECK(nheld == slots && st.decode_calls == slots + qcap, @"held %u decode_calls %u, want %u and %u", nheld, st.decode_calls,
	    slots, slots + qcap);
	settle(0.3);
	vdec_engine_stats_get(e, &st2);
	CHECK(st2.decode_calls == st.decode_calls, @"decode_calls moved from %u to %u while stalled", st.decode_calls, st2.decode_calls);
	for (unsigned i = 0; i < nheld; i++)
		release_slot(f, &held[i]);
	NSUInteger n = nheld;
	for (;;) {
		CHECK(consume(f, &d, 30), @"no resume after %lu frames", (unsigned long)n);
		if (d.kind == VDEC_FRAME_BARRIER)
			break;
		CHECK(d.kind == VDEC_FRAME_FRAME, @"kind %u", d.kind);
		release_slot(f, &d);
		n++;
	}
	CHECK(n == smp.count, @"%lu of %lu frames", (unsigned long)n, (unsigned long)smp.count);
	vdec_engine_close(e);
	fake_free(f);
}

/* Releases of a slot that is not held, out of range, with a stale generation or twice are ignored and counted; only the right
 * one frees the slot. A DISCONTINUITY keyframe is decoded after a drain. */
static void t_releases(AVURLAsset *a, NSArray<ClipSample *> *smp)
{
	Fake *f = fake_new(64, 2, slot_bytes_for(a, VDEC_OUT_420V));
	vdec_engine *e = start(f, 2, VDEC_OUT_420V, a);
	for (NSUInteger i = 0; i < 4; i++)
		submit(f, (smp[i].sync ? VDEC_REC_KEYFRAME : 0) | (i == 0 ? VDEC_REC_DISCONTINUITY : 0), i, smp[i], nil);
	submit(f, VDEC_REC_BARRIER, 100000, nil, nil);
	vdec_desc d[3];
	CHECK(consume(f, &d[0], 30) && consume(f, &d[1], 30), @"no first two frames");
	CHECK(!consume(f, &d[2], 0.3), @"a third frame with both slots held");
	vdec_desc bad = d[0];
	bad.gen++;
	release_slot(f, &bad);
	bad = d[0];
	bad.slot = 99;
	release_slot(f, &bad);
	CHECK(!consume(f, &d[2], 0.3), @"a wrong release freed a slot");
	release_slot(f, &d[0]);
	CHECK(consume(f, &d[2], 30), @"the right release freed nothing");
	release_slot(f, &d[0]);
	vdec_engine_stats st;
	UNTIL(e, st, st.bad_release == 3);
	CHECK(st.bad_release == 3, @"bad_release %u, want 3", st.bad_release);
	release_slot(f, &d[1]);
	release_slot(f, &d[2]);
	vdec_desc x;
	unsigned frames = 3;
	for (;;) {
		CHECK(consume(f, &x, 5), @"timeout");
		if (x.kind == VDEC_FRAME_BARRIER)
			break;
		CHECK(x.kind == VDEC_FRAME_FRAME, @"kind %u status %d", x.kind, x.status);
		release_slot(f, &x);
		frames++;
	}
	CHECK(frames == 4, @"%u frames, want 4 (a DISCONTINUITY frame was dropped)", frames);
	vdec_engine_close(e);
	fake_free(f);
}

/* Every VT callback sleeps, so a barrier that did not Wait would be published before the frames it must follow. FinishDelayedFrames
 * already waits for most callbacks, so only a fake VT could make this kill deterministic; the miss is a race of about 1e-10 over
 * the 5 repeats. Finish itself cannot be tested here: VT holds no frames back on this host, with or without temporal
 * processing, so every frame gets its callback without it. */
static void t_barrier(AVURLAsset *a, NSArray<ClipSample *> *smp)
{
	const NSUInteger n = 20;
	Fake *f = fake_new(64, 8, slot_bytes_for(a, VDEC_OUT_420V));
	submit(f, VDEC_REC_FORMAT, 0, nil, clip_avcc(a));
	setenv("DH_VDEC_TEST_CB_DELAY_US", "20000", 1);
	vdec_engine *e;
	CHECK(!start_ex(f, 8, VDEC_OUT_420V, &e), @"start");
	unsetenv("DH_VDEC_TEST_CB_DELAY_US");
	for (NSUInteger i = 0; i < n; i++)
		submit_sample(f, smp, i);
	submit(f, VDEC_REC_BARRIER, 100000, nil, nil);
	vdec_desc d;
	NSUInteger frames = 0;
	for (;;) {
		CHECK(consume(f, &d, 30), @"timeout after %lu frames", (unsigned long)frames);
		if (d.kind == VDEC_FRAME_BARRIER)
			break;
		frames++;
		release_slot(f, &d);
	}
	CHECK(frames == n, @"barrier came after %lu of %lu frames", (unsigned long)frames, (unsigned long)n);
	settle(0.3);
	CHECK(!consume(f, &d, 0.1), @"a frame after its barrier");
	vdec_engine_close(e);
	fake_free(f);
}

/* Record 0 missing, not FORMAT, or not an avcC: the start reports VDEC_E_INVAL at once and close() is still clean. */
static void t_start_errors(AVURLAsset *a, NSArray<ClipSample *> *smp)
{
	for (int k = 0; k < 3; k++) {
		Fake *f = fake_new(8, 4, slot_bytes_for(a, VDEC_OUT_420V));
		if (k == 1)
			submit_sample(f, smp, 0);
		if (k == 2)
			submit(f, VDEC_REC_FORMAT, 0, nil, [NSData dataWithBytes:"\1\2\3" length:3]);
		vdec_engine *e;
		int32_t st = start_ex(f, 4, VDEC_OUT_420V, &e);
		CHECK(st == VDEC_E_INVAL, @"case %d: start status %d", k, st);
		vdec_engine_close(e);
		fake_free(f);
	}
}

/* A thread that cannot start leaves no engine, no thread and no start report, whichever of the two it is. */
static void t_spawn_fail(AVURLAsset *a)
{
	for (int n = 1; n <= 2; n++) {
		Fake *f = fake_new(8, 4, slot_bytes_for(a, VDEC_OUT_420V));
		submit(f, VDEC_REC_FORMAT, 0, nil, clip_avcc(a));
		started_box b = { dispatch_semaphore_create(0), 0, 0 };
		vdec_io io = { (__bridge void *)f, f_pop, f_wake, f_publish, f_tail, f_pop_release, f_slot };
		vdec_engine_cfg cfg = { 4, f->slot_bytes, VDEC_OUT_420V, 0 };
		vdec_engine *e = NULL;
		vdec_engine_test_fail_spawn(n);
		CHECK(vdec_engine_create(&cfg, &io, on_started, &b, &e) == VDEC_E_PROVIDER && !e, @"thread %d: create succeeded", n);
		vdec_engine_test_fail_spawn(0);
		CHECK(dispatch_semaphore_wait(b.sem, dispatch_time(DISPATCH_TIME_NOW, 300 * NSEC_PER_MSEC)), @"thread %d: start hook ran", n);
		CHECK(!vdec_engine_live_threads() && !f->popped, @"thread %d: %d threads, record popped %u", n, vdec_engine_live_threads(), f->popped);
		fake_free(f);
	}
}

/* A slot smaller than one frame: every frame is dropped as unsupported, and nothing is written past the slot (the guard bytes
 * after the last slot are checked in fake_free, and ASan sees any overrun). */
static void t_small_slot(AVURLAsset *a, NSArray<ClipSample *> *smp)
{
	Fake *f = fake_new(64, 2, 4096);
	vdec_engine *e = start(f, 2, VDEC_OUT_420V, a);
	for (NSUInteger i = 0; i < 10; i++)
		submit_sample(f, smp, i);
	submit(f, VDEC_REC_BARRIER, 100000, nil, nil);
	vdec_desc d;
	unsigned dropped = 0;
	for (;;) {
		CHECK(consume(f, &d, 30), @"timeout after %u drops", dropped);
		if (d.kind == VDEC_FRAME_BARRIER)
			break;
		CHECK(d.kind == VDEC_FRAME_DROPPED && d.status == VDEC_E_UNSUPPORTED, @"kind %u status %d", d.kind, d.status);
		dropped++;
	}
	CHECK(dropped == 10, @"%u drops", dropped);
	vdec_engine_close(e);
	fake_free(f);
}

/* Callbacks that never return must not hold close() up: the drain gives up at 2 s and a background block invalidates the
 * session. The gate parks them, so no VT call blocks and the bound is 2 s plus scheduling slack. */
static double slow_close(AVURLAsset *a, NSArray<ClipSample *> *smp)
{
	Fake *f = fake_new(8, 4, slot_bytes_for(a, VDEC_OUT_420V));
	vdec_engine *e = start(f, 4, VDEC_OUT_420V, a);
	vdec_engine_test_hold(0);
	for (NSUInteger i = 0; i < 3; i++)
		submit_sample(f, smp, i);
	submit(f, VDEC_REC_BARRIER, 100000, nil, nil);
	settle(0.3);
	CFAbsoluteTime t0 = CFAbsoluteTimeGetCurrent();
	vdec_engine_close(e);
	double took = CFAbsoluteTimeGetCurrent() - t0;
	CHECK(vdec_engine_live_threads() == 0, @"threads alive");
	vdec_engine_test_release();
	CHECK(vdec_engine_wait_background(40), @"the drain block never ended");
	fake_free(f);
	return took;
}

/* Load only adds time, so the best of three attempts counts. A second wait in close() would take 4 s every time. */
static void t_slow_close(AVURLAsset *a, NSArray<ClipSample *> *smp)
{
	double best = slow_close(a, smp);
	for (int i = 0; i < 2 && best >= 3.5; i++)
		best = MIN(best, slow_close(a, smp));
	CHECK(best < 3.5, @"close took %.2f s at best with the callbacks parked", best);
}

/* close() while records are in flight, descriptors unread and slots held: it joins inside the bound, leaving no thread. */
static void t_close(AVURLAsset *a, NSArray<ClipSample *> *smp)
{
	for (int it = 0; it < 12; it++) {
		Fake *f = fake_new(8, 4, slot_bytes_for(a, VDEC_OUT_420V));
		if (it & 1)
			setenv("DH_VDEC_TEST_CB_DELAY_US", "5000", 1);
		vdec_engine *e = start(f, 4, VDEC_OUT_420V, a);
		unsetenv("DH_VDEC_TEST_CB_DELAY_US");
		for (NSUInteger i = 0; i < smp.count; i++)
			submit_sample(f, smp, i);
		submit(f, VDEC_REC_BARRIER, 100000, nil, nil);
		vdec_desc d;
		if (it % 3 == 0)
			consume(f, &d, 0.2);
		settle(0.005 * (it % 7));
		CFAbsoluteTime t0 = CFAbsoluteTimeGetCurrent();
		vdec_engine_close(e);
		double took = CFAbsoluteTimeGetCurrent() - t0;
		CHECK(took < 2.5, @"close took %.2f s", took);
		CHECK(vdec_engine_live_threads() == 0, @"%d threads alive after close", vdec_engine_live_threads());
		fake_free(f);
	}
}

static AVURLAsset *sibling(AVURLAsset *a, NSString *name)
{
	return [AVURLAsset URLAssetWithURL:[[a.URL URLByDeletingLastPathComponent] URLByAppendingPathComponent:name] options:nil];
}

/* Reads descriptors up to the BARRIER with the given token, releasing frames; returns them in order. */
static NSArray<NSValue *> *collect(Fake *f, uint64_t token)
{
	NSMutableArray *out = [NSMutableArray array];
	vdec_desc d;
	for (;;) {
		CHECK(consume(f, &d, 30), @"timeout after %lu descriptors", (unsigned long)out.count);
		[out addObject:[NSValue valueWithBytes:&d objCType:@encode(vdec_desc)]];
		if (d.kind == VDEC_FRAME_FRAME)
			release_slot(f, &d);
		if (d.kind == VDEC_FRAME_BARRIER && d.token == token)
			return out;
	}
}

static vdec_desc at(NSArray<NSValue *> *a, NSUInteger i)
{
	vdec_desc d;
	[a[i] getValue:&d];
	return d;
}

/* One sample is garbage: it is dropped with the VT status, and the all-intra frames after it still decode. */
static void t_corrupt(AVURLAsset *a0)
{
	AVURLAsset *a = sibling(a0, @"d.mov");
	NSArray<ClipSample *> *smp = clip_samples(a);
	Fake *f = fake_new(64, 8, slot_bytes_for(a, VDEC_OUT_420V));
	vdec_engine *e = start(f, 8, VDEC_OUT_420V, a);
	for (NSUInteger i = 0; i < smp.count; i++) {
		if (i == 5) {
			NSMutableData *bad = [NSMutableData dataWithLength:64];
			memset(bad.mutableBytes, 0xFF, 64);
			submit(f, VDEC_REC_KEYFRAME, i, smp[i], bad);
		} else {
			submit_sample(f, smp, i);
		}
	}
	submit(f, VDEC_REC_BARRIER, 100000, nil, nil);
	NSArray<NSValue *> *all = collect(f, 100000);
	unsigned frames = 0, dropped = 0;
	for (NSUInteger i = 0; i + 1 < all.count; i++) {
		vdec_desc d = at(all, i);
		if (d.kind == VDEC_FRAME_FRAME) {
			frames++;
		} else {
			dropped++;
			CHECK(d.kind == VDEC_FRAME_DROPPED && d.token == 5 && d.status == VDEC_E_PROVIDER && d.host_status != 0,
			    @"kind %u token %llu status %d host_status %d", d.kind, d.token, d.status, d.host_status);
		}
	}
	CHECK(dropped == 1 && frames == smp.count - 1, @"%u frames and %u dropped", frames, dropped);
	vdec_engine_close(e);
	fake_free(f);
}

/* END flushes like a barrier and reports as one with its own token; the session decodes on afterwards. */
static void t_end(AVURLAsset *a, NSArray<ClipSample *> *smp)
{
	Fake *f = fake_new(64, 8, slot_bytes_for(a, VDEC_OUT_420V));
	submit(f, VDEC_REC_FORMAT, 0, nil, clip_avcc(a));
	setenv("DH_VDEC_TEST_CB_DELAY_US", "20000", 1);
	vdec_engine *e;
	CHECK(!start_ex(f, 8, VDEC_OUT_420V, &e), @"start");
	unsetenv("DH_VDEC_TEST_CB_DELAY_US");
	for (NSUInteger i = 0; i < 10; i++)
		submit_sample(f, smp, i);
	submit(f, VDEC_REC_END, 777, nil, nil);
	for (NSUInteger i = 10; i < 15; i++)
		submit_sample(f, smp, i);
	submit(f, VDEC_REC_BARRIER, 100000, nil, nil);
	NSArray<NSValue *> *all = collect(f, 100000);
	CHECK(all.count == 17, @"%lu descriptors, want 17", (unsigned long)all.count);
	for (NSUInteger i = 0; i < 17; i++) {
		vdec_desc d = at(all, i);
		BOOL end = i == 10;
		CHECK(end ? (d.kind == VDEC_FRAME_BARRIER && d.token == 777) : (i < 16 ? d.kind == VDEC_FRAME_FRAME : d.kind == VDEC_FRAME_BARRIER),
		    @"descriptor %lu is kind %u token %llu", (unsigned long)i, d.kind, d.token);
	}
	vdec_engine_close(e);
	fake_free(f);
}

/* BARRIER|FORMAT and the other double actions are dropped as invalid, one record each, and nothing else is disturbed. */
static void t_bad_records(AVURLAsset *a, NSArray<ClipSample *> *smp)
{
	Fake *f = fake_new(64, 8, slot_bytes_for(a, VDEC_OUT_420V));
	vdec_engine *e = start(f, 8, VDEC_OUT_420V, a);
	NSData *avcc = clip_avcc(a);
	for (NSUInteger i = 0; i < 3; i++)
		submit_sample(f, smp, i);
	submit(f, VDEC_REC_BARRIER | VDEC_REC_FORMAT, 55, nil, avcc);
	submit(f, VDEC_REC_BARRIER | VDEC_REC_END, 56, nil, nil);
	submit(f, VDEC_REC_FORMAT | VDEC_REC_KEYFRAME, 57, nil, avcc);
	submit(f, VDEC_REC_END, 58, nil, [NSData dataWithBytes:"x" length:1]);
	submit(f, 0x100, 59, smp[3], nil);
	submit(f, VDEC_REC_FORMAT, 60, nil, [NSData dataWithBytes:"\1\2\3" length:3]);
	for (NSUInteger i = 3; i < 6; i++)
		submit_sample(f, smp, i);
	submit(f, VDEC_REC_BARRIER, 100000, nil, nil);
	NSArray<NSValue *> *all = collect(f, 100000);
	unsigned frames = 0, dropped = 0;
	for (NSUInteger i = 0; i + 1 < all.count; i++) {
		vdec_desc d = at(all, i);
		if (d.kind == VDEC_FRAME_FRAME) {
			frames++;
		} else {
			dropped++;
			CHECK(d.kind == VDEC_FRAME_DROPPED && d.status == VDEC_E_INVAL && d.token >= 55 && d.token <= 60 && (d.token < 60 || d.host_status != 0), @"token %llu kind %u status %d host %d",
			    d.token, d.kind, d.status, d.host_status);
		}
	}
	CHECK(frames == 6 && dropped == 6, @"%u frames and %u dropped", frames, dropped);
	vdec_engine_close(e);
	fake_free(f);
}

/* A poisoned ring ends in one terminal DROPPED descriptor, flagged as such and after every frame in flight; no more records are
 * read. A rejected record with token 0 is not mistaken for it. With slow callbacks a terminal that skipped the drain would
 * come out before the last frames. */
static void t_poison(AVURLAsset *a, NSArray<ClipSample *> *smp)
{
	Fake *f = fake_new(64, 8, slot_bytes_for(a, VDEC_OUT_420V));
	submit(f, VDEC_REC_FORMAT, 0, nil, clip_avcc(a));
	setenv("DH_VDEC_TEST_CB_DELAY_US", "20000", 1);
	vdec_engine *e;
	CHECK(!start_ex(f, 8, VDEC_OUT_420V, &e), @"start");
	unsetenv("DH_VDEC_TEST_CB_DELAY_US");
	submit(f, VDEC_REC_BARRIER | VDEC_REC_END, 0, nil, nil);
	for (NSUInteger i = 0; i < 12; i++)
		submit_sample(f, smp, i);
	submit(f, POISON, 0, nil, nil);
	for (NSUInteger i = 12; i < 16; i++)
		submit_sample(f, smp, i);
	submit(f, VDEC_REC_BARRIER, 100000, nil, nil);
	NSMutableArray<NSValue *> *all = [NSMutableArray array];
	vdec_desc d;
	while (consume(f, &d, 30)) {
		[all addObject:[NSValue valueWithBytes:&d objCType:@encode(vdec_desc)]];
		if (d.kind == VDEC_FRAME_FRAME)
			release_slot(f, &d);
		if (d.flags & VDEC_FF_TERMINAL)
			break;
	}
	CHECK(!consume(f, &d, 0.3), @"a descriptor after the terminal");
	CHECK(all.count == 14, @"%lu descriptors, want 1 rejection + 12 frames + 1 terminal", (unsigned long)all.count);
	vdec_desc first = at(all, 0), last = at(all, 13);
	CHECK(first.kind == VDEC_FRAME_DROPPED && first.status == VDEC_E_INVAL && !(first.flags & VDEC_FF_TERMINAL), @"the token-0 rejection looks terminal");
	CHECK(last.kind == VDEC_FRAME_DROPPED && last.status == VDEC_E_INVAL && (last.flags & VDEC_FF_TERMINAL), @"the last descriptor is kind %u flags %u", last.kind, last.flags);
	for (NSUInteger i = 1; i < 13; i++)
		CHECK(at(all, i).kind == VDEC_FRAME_FRAME, @"descriptor %lu is not a frame, so the terminal came before the frames in flight", (unsigned long)i);
	CHECK(f->popped == 15, @"%u records read, want 15", f->popped);
	vdec_engine_stats st;
	UNTIL(e, st, st.inflight == 0);
	CHECK(st.inflight == 0, @"inflight %u after every descriptor, terminal included, was consumed", st.inflight);
	vdec_engine_close(e);
	fake_free(f);
}

/* A poisoned record 0 is a start error, not a FORMAT record read from an unset struct. */
static void t_poison_start(AVURLAsset *a)
{
	Fake *f = fake_new(8, 4, slot_bytes_for(a, VDEC_OUT_420V));
	submit(f, POISON, 0, nil, clip_avcc(a));
	vdec_engine *e;
	int32_t st = start_ex(f, 4, VDEC_OUT_420V, &e);
	CHECK(st == VDEC_E_INVAL, @"start status %d with a poisoned record 0", st);
	vdec_engine_close(e);
	fake_free(f);
}

/* A drain that times out leaves late callbacks behind. The gate parks every callback after the first, so exactly one frame is
 * delivered, the other four are in flight when the drain gives up, and DecodeFrame never blocks. Each of the four must come out
 * once, as DROPPED/PROVIDER, in submission order after that frame, then the marker (mode 0 the poison terminal, 1 a BARRIER, 2 an
 * END), then for 1 and 2 a record after it. Releasing the gate with the engine still open must then add nothing, and credits
 * return to 0. The table hands out slots from the top, so the held frames sit in descending slots whatever the first frame's
 * callback frees: table order is never submission order here. */
static void t_abandon(AVURLAsset *a, NSArray<ClipSample *> *smp, int mode)
{
	Fake *f = fake_new(64, 8, slot_bytes_for(a, VDEC_OUT_420V));
	vdec_engine *e = start(f, 8, VDEC_OUT_420V, a);
	vdec_engine_test_hold(1);
	for (NSUInteger i = 0; i < 5; i++)
		submit(f, smp[i].sync ? VDEC_REC_KEYFRAME : 0, 10 + i, smp[i], nil);
	submit(f, mode == 0 ? POISON : mode == 1 ? VDEC_REC_BARRIER : VDEC_REC_END, mode == 0 ? 0 : 500, nil, nil);
	if (mode)
		submit(f, 0, 20, smp[5], nil); /* after the marker, on a dead engine */
	const NSUInteger want = mode ? 7 : 6;
	NSMutableArray<NSValue *> *all = [NSMutableArray array];
	vdec_desc d;
	while (all.count < want && consume(f, &d, 30))
		[all addObject:[NSValue valueWithBytes:&d objCType:@encode(vdec_desc)]];
	CHECK(all.count == want, @"mode %d: %lu descriptors, want %lu", mode, (unsigned long)all.count, (unsigned long)want);
	CHECK(!consume(f, &d, 0.5), @"mode %d: a descriptor beyond the %lu expected (kind %u token %llu)", mode, (unsigned long)want,
	    d.kind, d.token);
	d = at(all, 0);
	CHECK(d.kind == VDEC_FRAME_FRAME, @"mode %d: descriptor 0 is kind %u", mode, d.kind);
	uint64_t prev = 0;
	for (NSUInteger i = 1; i < 5; i++) {
		d = at(all, i);
		CHECK(d.kind == VDEC_FRAME_DROPPED && d.status == VDEC_E_PROVIDER && d.token >= 10 && d.token < 15 && d.token > prev,
		    @"mode %d: descriptor %lu kind %u status %d token %llu after %llu", mode, (unsigned long)i, d.kind, d.status, d.token, prev);
		prev = d.token;
	}
	vdec_engine_stats st;
	vdec_engine_stats_get(e, &st);
	CHECK(st.drain_timeouts == 1 && st.cb_calls == 1 && st.decode_calls == 5, @"mode %d: %u timeouts, %u callbacks, %u decodes", mode,
	    st.drain_timeouts, st.cb_calls, st.decode_calls);
	d = at(all, 5);
	if (mode == 0) {
		CHECK(d.kind == VDEC_FRAME_DROPPED && d.status == VDEC_E_INVAL && (d.flags & VDEC_FF_TERMINAL), @"terminal is kind %u flags %u",
		    d.kind, d.flags);
	} else {
		CHECK(d.kind == VDEC_FRAME_BARRIER && d.token == 500, @"descriptor 5 is kind %u token %llu, want the marker", d.kind, d.token);
		d = at(all, 6);
		CHECK(d.kind == VDEC_FRAME_DROPPED && d.token == 20 && d.status == VDEC_E_PROVIDER, @"after the marker: kind %u token %llu status %d",
		    d.kind, d.token, d.status);
	}
	vdec_engine_test_release();
	CHECK(vdec_engine_wait_background(40), @"the drain block never ended");
	CHECK(!consume(f, &d, 0.5), @"mode %d: a late callback published kind %u token %llu", mode, d.kind, d.token);
	vdec_engine_stats_get(e, &st);
	CHECK(st.cb_calls == 1 && st.inflight == 0, @"mode %d: %u callbacks and inflight %u after the release", mode, st.cb_calls, st.inflight);
	vdec_engine_close(e);
	fake_free(f);
}

/* A DISCONTINUITY record is decoded only after everything before it has been delivered by VT (every callback has run). */
static void t_discontinuity(AVURLAsset *a0)
{
	AVURLAsset *a = sibling(a0, @"d.mov");
	NSArray<ClipSample *> *smp = clip_samples(a);
	Fake *f = fake_new(64, 8, slot_bytes_for(a, VDEC_OUT_420V));
	submit(f, VDEC_REC_FORMAT, 0, nil, clip_avcc(a));
	setenv("DH_VDEC_TEST_CB_DELAY_US", "20000", 1);
	vdec_engine *e;
	CHECK(!start_ex(f, 8, VDEC_OUT_420V, &e), @"start");
	unsetenv("DH_VDEC_TEST_CB_DELAY_US");
	for (NSUInteger i = 0; i < 12; i++)
		submit(f, VDEC_REC_KEYFRAME | (i == 10 ? VDEC_REC_DISCONTINUITY : 0), i, smp[i], nil);
	vdec_engine_stats st;
	do {
		vdec_engine_stats_get(e, &st);
		usleep(500);
	} while (st.decode_calls < 11);
	vdec_engine_stats_get(e, &st);
	CHECK(st.cb_calls >= 10, @"the discontinuity frame was decoded with %u of 10 earlier callbacks done", st.cb_calls);
	submit(f, VDEC_REC_BARRIER, 100000, nil, nil);
	CHECK(collect(f, 100000).count == 13, @"descriptors");
	vdec_engine_close(e);
	fake_free(f);
}

/* a then another clip: b is accepted by the session, c (size) and e (colour tags) get a new one; every frame arrives, and the
 * colour codes of each frame are those of its own clip. */
static void t_formats(AVURLAsset *a, NSArray<ClipSample *> *smp)
{
	struct { NSString *name; unsigned acc, rec; uint32_t cicp[3]; } cases[] = {
		{ @"b.mov", 1, 0, { 6, 1, 6 } }, { @"c.mov", 0, 1, { 6, 1, 6 } }, { @"e.mov", 0, 1, { 1, 1, 1 } } };
	for (int k = 0; k < 3; k++) {
		AVURLAsset *o = sibling(a, cases[k].name);
		NSArray<ClipSample *> *os = clip_samples(o);
		Fake *f = fake_new(64, 8, slot_bytes_for(a, VDEC_OUT_420V));
		vdec_engine *e = start(f, 8, VDEC_OUT_420V, a);
		for (NSUInteger i = 0; i < smp.count; i++)
			submit_sample(f, smp, i);
		submit(f, VDEC_REC_FORMAT, 0, nil, clip_avcc(o));
		for (NSUInteger i = 0; i < os.count; i++)
			submit(f, os[i].sync ? VDEC_REC_KEYFRAME : 0, 1000 + i, os[i], nil);
		submit(f, VDEC_REC_BARRIER, 100000, nil, nil);
		NSArray<NSValue *> *all = collect(f, 100000);
		CHECK(all.count == smp.count + os.count + 1, @"%@: %lu descriptors", cases[k].name, (unsigned long)all.count);
		for (NSUInteger i = 0; i + 1 < all.count; i++) {
			vdec_desc d = at(all, i);
			CHECK(d.kind == VDEC_FRAME_FRAME && !d.status && !d.host_status, @"%@: token %llu kind %u status %d", cases[k].name, d.token,
			    d.kind, d.status);
			const uint32_t *want = d.token >= 1000 ? cases[k].cicp : (const uint32_t[]){ 6, 1, 6 };
			CHECK(d.cicp[0] == want[0] && d.cicp[1] == want[1] && d.cicp[2] == want[2], @"%@: token %llu has cicp %u-%u-%u",
			    cases[k].name, d.token, d.cicp[0], d.cicp[1], d.cicp[2]);
		}
		vdec_engine_stats st;
		vdec_engine_stats_get(e, &st);
		CHECK(st.fmt_accepted == cases[k].acc && st.fmt_recreated == cases[k].rec, @"%@: accepted %u recreated %u", cases[k].name,
		    st.fmt_accepted, st.fmt_recreated);
		vdec_engine_close(e);
		fake_free(f);
	}
}

/* ResetDecoderBeforeDecoding on a P-frame discards the references: every frame up to the next keyframe is dropped with VT's
 * status, and decoding recovers there. */
static void t_reset(AVURLAsset *a0)
{
	AVURLAsset *a = sibling(a0, @"k10.mov");
	NSArray<ClipSample *> *smp = clip_samples(a);
	NSUInteger next = 6;
	while (next < smp.count && !smp[next].sync)
		next++;
	CHECK(next < smp.count && !smp[5].sync, @"k10.mov has no keyframe after sample 5");
	Fake *f = fake_new(64, 8, slot_bytes_for(a, VDEC_OUT_420V));
	vdec_engine *e = start(f, 8, VDEC_OUT_420V, a);
	for (NSUInteger i = 0; i < smp.count; i++)
		submit(f, (smp[i].sync ? VDEC_REC_KEYFRAME : 0) | (i == 5 ? VDEC_REC_DISCONTINUITY : 0), i, smp[i], nil);
	submit(f, VDEC_REC_BARRIER, 100000, nil, nil);
	NSArray<NSValue *> *all = collect(f, 100000);
	CHECK(all.count == smp.count + 1, @"%lu descriptors", (unsigned long)all.count);
	for (NSUInteger i = 0; i + 1 < all.count; i++) {
		vdec_desc d = at(all, i);
		BOOL gone = d.token >= 5 && d.token < next;
		CHECK(gone ? (d.kind == VDEC_FRAME_DROPPED && d.host_status != 0) : (d.kind == VDEC_FRAME_FRAME && !d.host_status),
		    @"token %llu: kind %u host_status %d (frames 5 to %lu should be dropped)", d.token, d.kind, d.host_status, (unsigned long)next - 1);
	}
	vdec_engine_close(e);
	fake_free(f);
}

/* A failed session replacement drops the format record, stops decoding, and gives back everything it held (the leaks step sees
 * a missed release). */
static void t_recreate_fail(AVURLAsset *a, NSArray<ClipSample *> *smp)
{
	AVURLAsset *c = sibling(a, @"c.mov");
	Fake *f = fake_new(64, 8, slot_bytes_for(a, VDEC_OUT_420V));
	submit(f, VDEC_REC_FORMAT, 0, nil, clip_avcc(a));
	setenv("DH_VDEC_TEST_FAIL_RECREATE", "1", 1);
	vdec_engine *e;
	CHECK(!start_ex(f, 8, VDEC_OUT_420V, &e), @"start");
	unsetenv("DH_VDEC_TEST_FAIL_RECREATE");
	for (NSUInteger i = 0; i < 4; i++)
		submit_sample(f, smp, i);
	submit(f, VDEC_REC_FORMAT, 70, nil, clip_avcc(c));
	submit_sample(f, smp, 4);
	submit(f, VDEC_REC_BARRIER, 100000, nil, nil);
	NSArray<NSValue *> *all = collect(f, 100000);
	CHECK(all.count == 4 + 1 + 1 + 1, @"%lu descriptors", (unsigned long)all.count);
	vdec_desc d = at(all, 4);
	CHECK(d.kind == VDEC_FRAME_DROPPED && d.token == 70 && d.status == VDEC_E_PROVIDER && d.host_status != 0, @"the format record: kind %u token %llu status %d host %d", d.kind, d.token, d.status, d.host_status);
	d = at(all, 5);
	CHECK(d.kind == VDEC_FRAME_DROPPED && d.token == 4 && d.status == VDEC_E_PROVIDER, @"a frame after the failure: kind %u status %d", d.kind, d.status);
	vdec_engine_close(e);
	fake_free(f);
}

/* close() while a format change that needs a new session is in progress, at varying moments. */
static void t_format_race(AVURLAsset *a, NSArray<ClipSample *> *smp)
{
	AVURLAsset *c = sibling(a, @"c.mov");
	NSArray<ClipSample *> *cs = clip_samples(c);
	for (int it = 0; it < 20; it++) {
		Fake *f = fake_new(8, 4, slot_bytes_for(a, VDEC_OUT_420V));
		vdec_engine *e = start(f, 4, VDEC_OUT_420V, a);
		for (NSUInteger i = 0; i < 20; i++)
			submit_sample(f, smp, i);
		submit(f, VDEC_REC_FORMAT, 0, nil, clip_avcc(c));
		for (NSUInteger i = 0; i < 20; i++)
			submit_sample(f, cs, i);
		vdec_desc d;
		if (it % 2)
			consume(f, &d, 0.1);
		settle(0.004 * it);
		CFAbsoluteTime t0 = CFAbsoluteTimeGetCurrent();
		vdec_engine_close(e);
		CHECK(CFAbsoluteTimeGetCurrent() - t0 < 2.5, @"close took too long");
		CHECK(vdec_engine_live_threads() == 0, @"threads alive");
		fake_free(f);
	}
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		if (argc == 4 && !strcmp(argv[1], "equiv")) {
			vdec_out_fmt fmt = !strcmp(argv[2], "420v") ? VDEC_OUT_420V : !strcmp(argv[2], "420f") ? VDEC_OUT_420F : VDEC_OUT_BGRA;
			if (strcmp(argv[2], "420v") && strcmp(argv[2], "420f") && strcmp(argv[2], "BGRA"))
				die(@"unknown format");
			equiv(fmt, @(argv[3]));
			return 0;
		}
		if (argc >= 5 && !strcmp(argv[1], "splice")) {
			NSMutableArray *paths = [NSMutableArray array];
			for (int i = 3; i < argc; i++)
				[paths addObject:@(argv[i])];
			if (strcmp(argv[2], "420v") && strcmp(argv[2], "420f") && strcmp(argv[2], "BGRA"))
				die(@"unknown format");
			splice(!strcmp(argv[2], "420v") ? VDEC_OUT_420V : !strcmp(argv[2], "420f") ? VDEC_OUT_420F : VDEC_OUT_BGRA, paths);
			return 0;
		}
		if (argc != 3 || strcmp(argv[1], "self"))
			die(@"usage: vdec_engine_test equiv|splice 420v|420f|BGRA <clip>... | self <clip>");
		AVURLAsset *a = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@(argv[2])] options:nil];
		NSArray<ClipSample *> *smp = clip_samples(a);
		t_flushes(a);
		t_stall(a, smp);
		for (int i = 0; i < 5; i++)
			t_barrier(a, smp);
		t_start_errors(a, smp);
		t_releases(a, smp);
		t_small_slot(a, smp);
		t_spawn_fail(a);
		t_corrupt(a);
		t_end(a, smp);
		t_bad_records(a, smp);
		t_poison(a, smp);
		t_poison_start(a);
		for (int m = 0; m < 3; m++)
			t_abandon(a, smp, m);
		t_discontinuity(a);
		t_reset(a);
		t_recreate_fail(a, smp);
		t_formats(a, smp);
		t_format_race(a, smp);
		t_close(a, smp);
		t_slow_close(a, smp);
		puts("vdec_engine_test OK");
	}
	return 0;
}
