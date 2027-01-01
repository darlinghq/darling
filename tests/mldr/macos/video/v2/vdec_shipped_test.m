/* SPDX-License-Identifier: GPL-3.0-only */
/* The end-to-end decode of vdec_e2e.h against the SHIPPED dh-provider, started by dh-run: the guest is a host process that dh-run starts
 * with machsrv as its bootstrap port, so neither side can look up a host service that is not on the allowlist. The guest must not need
 * AVFoundation, so the clips are dumped to files first, outside dh-run.
 *   vdec_shipped_test dump CLIP OUT        the clip's size, avcC and samples in a file
 *   vdec_shipped_test 420v|BGRA DUMP REF [DUMP REF]...   under dh-run, with the same references as vdec_core_test */
#import <Foundation/Foundation.h>
#include <mach/mach.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>

#include "clip_samples.h"
#include "darlinghost_host.h"
#include "dh_client_call.h"
#include "vdec_proto.h"
#include "vdec_rings.h"

#define CHECK(c, ...) \
	do { \
		if (!(c)) { \
			fprintf(stderr, "vdec_shipped_test: %s:%d: %s: %s\n", __FILE__, __LINE__, #c, [NSString stringWithFormat:__VA_ARGS__].UTF8String); \
			exit(1); \
		} \
	} while (0)

static int g_argc;
static char **g_argv;
static uint32_t g_conn;

static void dump(const char *clip, const char *out)
{
	AVURLAsset *a = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@(clip)] options:nil];
	CGSize sz = clip_track(a).naturalSize;
	NSData *avcc = clip_avcc(a);
	NSArray<ClipSample *> *smp = clip_samples(a);
	NSMutableData *o = [NSMutableData data];
	uint32_t hdr[5] = { (uint32_t)sz.width, (uint32_t)sz.height, (uint32_t)avcc.length, (uint32_t)smp.count, 0 };
	[o appendBytes:hdr length:sizeof hdr];
	[o appendData:avcc];
	for (ClipSample *s in smp) {
		struct { int64_t pv, dv; int32_t pt, dt; uint32_t sync, len; } r = { s.pts.value, s.dts.value, s.pts.timescale, s.dts.timescale, s.sync, (uint32_t)s.data.length };
		[o appendBytes:&r length:sizeof r];
		[o appendData:s.data];
	}
	CHECK([o writeToFile:@(out) atomically:NO], @"write %s", out);
}

static void e2e_load(const char *path, NSArray **smp, NSData **avcc, uint32_t *w, uint32_t *h)
{
	NSData *d = [NSData dataWithContentsOfFile:@(path)];
	const uint8_t *p = d.bytes;
	uint32_t hdr[5];
	CHECK(d.length >= sizeof hdr, @"%s", path);
	memcpy(hdr, p, sizeof hdr);
	*w = hdr[0], *h = hdr[1];
	*avcc = [NSData dataWithBytes:p + sizeof hdr length:hdr[2]];
	NSMutableArray *out = [NSMutableArray array];
	size_t at = sizeof hdr + hdr[2];
	for (uint32_t i = 0; i < hdr[3]; i++) {
		struct { int64_t pv, dv; int32_t pt, dt; uint32_t sync, len; } r;
		memcpy(&r, p + at, sizeof r);
		ClipSample *s = [ClipSample new];
		s.pts = CMTimeMake(r.pv, r.pt), s.dts = CMTimeMake(r.dv, r.dt), s.sync = r.sync;
		s.data = [NSData dataWithBytes:p + at + sizeof r length:r.len];
		at += sizeof r + r.len;
		[out addObject:s];
	}
	*smp = out;
}

/* Each call is a dh_call on the connection: the reply must come from the provider that dh-run checked in. */
static int32_t e2e_create(const dh_vdec_desc *d, mach_port_t sp, mach_port_t ds, dh_msg_vdec_create_reply *r)
{
	dh_msg_vdec_create q = { 0 };
	dh_reply_buf m;
	q.h.msgh_bits = MACH_MSGH_BITS_COMPLEX, q.h.msgh_size = sizeof q, q.h.msgh_id = DH_MSG_VDEC_CREATE;
	q.b.msgh_descriptor_count = 2;
	q.space = (mach_msg_port_descriptor_t){ sp, 0, 0, MACH_MSG_TYPE_MOVE_SEND, MACH_MSG_PORT_DESCRIPTOR };
	q.desc = (mach_msg_port_descriptor_t){ ds, 0, 0, MACH_MSG_TYPE_MOVE_SEND, MACH_MSG_PORT_DESCRIPTOR };
	q.body = *d;
	int32_t st = dh_call(g_conn, &q.h, sizeof *r, VDEC_REPLY_PORTS, &m);
	if (!st)
		memcpy(r, &m, sizeof *r);
	return st;
}

static int32_t e2e_call(int32_t id, uint32_t handle, uint32_t size, int32_t *host)
{
	dh_msg_vdec_start q = { 0 };
	dh_reply_buf m;
	q.h.msgh_size = sizeof q, q.h.msgh_id = id, q.handle = handle;
	int32_t st = dh_call(g_conn, &q.h, size, 0, &m);
	*host = st ? 0 : ((dh_msg_vdec_start_reply *)&m)->host_status;
	return st;
}
static int32_t e2e_start(uint32_t handle, int32_t *host) { return e2e_call(DH_MSG_VDEC_START, handle, sizeof(dh_msg_vdec_start_reply), host); }
static int32_t e2e_destroy(uint32_t handle)
{
	int32_t host;
	return e2e_call(DH_MSG_VDEC_DESTROY, handle, sizeof(dh_msg_vdec_destroy_reply), &host);
}
static void e2e_closed(void) {}

#include "vdec_e2e.h"

int main(int argc, char **argv)
{
	g_argc = argc, g_argv = argv;
	if (argc == 4 && !strcmp(argv[1], "dump")) {
		dump(argv[2], argv[3]);
		return 0;
	}
	uint32_t v, mode;
	CHECK(dh_host_resolve() == DH_OK && dh_connect(DH_API_VERSION, 0, &g_conn, &v, &mode) == DH_OK, @"no connection to the provider");
	e2e_run();
	return 1;
}
