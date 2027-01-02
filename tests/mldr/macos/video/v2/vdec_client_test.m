/* SPDX-License-Identifier: GPL-3.0-only */
/* End-to-end test of client/dh_client_vdec.c against the shipped dh-provider started by dh-run:
 *   vdec_client_test dump CLIP OUT             dumps dimensions, avcC and samples outside dh-run
 *   vdec_client_test run A A420V A420F ABGRA C C420V C420F CBGRA */
#import <Foundation/Foundation.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "clip_samples.h"
#include "darlinghost_host.h"
#include "dh_vdec_proto.h"

#define CHECK(c, ...) \
	do { \
		if (!(c)) { \
			fprintf(stderr, "vdec_client_test: %s:%d: %s: %s\n", __FILE__, __LINE__, #c, \
			        [NSString stringWithFormat:__VA_ARGS__].UTF8String); \
			exit(1); \
		} \
	} while (0)

typedef struct { uint32_t w, h; NSData *avcc; NSArray<ClipSample *> *samples; } ClipData;
typedef struct { uint32_t conn, sess; } DestroyArgs;

static void dump_clip(const char *clip, const char *out)
{
	AVURLAsset *a = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@(clip)] options:nil];
	CGSize sz = clip_track(a).naturalSize;
	NSData *avcc = clip_avcc(a);
	NSArray<ClipSample *> *smp = clip_samples(a);
	NSMutableData *o = [NSMutableData data];
	uint32_t hdr[4] = { (uint32_t)sz.width, (uint32_t)sz.height, (uint32_t)avcc.length, (uint32_t)smp.count };
	[o appendBytes:hdr length:sizeof hdr];
	[o appendData:avcc];
	for (ClipSample *s in smp) {
		struct { int64_t pv, dv; int32_t pt, dt; uint32_t sync, len; } r = {
			s.pts.value, s.dts.value, s.pts.timescale, s.dts.timescale, s.sync, (uint32_t)s.data.length
		};
		[o appendBytes:&r length:sizeof r];
		[o appendData:s.data];
	}
	CHECK([o writeToFile:@(out) atomically:NO], @"write %s", out);
}

static ClipData load_clip(const char *path)
{
	NSData *d = [NSData dataWithContentsOfFile:@(path)];
	CHECK(d != nil && d.length >= 16, @"load %s", path);
	const uint8_t *p = d.bytes;
	uint32_t hdr[4];
	memcpy(hdr, p, sizeof hdr);
	ClipData out = { hdr[0], hdr[1], nil, nil };
	size_t at = sizeof hdr;
	CHECK(at + hdr[2] <= d.length, @"truncated avcC in %s", path);
	out.avcc = [NSData dataWithBytes:p + at length:hdr[2]];
	at += hdr[2];
	NSMutableArray *smp = [NSMutableArray arrayWithCapacity:hdr[3]];
	for (uint32_t i = 0; i < hdr[3]; i++) {
		struct { int64_t pv, dv; int32_t pt, dt; uint32_t sync, len; } r;
		CHECK(at + sizeof r <= d.length, @"truncated sample header in %s", path);
		memcpy(&r, p + at, sizeof r);
		at += sizeof r;
		CHECK(at + r.len <= d.length, @"truncated sample payload in %s", path);
		ClipSample *s = [ClipSample new];
		s.pts = CMTimeMake(r.pv, r.pt);
		s.dts = CMTimeMake(r.dv, r.dt);
		s.sync = r.sync;
		s.data = [NSData dataWithBytes:p + at length:r.len];
		at += r.len;
		[smp addObject:s];
	}
	out.samples = smp;
	return out;
}

static NSMutableDictionary<NSString *, NSString *> *load_ref(const char *path, uint32_t want_count)
{
	NSString *txt = [NSString stringWithContentsOfFile:@(path) encoding:NSUTF8StringEncoding error:NULL];
	CHECK(txt != nil, @"read ref %s", path);
	NSMutableDictionary *m = [NSMutableDictionary dictionary];
	for (NSString *l in [txt componentsSeparatedByString:@"\n"])
		if (l.length)
			m[[l componentsSeparatedByString:@" "][0]] = l;
	CHECK(m.count == want_count, @"ref %s has %lu lines, want %u", path, (unsigned long)m.count, want_count);
	return m;
}

static uint64_t gcd64(uint64_t a, uint64_t b)
{
	while (b) { uint64_t t = a % b; a = b; b = t; }
	return a ? a : 1;
}

static NSString *hash_frame(const dh_vdec_frame *f, const uint8_t *buf, const dh_plane_layout *lay, NSString **key)
{
	uint64_t h = 0xcbf29ce484222325ULL, v = dh_u64(f->pts_lo, f->pts_hi), d = gcd64(v, f->timescale);
	for (uint32_t p = 0; p < f->n_planes; p++) {
		size_t row = f->n_planes == 1 ? (size_t)f->w * 4 : (p ? ((size_t)f->w + 1) / 2 * 2 : (size_t)f->w);
		for (uint32_t y = 0; y < f->plane_height[p]; y++)
			for (size_t x = 0; x < row; x++)
				h = (h ^ buf[lay->dst_offset[p] + (size_t)y * lay->bytes_per_row[p] + x]) * 0x100000001b3ULL;
	}
	uint32_t be = CFSwapInt32HostToBig(f->pixel_format);
	*key = [NSString stringWithFormat:@"%llu/%u", (unsigned long long)(v / d), (unsigned)(f->timescale / d)];
	return [NSString stringWithFormat:@"%@ %u %u %.4s %u-%u-%u %016llx", *key, f->w, f->h, (const char *)&be,
	                                  f->cicp_primaries, f->cicp_transfer, f->cicp_matrix, (unsigned long long)h];
}

static void fill_layout(const dh_vdec_frame *f, dh_plane_layout *lay, uint32_t *total)
{
	memset(lay, 0, sizeof *lay);
	lay->n_planes = f->n_planes;
	uint32_t off = 0;
	for (uint32_t p = 0; p < f->n_planes; p++) {
		uint32_t row = f->n_planes == 1 ? f->w * 4 : (p ? ((f->w + 1) / 2) * 2 : f->w);
		lay->dst_offset[p] = off;
		lay->bytes_per_row[p] = row + 16; /* deliberate padding verifies row-by-row copy */
		off += lay->bytes_per_row[p] * f->plane_height[p];
	}
	*total = off;
}

static void consume_frame(uint32_t conn, uint32_t sess, const dh_vdec_frame *f, NSMutableDictionary * __strong want[2], int *checked_errs)
{
	CHECK(f->kind == DH_VFRAME_FRAME, @"unexpected kind %u status %d flags %x", f->kind, f->status, f->flags);
	uint32_t seg = dh_u64(f->token_lo, f->token_hi) >= 1000u ? 1 : 0;
	dh_plane_layout lay;
	uint32_t bytes = 0;
	fill_layout(f, &lay, &bytes);
	uint8_t *buf = malloc(bytes);
	CHECK(buf != NULL, @"malloc");
	if (!*checked_errs) {
		dh_plane_layout bad = lay;
		bad.n_planes = f->n_planes + 1;
		CHECK(dh_vdec_copy_frame(conn, sess, f->slot, buf, bytes, &bad) == DH_E_INVAL, @"bad n_planes");
		bad = lay;
		bad.bytes_per_row[0] = 1;
		CHECK(dh_vdec_copy_frame(conn, sess, f->slot, buf, bytes, &bad) == DH_E_INVAL, @"bad bytes_per_row");
		CHECK(dh_vdec_copy_frame(conn, sess, f->slot, buf, bytes - 17, &lay) == DH_E_TOO_BIG, @"undersized dst");
		*checked_errs = 1;
	}
	CHECK(dh_vdec_copy_frame(conn, sess, f->slot, buf, bytes, &lay) == DH_OK, @"copy frame");
	CHECK(dh_vdec_release(conn, sess, f->slot) == DH_OK, @"release frame");
	CHECK(dh_vdec_release(conn, sess, f->slot) == DH_E_INVAL, @"double release");
	NSString *key = nil;
	NSString *line = hash_frame(f, buf, &lay, &key);
	free(buf);
	CHECK([want[seg][key] isEqualToString:line], @"seg %u %@: got %@ want %@", seg, key, line, want[seg][key]);
	[want[seg] removeObjectForKey:key];
}

static void *destroy_worker(void *arg)
{
	DestroyArgs *da = arg;
	usleep(20000);
	CHECK(dh_vdec_destroy(da->conn, da->sess) == DH_OK, @"concurrent destroy");
	return NULL;
}

static void test_negatives(uint32_t conn, const ClipData *clip)
{
	uint32_t sess = 0, port = 0;
	dh_vdec_desc d = { DH_VCODEC_AVC1, clip->w, clip->h, DH_VPIX_420V, 0, VDEC_RING_MIN, 3 };
	CHECK(dh_vdec_create(conn, NULL, clip->avcc.bytes, (uint32_t)clip->avcc.length, &sess) == DH_E_INVAL, @"null desc");
	CHECK(dh_vdec_create(conn, &d, clip->avcc.bytes, (uint32_t)clip->avcc.length, NULL) == DH_E_INVAL, @"null out");
	CHECK(dh_vdec_create(conn, &d, NULL, 16, &sess) == DH_E_INVAL, @"null extradata");
	CHECK(dh_vdec_create(conn, &d, clip->avcc.bytes, 0, &sess) == DH_E_INVAL, @"empty extradata");
	CHECK(dh_vdec_create(conn, &d, clip->avcc.bytes, VDEC_RING_MIN / 2u, &sess) == DH_E_TOO_BIG, @"oversized extradata");

	/* 5 consecutive failed STARTs must not leak a VDEC_MAX_PER_PROC (4) slot. */
	static const uint8_t bad_avcc[4] = { 1, 2, 3, 4 };
	for (int i = 0; i < 5; i++) {
		int32_t cr = dh_vdec_create(conn, &d, bad_avcc, sizeof bad_avcc, &sess);
		if (cr == DH_E_LIMIT) { usleep(50000); cr = dh_vdec_create(conn, &d, bad_avcc, sizeof bad_avcc, &sess); }
		CHECK(cr != DH_OK && cr != DH_E_LIMIT, @"bad avcC #%d got %d", i, cr);
	}
	/* Default ring_bytes=0, slots=0 plus empty-queue timeout=0 and finite timeout. */
	dh_vdec_desc def = { DH_VCODEC_AVC1, clip->w, clip->h, DH_VPIX_420V, 0, 0, 0 };
	CHECK(dh_vdec_create(conn, &def, clip->avcc.bytes, (uint32_t)clip->avcc.length, &sess) == DH_OK && sess != 0, @"default create");
	CHECK(dh_vdec_destroy(conn, sess) == DH_OK, @"default destroy");

	CHECK(dh_vdec_create(conn, &d, clip->avcc.bytes, (uint32_t)clip->avcc.length, &sess) == DH_OK && sess != 0, @"create");
	CHECK(dh_doorbell_port(conn, sess, &port) == DH_E_UNSUPPORTED, @"host-side doorbell port");
	dh_vdec_record rec = { .len = 4 };
	CHECK(dh_vdec_submit(conn, sess, NULL, "abcd", 4, 0) == DH_E_INVAL, @"null record");
	CHECK(dh_vdec_submit(conn, sess, &rec, NULL, 4, 0) == DH_E_INVAL, @"null payload nonzero len");
	CHECK(dh_vdec_submit(conn, sess, &rec, "ab", 2, 0) == DH_E_INVAL, @"len mismatch");
	rec.len = VDEC_RING_MIN / 2u;
	CHECK(dh_vdec_submit(conn, sess, &rec, "x", rec.len, 0) == DH_E_TOO_BIG, @"oversized payload");

	dh_vdec_frame f;
	CHECK(dh_vdec_next(conn, sess, NULL, 0) == DH_E_INVAL, @"null frame");
	CHECK(dh_vdec_next(conn, sess, &f, 0) == DH_E_TIMEOUT, @"empty next timeout 0");
	CHECK(dh_vdec_next(conn, sess, &f, 5000u) == DH_E_TIMEOUT, @"empty next finite timeout");
	dh_plane_layout lay = { .n_planes = 2, .bytes_per_row = { clip->w, clip->w } };
	uint8_t small[64];
	CHECK(dh_vdec_copy_frame(conn, sess, 0, NULL, sizeof small, &lay) == DH_E_INVAL, @"null dst");
	CHECK(dh_vdec_copy_frame(conn, sess, 0, small, sizeof small, NULL) == DH_E_INVAL, @"null layout");
	CHECK(dh_vdec_copy_frame(conn, sess, 0, small, sizeof small, &lay) == DH_E_INVAL, @"unacquired slot copy");
	CHECK(dh_vdec_copy_frame(conn, sess, 99, small, sizeof small, &lay) == DH_E_INVAL, @"oob slot copy");
	CHECK(dh_vdec_release(conn, sess, 0) == DH_E_INVAL, @"unacquired slot release");
	CHECK(dh_vdec_release(conn, sess, 99) == DH_E_INVAL, @"oob slot release");

	/* Concurrent destroy wakes a blocked DH_WAIT_FOREVER next with DH_E_HANDLE. */
	DestroyArgs da = { conn, sess };
	pthread_t dt;
	CHECK(pthread_create(&dt, NULL, destroy_worker, &da) == 0, @"pthread_create");
	CHECK(dh_vdec_next(conn, sess, &f, DH_WAIT_FOREVER) == DH_E_HANDLE, @"blocked next woken by destroy");
	pthread_join(dt, NULL);

	CHECK(dh_vdec_destroy(conn, sess) == DH_E_HANDLE, @"double destroy");
	rec.len = 4;
	CHECK(dh_vdec_submit(conn, sess, &rec, "abcd", 4, 0) == DH_E_HANDLE, @"submit after destroy");
	CHECK(dh_vdec_copy_frame(conn, sess, 0, small, sizeof small, &lay) == DH_E_HANDLE, @"copy after destroy");
	CHECK(dh_vdec_next(conn, sess, &f, 0) == DH_E_HANDLE, @"next after destroy");
	CHECK(dh_vdec_release(conn, sess, 0) == DH_E_HANDLE, @"release after destroy");
	CHECK(dh_vdec_flush(conn, sess, 1, 0, 0) == DH_E_HANDLE, @"flush after destroy");
}

static void run_decode(uint32_t conn, uint32_t out_fmt, const ClipData *a, NSDictionary *ref_a,
                       const ClipData *c, NSDictionary *ref_c)
{
	dh_vdec_desc d = { DH_VCODEC_AVC1, MAX(a->w, c->w), MAX(a->h, c->h), out_fmt, 0, VDEC_RING_MIN, 3 };
	uint32_t sess = 0;
	CHECK(dh_vdec_create(conn, &d, a->avcc.bytes, (uint32_t)a->avcc.length, &sess) == DH_OK, @"create fmt %x", out_fmt);

	const ClipData *clips[2] = { a, c };
	NSMutableDictionary *want[2] = { [ref_a mutableCopy], [ref_c mutableCopy] };
	uint32_t total_want = (uint32_t)(a->samples.count + c->samples.count), got = 0;
	int checked_errs = 0;

	for (int k = 0; k < 2; k++) {
		if (k == 1) {
			dh_vdec_record fr = { .len = (uint32_t)clips[k]->avcc.length, .flags = DH_VREC_FORMAT };
			CHECK(dh_vdec_submit(conn, sess, &fr, clips[k]->avcc.bytes, fr.len, 30000000u) == DH_OK, @"submit FORMAT");
		}
		for (NSUInteger i = 0; i < clips[k]->samples.count; i++) {
			ClipSample *s = clips[k]->samples[i];
			dh_vdec_record rec = { .len = (uint32_t)s.data.length, .flags = s.sync ? DH_VREC_KEYFRAME : 0 };
			if (CMTIME_IS_NUMERIC(s.pts) && CMTIME_IS_NUMERIC(s.dts) && s.pts.timescale > 0) {
				dh_set_u64(&rec.pts_lo, &rec.pts_hi, (uint64_t)s.pts.value);
				dh_set_u64(&rec.dts_lo, &rec.dts_hi,
				           (uint64_t)CMTimeConvertScale(s.dts, s.pts.timescale, kCMTimeRoundingMethod_Default).value);
				rec.timescale = (uint32_t)s.pts.timescale;
			}
			dh_set_u64(&rec.token_lo, &rec.token_hi, (uint64_t)k * 1000u + i);
			int32_t sr;
			while ((sr = dh_vdec_submit(conn, sess, &rec, s.data.bytes, rec.len, 0)) == DH_E_TIMEOUT) {
				dh_vdec_frame f;
				if (dh_vdec_next(conn, sess, &f, 50000u) == DH_OK) {
					consume_frame(conn, sess, &f, want, &checked_errs);
					got++;
				}
			}
			CHECK(sr == DH_OK, @"submit seg %d idx %lu failed: %d", k, (unsigned long)i, sr);
		}
	}
	CHECK(dh_vdec_flush(conn, sess, 0xfeedfaceu, 0x1234u, 30000000u) == DH_OK, @"flush");
	for (int done = 0; !done;) {
		dh_vdec_frame f;
		CHECK(dh_vdec_next(conn, sess, &f, 30000000u) == DH_OK, @"next timed out (got %u/%u)", got, total_want);
		if (f.kind == DH_VFRAME_BARRIER) {
			CHECK(dh_u64(f.token_lo, f.token_hi) == ((0x1234ULL << 32) | 0xfeedfaceULL), @"barrier token");
			done = 1;
		} else {
			consume_frame(conn, sess, &f, want, &checked_errs);
			got++;
		}
	}
	CHECK(got == total_want && want[0].count == 0 && want[1].count == 0, @"got %u/%u missing %lu/%lu",
	      got, total_want, (unsigned long)want[0].count, (unsigned long)want[1].count);
	CHECK(dh_vdec_destroy(conn, sess) == DH_OK, @"destroy");
	uint32_t be_fmt = CFSwapInt32HostToBig(out_fmt);
	printf("vdec_client_test: %.4s %u/%u frames matched AVAssetReader\n", (const char *)&be_fmt, got, total_want);
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		if (argc == 4 && !strcmp(argv[1], "dump")) {
			dump_clip(argv[2], argv[3]);
			return 0;
		}
		CHECK(argc == 10 && !strcmp(argv[1], "run"), @"usage: vdec_client_test run A A420V A420F ABGRA C C420V C420F CBGRA");
		ClipData a = load_clip(argv[2]), c = load_clip(argv[6]);
		uint32_t conn = 0, ver = 0, mode = 0;
		CHECK(dh_host_resolve() == DH_OK && dh_connect(DH_API_VERSION, 0, &conn, &ver, &mode) == DH_OK, @"connect");
		test_negatives(conn, &a);
		run_decode(conn, DH_VPIX_420V, &a, load_ref(argv[3], (uint32_t)a.samples.count), &c, load_ref(argv[7], (uint32_t)c.samples.count));
		run_decode(conn, DH_VPIX_420F, &a, load_ref(argv[4], (uint32_t)a.samples.count), &c, load_ref(argv[8], (uint32_t)c.samples.count));
		run_decode(conn, DH_VPIX_BGRA, &a, load_ref(argv[5], (uint32_t)a.samples.count), &c, load_ref(argv[9], (uint32_t)c.samples.count));
		CHECK(dh_disconnect(conn) == DH_OK, @"disconnect");
		puts("vdec_client OK");
		return 0;
	}
}
