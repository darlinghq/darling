/* SPDX-License-Identifier: GPL-3.0-only */
/* The vdec engine against an in-process fake transport (no rings). One mode:
 *   vdec_engine_test equiv 420v|420f|BGRA <clip>  frames through the engine, printed in vref_nv12's line format, descriptor order
 */

#import <AVFoundation/AVFoundation.h>

#include "clip_samples.h"
#include "vdec_engine.h"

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
	*r = (vdec_rec){ f->cur.flags, f->cur.token, f->cur.pts, f->cur.dts, f->cur.data.bytes, f->cur.data.length };
	[f->c unlock];
	return 1;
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

/* Planes at 64-byte rows, as the engine lays them out, rounded up to 16 KiB. */
static uint32_t slot_bytes_for(AVURLAsset *a, vdec_out_fmt fmt)
{
	CGSize sz = clip_track(a).naturalSize;
	size_t w = (size_t)sz.width, h = (size_t)sz.height;
	size_t n = fmt == VDEC_OUT_BGRA ? ((w * 4 + 63) & ~63) * h
	                                : ((w + 63) & ~63) * h + ((((w + 1) / 2) * 2 + 63) & ~63) * ((h + 1) / 2);
	return (uint32_t)((n + 16383) & ~(size_t)16383);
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
		CHECK(consume(f, &d, 10), @"timeout after %lu frames", (unsigned long)n);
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
		die(@"usage: vdec_engine_test equiv 420v|420f|BGRA <clip>");
	}
	return 0;
}
