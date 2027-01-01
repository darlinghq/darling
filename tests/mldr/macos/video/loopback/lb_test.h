/* SPDX-License-Identifier: GPL-3.0-only */
/* Helpers of the loopback tests: a session on a V0 clip, the same frame line as the V2 tools, drain loops. */
#ifndef LB_TEST_H
#define LB_TEST_H

#import <AVFoundation/AVFoundation.h>
#include <stdatomic.h>
#include "../v2/clip_samples.h"
#include "dh_vdec_loopback.h"

static inline void lbdie(NSString *m)
{
	fprintf(stderr, "loopback_test: %s\n", m.UTF8String);
	exit(1);
}

#define CHECK(c, ...) \
	do { \
		if (!(c)) \
			lbdie([NSString stringWithFormat:@"%s:%d: %s: %@", __FILE__, __LINE__, #c, [NSString stringWithFormat:__VA_ARGS__]]); \
	} while (0)

typedef struct {
	uint32_t conn, s, fmt, ring, slots;
	__unsafe_unretained AVURLAsset *asset;
	__unsafe_unretained NSArray<ClipSample *> *smp;
} LT;

static inline uint32_t lt_fmt(const char *n)
{
	return !strcmp(n, "420v") ? DH_VPIX_420V : !strcmp(n, "420f") ? DH_VPIX_420F : DH_VPIX_BGRA;
}

static inline int32_t lt_create(LT *t, uint32_t *out)
{
	CGSize sz = clip_track(t->asset).naturalSize;
	dh_vdec_desc d = { DH_VCODEC_AVC1, (uint32_t)sz.width, (uint32_t)sz.height, t->fmt, 0, t->ring, t->slots };
	NSData *avcc = clip_avcc(t->asset);
	return dh_vdec_create(t->conn, &d, avcc.bytes, (uint32_t)avcc.length, out);
}

static inline void lt_open(LT *t, AVURLAsset *a, NSArray<ClipSample *> *smp, uint32_t fmt, uint32_t ring, uint32_t slots)
{
	uint32_t pv, pm;
	*t = (LT){ 0, 0, fmt, ring, slots, a, smp };
	CHECK(!dh_connect(DH_API_VERSION, DH_OFFSCREEN, &t->conn, &pv, &pm), @"connect");
	int32_t e = lt_create(t, &t->s);
	CHECK(!e, @"create %d", e);
}

static inline int32_t lt_submit(LT *t, NSUInteger i, uint32_t flags_extra, uint32_t to_us)
{
	ClipSample *c = t->smp[i];
	dh_vdec_record r = { (uint32_t)c.data.length, (c.sync ? DH_VREC_KEYFRAME : 0) | flags_extra };
	dh_set_u64(&r.pts_lo, &r.pts_hi, (uint64_t)c.pts.value);
	dh_set_u64(&r.dts_lo, &r.dts_hi, (uint64_t)c.dts.value);
	r.timescale = (uint32_t)c.pts.timescale;
	dh_set_u64(&r.token_lo, &r.token_hi, i);
	return dh_vdec_submit(t->conn, t->s, &r, c.data.bytes, (uint32_t)c.data.length, to_us);
}

static inline uint64_t lt_fnv(uint64_t h, const uint8_t *p, size_t n)
{
	for (size_t i = 0; i < n; i++) {
		h ^= p[i];
		h *= 0x100000001b3ULL;
	}
	return h;
}

static inline uint64_t lt_gcd(uint64_t a, uint64_t b)
{
	while (b) {
		uint64_t x = a % b;
		a = b;
		b = x;
	}
	return a;
}

/* Copies the held slot out at a padded, poisoned stride (so a hash that reads padding would differ), releases it, and returns
 * vref_nv12's line for the frame. */
static inline NSString *lt_take(LT *t, const dh_vdec_frame *f)
{
	dh_plane_layout lay = { f->n_planes };
	size_t total = 0, row[3];
	for (uint32_t p = 0; p < f->n_planes; p++) {
		row[p] = f->n_planes == 1 ? (size_t)f->w * 4 : p ? ((size_t)f->w + 1) / 2 * 2 : f->w;
		lay.dst_offset[p] = (uint32_t)total;
		lay.bytes_per_row[p] = (uint32_t)row[p] + 32;
		total += (size_t)lay.bytes_per_row[p] * f->plane_height[p];
	}
	uint8_t *buf = malloc(total);
	memset(buf, 0xA5, total);
	int32_t e = dh_vdec_copy_frame(t->conn, t->s, f->slot, buf, (uint32_t)total, &lay);
	CHECK(!e, @"copy_frame %d", e);
	uint64_t h = 0xcbf29ce484222325ULL;
	for (uint32_t p = 0; p < f->n_planes; p++)
		for (uint32_t y = 0; y < f->plane_height[p]; y++)
			h = lt_fnv(h, buf + lay.dst_offset[p] + (size_t)y * lay.bytes_per_row[p], row[p]);
	free(buf);
	uint64_t pts = dh_u64(f->pts_lo, f->pts_hi), g = lt_gcd(pts, f->timescale);
	g = g ? g : 1;
	uint32_t be = CFSwapInt32HostToBig(f->pixel_format);
	return [NSString stringWithFormat:@"%llu %llu/%u %u %u %.4s %u-%u-%u %016llx", (unsigned long long)dh_u64(f->token_lo, f->token_hi),
	    (unsigned long long)(pts / g), f->timescale / (uint32_t)g, f->w, f->h, (const char *)&be, f->cicp_primaries,
	    f->cicp_transfer, f->cicp_matrix, (unsigned long long)h];
}

/* Until `want` frame lines are in out, or a BARRIER with `stop_token` (when stop_barrier). Returns the barrier's position in the
 * order of all descriptors seen (frames and the barrier), or -1. */
static inline int lt_drain(LT *t, NSMutableArray<NSString *> *out, NSUInteger want, int stop_barrier, uint64_t stop_token,
    uint32_t ms_each)
{
	int seen = 0;
	for (;;) {
		dh_vdec_frame f;
		int32_t e = dh_vdec_next(t->conn, t->s, &f, ms_each * 1000u);
		if (e == DH_E_TIMEOUT)
			return -1;
		CHECK(!e, @"next %d", e);
		if (f.kind == DH_VFRAME_FRAME) {
			[out addObject:lt_take(t, &f)];
			seen++;
		} else if (f.kind == DH_VFRAME_BARRIER) {
			if (stop_barrier && dh_u64(f.token_lo, f.token_hi) == stop_token)
				return seen;
			CHECK(0, @"unexpected barrier");
		} else {
			CHECK(0, @"descriptor kind %u status %d", f.kind, f.status);
		}
		if (!stop_barrier && out.count >= want)
			return seen;
	}
}

static inline NSArray<NSString *> *lt_sort(NSArray<NSString *> *in)
{
	return [in sortedArrayUsingComparator:^NSComparisonResult(NSString *x, NSString *y) {
		long long xn = 0, xd = 1, yn = 0, yd = 1;
		CHECK(sscanf([x componentsSeparatedByString:@" "][1].UTF8String, "%lld/%lld", &xn, &xd) == 2 &&
		    sscanf([y componentsSeparatedByString:@" "][1].UTF8String, "%lld/%lld", &yn, &yd) == 2, @"bad pts");
		__int128 l = (__int128)xn * yd, r = (__int128)yn * xd;
		return l < r ? NSOrderedAscending : l > r ? NSOrderedDescending : NSOrderedSame;
	}];
}

/* At the end of a suite: every session ever allocated is freed again, the failed creates too. Returns how many there were. */
static inline unsigned lt_all_freed(void)
{
	unsigned created, freed;
	dh_lb_session_counts(&created, &freed);
	CHECK(created && created == freed, @"%u sessions created, %u freed", created, freed);
	return freed;
}

/* Fills the bitstream ring with records the engine rejects until it is stably full: the engine keeps consuming for a moment after
 * the first DH_E_TIMEOUT, so a second one 300 ms later is the one that counts. Nobody drains, so the credit then stalls the engine. */
static inline void lt_fill_ring(LT *t)
{
	static uint8_t pad[20000];
	dh_vdec_record r = { sizeof pad, 0x8000 };
	for (int tries = 0; tries < 200; tries++) {
		int32_t e = dh_vdec_submit(t->conn, t->s, &r, pad, sizeof pad, 0);
		if (e == DH_E_TIMEOUT) {
			usleep(300000);
			if (dh_vdec_submit(t->conn, t->s, &r, pad, sizeof pad, 0) == DH_E_TIMEOUT)
				return;
		} else {
			CHECK(!e, @"submit %d", e);
		}
	}
	CHECK(0, @"the ring never filled");
}

#endif
