/* SPDX-License-Identifier: GPL-3.0-only */
/* vdec_ctl.m behind the REAL channel core (provider/dh_channel.c): CREATE, START and DESTROY as messages, the way dh_provider.c
 * hands them over, with real Mach ports and memory entries. The fake rings stand in for T5; the pieces of dh_provider.c that the
 * core calls are small stand-ins at the end of this file. Usage: vdec_core_test. Built with -DDH_TEST_HOOKS -DDH_TEST_KIND and
 * -Dvdec_channel_ops=dh_test_kind, so that the core's table holds the vdec kind. */
#import <Foundation/Foundation.h>
#include <mach/mach.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>

#include "clip_samples.h"
#include "dh_channel_core.h"
#include "vdec_bell_stand_in.h"
#include "vdec_ctl.h"
#include "vdec_proto.h"
#include "vdec_rings.h"

#define CHECK(c, ...) \
	do { \
		if (!(c)) { \
			fprintf(stderr, "vdec_core_test: %s:%d: %s: %s\n", __FILE__, __LINE__, #c, \
			    [NSString stringWithFormat:__VA_ARGS__].UTF8String); \
			exit(1); \
		} \
	} while (0)

static dh_chan_owner g_owner = { .id = 1 };
static atomic_int g_idle;
static int g_argc;
static char **g_argv;
#ifndef VDEC_E2E /* with it, the real vdec_rings.c, engine and VideoToolbox are linked, and vdec_e2e.h is the guest */
static atomic_int g_rec0;
static const char g_bad_avcc[3] = { 1, 2, 3 }; /* a record 0 that is no avcC: START answers DH_E_INVAL, no VideoToolbox session */

/* ---- the rings: in process, only what START needs ---- */
struct vdec_rings { vdec_rings_cfg cfg; int sent; };
uint64_t vdec_rings_total_bytes(uint32_t ring_bytes, uint32_t slots)
{
	uint64_t n = VDEC_REGION_GRANULE + ring_bytes + slots;
	return (n + (VDEC_REGION_GRANULE - 1)) & ~(uint64_t)(VDEC_REGION_GRANULE - 1);
}
int32_t vdec_rings_create(const vdec_rings_cfg *cfg, vdec_rings **out)
{
	*out = calloc(1, sizeof **out);
	(*out)->cfg = *cfg;
	return DH_OK;
}
uint64_t vdec_rings_private_bytes(uint32_t ring_bytes) { return ring_bytes / 2; }
int32_t vdec_rings_bind(vdec_rings *r, vdec_engine *e) { (void)r, (void)e; return DH_OK; }
void vdec_rings_unbind(vdec_rings *r) { (void)r; }
int vdec_rings_live_threads(void) { return 0; }
void vdec_rings_destroy(vdec_rings *r) { free(r); }
int vdec_rings_has_record0(vdec_rings *r) { (void)r; return atomic_load(&g_rec0); }
static int io_pop(void *ctx, vdec_rec *rec, int ms)
{
	vdec_rings *r = ctx;
	if (!r->sent++) {
		*rec = (vdec_rec){ .flags = VDEC_REC_FORMAT, .data = (const uint8_t *)g_bad_avcc, .len = sizeof g_bad_avcc };
		return 1;
	}
	usleep((unsigned)(ms > 20 ? 20 : ms) * 1000); /* the engine's stop is seen within a slice */
	return 0;
}
static void io_wake(void *ctx) { (void)ctx; }
static int io_publish(void *ctx, const vdec_desc *d) { (void)ctx, (void)d; return 1; }
static uint32_t io_tail(void *ctx) { (void)ctx; return 0; }
static int io_pop_release(void *ctx, uint32_t *s, uint32_t *g) { (void)ctx, (void)s, (void)g; return 0; }
static uint8_t *io_slot(void *ctx, uint32_t s) { vdec_rings *r = ctx; return r->cfg.slots_base + (uint64_t)s * r->cfg.slot_bytes; }
void vdec_rings_io(vdec_rings *r, vdec_io *io) { *io = (vdec_io){ r, io_pop, io_wake, io_publish, io_tail, io_pop_release, io_slot }; }
#endif

/* ---- the guest ---- */
__attribute__((unused)) static unsigned refs(mach_port_t n, mach_port_right_t k)
{
	mach_port_urefs_t r = 0;
	mach_port_get_refs(mach_task_self(), n, k, &r);
	return r;
}
static mach_port_t rx_new(int send)
{
	mach_port_t p;
	CHECK(!mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &p), @"allocate");
	if (send)
		CHECK(!mach_port_insert_right(mach_task_self(), p, p, MACH_MSG_TYPE_MAKE_SEND), @"send right");
	return p;
}
static mach_port_t once_of(mach_port_t rx)
{
	mach_port_t so;
	mach_msg_type_name_t t;
	CHECK(!mach_port_extract_right(mach_task_self(), rx, MACH_MSG_TYPE_MAKE_SEND_ONCE, &so, &t), @"send-once right");
	return so;
}

/* Runs on the control queue, as dh_provider.c does for a request it has received. */
#ifdef VDEC_E2E
static int g_is_child; /* the guest process of the two-process test (vdec_e2e_split.h) */
static void core_request_child(mach_msg_header_t *h);
#endif
static void core_request(mach_msg_header_t *h)
{
#ifdef VDEC_E2E
	if (g_is_child) {
		core_request_child(h);
		return;
	}
#endif
	dispatch_sync(dispatch_get_main_queue(), ^{
		dh_chan_request(&g_owner, h);
		mach_msg_destroy(h); /* what the core did not use is the caller's, as in dh_provider.c */
	});
}

typedef union { mach_msg_header_t h; uint8_t b[512]; } msg_buf;
static void get_reply(mach_port_t rr, int32_t id, uint32_t size, msg_buf *m)
{
	kern_return_t kr = mach_msg(&m->h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof *m, rr, 60000, MACH_PORT_NULL);
	CHECK(!kr, @"no reply %d: %x", id, kr);
	CHECK(m->h.msgh_id == id && m->h.msgh_size == size, @"reply: id %d size %u, want %d %u", m->h.msgh_id, m->h.msgh_size, id, size);
}

/* CREATE with the guest's two doorbells, status and (on success) the handle. */
static int32_t create(mach_port_t rr, const dh_vdec_desc *d, mach_port_t sp, mach_port_t ds, dh_msg_vdec_create_reply *out)
{
	dh_msg_vdec_create q = { 0 };
	q.h = (mach_msg_header_t){ MACH_MSGH_BITS(MACH_MSG_TYPE_PORT_SEND_ONCE, MACH_MSG_TYPE_PORT_SEND) | MACH_MSGH_BITS_COMPLEX, sizeof q,
	    once_of(rr), 0, 0, DH_MSG_VDEC_CREATE };
	q.b.msgh_descriptor_count = 2;
	/* each right in the request is one user reference of its own, as the kernel delivers it */
	CHECK(!mach_port_mod_refs(mach_task_self(), sp, MACH_PORT_RIGHT_SEND, 1) && !mach_port_mod_refs(mach_task_self(), ds, MACH_PORT_RIGHT_SEND, 1), @"refs");
	q.space = (mach_msg_port_descriptor_t){ sp, 0, 0, MACH_MSG_TYPE_PORT_SEND, MACH_MSG_PORT_DESCRIPTOR };
	q.desc = (mach_msg_port_descriptor_t){ ds, 0, 0, MACH_MSG_TYPE_PORT_SEND, MACH_MSG_PORT_DESCRIPTOR };
	q.body = *d;
	core_request(&q.h);
	msg_buf m;
	get_reply(rr, DH_MSG_VDEC_CREATE_REPLY, sizeof(dh_msg_vdec_create_reply), &m);
	*out = *(dh_msg_vdec_create_reply *)&m;
	return out->body.status;
}

static void handle_call(mach_port_t rr, int32_t id, uint32_t handle)
{
	dh_msg_vdec_start q = { 0 };
	q.h = (mach_msg_header_t){ MACH_MSGH_BITS(MACH_MSG_TYPE_PORT_SEND_ONCE, MACH_MSG_TYPE_PORT_SEND), sizeof q, once_of(rr), 0, 0, id };
	q.handle = handle;
	core_request(&q.h);
}

static uint32_t g_n;
static uint64_t g_bytes;
static void stats(int *chans)
{
	static char b[256];
	dispatch_sync(dispatch_get_main_queue(), ^{
		dh_chan_stats(b, sizeof b, 0);
		g_n = g_owner.n, g_bytes = g_owner.bytes;
	});
	sscanf(b, "chans=%d", chans);
}

#ifdef VDEC_E2E
static mach_port_t g_rr;
static void e2e_load(const char *path, NSArray **smp, NSData **avcc, uint32_t *w, uint32_t *h)
{
	AVURLAsset *a = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@(path)] options:nil];
	CGSize sz = clip_track(a).naturalSize;
	*w = (uint32_t)sz.width, *h = (uint32_t)sz.height;
	*smp = clip_samples(a), *avcc = clip_avcc(a);
}
static void hostile_kobject_bells(const dh_vdec_desc *d);
static int e2e_hostile_has(const char *w);
static int32_t e2e_create(const dh_vdec_desc *d, mach_port_t sp, mach_port_t ds, dh_msg_vdec_create_reply *r)
{
	static int once;
	if (!once++ && e2e_hostile_has("bells"))
		hostile_kobject_bells(d);
	g_rr = rx_new(0);
	return create(g_rr, d, sp, ds, r);
}
static int32_t e2e_start(uint32_t handle, int32_t *host)
{
	msg_buf m;
	handle_call(g_rr, DH_MSG_VDEC_START, handle);
	get_reply(g_rr, DH_MSG_VDEC_START_REPLY, sizeof(dh_msg_vdec_start_reply), &m);
	*host = ((dh_msg_vdec_start_reply *)&m)->host_status;
	return ((dh_msg_vdec_start_reply *)&m)->status;
}
static int32_t e2e_destroy(uint32_t handle)
{
	msg_buf m;
	handle_call(g_rr, DH_MSG_VDEC_DESTROY, handle);
	get_reply(g_rr, DH_MSG_VDEC_DESTROY_REPLY, sizeof(dh_msg_vdec_destroy_reply), &m);
	return ((dh_msg_vdec_destroy_reply *)&m)->status;
}
static void e2e_closed(void) {} /* in the guest's process; the provider's parent checks that the channel is gone */
#include "vdec_e2e_split.h"
#include "vdec_e2e.h"
static void *run(void *arg)
{
	(void)arg;
	mach_port_t svc = rx_new(1);
	spawn_guest(svc, g_argc, g_argv);
	int rc = serve_guest(svc);
	CHECK(!rc, @"the guest ended with status %d (a signal is 128 plus its number)", rc);
	/* the channel and its bytes are given back at dh_chan_closed */
	int chans = 1;
	for (int i = 0; i < 6000 && chans; i++) {
		stats(&chans);
		usleep(10000);
	}
	CHECK(!chans && !g_n && !g_bytes, @"the channel did not close: chans %d n %u bytes %llu", chans, g_n, (unsigned long long)g_bytes);
	puts("vdec_e2e provider: guest process ended well, every channel and byte back");
	exit(0);
}
#else
static void *run(void *arg)
{
	(void)arg;
	dh_vdec_desc d = { DH_VCODEC_AVC1, 64, 48, DH_VPIX_420V, 0, 0x10000, 8 };
	mach_port_t rr = rx_new(0), sp = rx_new(1), ds = rx_new(1);
	unsigned sp0 = refs(sp, MACH_PORT_RIGHT_SEND), ds0 = refs(ds, MACH_PORT_RIGHT_SEND);

	/* a refused CREATE: the reply has its full shape, no handle, no rights; the core destroys the request's rights */
	dh_msg_vdec_create_reply r;
	dh_vdec_desc bad = d;
	bad.w = 0;
	CHECK(create(rr, &bad, sp, ds, &r) == DH_E_INVAL && !r.body.handle, @"bad CREATE: %d", r.body.status);
	for (uint32_t i = 0; i < VDEC_REPLY_PORTS; i++)
		CHECK(!r.ports[i].name, @"a right in the failed reply, descriptor %u", i);
	CHECK(refs(sp, MACH_PORT_RIGHT_SEND) == sp0 && refs(ds, MACH_PORT_RIGHT_SEND) == ds0, @"the refused CREATE kept the guest's rights");
	int chans;
	stats(&chans);
	CHECK(!chans, @"a refused CREATE left a channel");

	/* CREATE */
	CHECK(create(rr, &d, sp, ds, &r) == DH_OK && r.body.handle && r.b.msgh_descriptor_count == VDEC_REPLY_PORTS, @"CREATE: %d", r.body.status);
	CHECK(r.body.slots == 8 && r.body.ring_bytes == 0x10000 && r.body.slot_bytes && r.body.ring_total_bytes, @"reply fields");
	CHECK(r.ports[VDEC_RP_BITSTREAM].name && r.ports[VDEC_RP_RELEASE].name && r.ports[VDEC_RP_RING].name, @"doorbells or ring entry missing");
	for (uint32_t i = 0; i < VDEC_MAX_SLOTS; i++)
		CHECK(!r.ports[VDEC_RP_SLOT0 + i].name == (i >= r.body.slots), @"slot entry %u", i);
	CHECK(refs(sp, MACH_PORT_RIGHT_SEND) == sp0 + 1 && refs(ds, MACH_PORT_RIGHT_SEND) == ds0 + 1, @"the channel did not keep the guest's rights");
	uint32_t h = r.body.handle;
	mach_port_t ents[VDEC_REPLY_PORTS];
	for (uint32_t i = 0; i < VDEC_REPLY_PORTS; i++)
		ents[i] = r.ports[i].name;

	/* START with no record 0: the core answers DH_E_INVAL itself, with the schema's full size */
	msg_buf m;
	handle_call(rr, DH_MSG_VDEC_START, h);
	get_reply(rr, DH_MSG_VDEC_START_REPLY, sizeof(dh_msg_vdec_start_reply), &m);
	CHECK(((dh_msg_vdec_start_reply *)&m)->status == DH_E_INVAL, @"START without record 0");

	/* START with a record 0 that no VideoToolbox session can be made from: the answer comes later, from the engine, once */
	atomic_store(&g_rec0, 1);
	handle_call(rr, DH_MSG_VDEC_START, h);
	get_reply(rr, DH_MSG_VDEC_START_REPLY, sizeof(dh_msg_vdec_start_reply), &m);
	dh_msg_vdec_start_reply *sr = (void *)&m;
	CHECK(sr->status == DH_E_INVAL && sr->host_status == -50, @"late START reply: status %d host %d", sr->status, sr->host_status);
	handle_call(rr, DH_MSG_VDEC_START, h); /* a second START */
	get_reply(rr, DH_MSG_VDEC_START_REPLY, sizeof(dh_msg_vdec_start_reply), &m);
	CHECK(((dh_msg_vdec_start_reply *)&m)->status == DH_E_INVAL, @"a second START");

	/* DESTROY: answered at once by the core, the shutdown goes on, the channel and its bytes are given back at dh_chan_closed */
	handle_call(rr, DH_MSG_VDEC_DESTROY, h);
	get_reply(rr, DH_MSG_VDEC_DESTROY_REPLY, sizeof(dh_msg_vdec_destroy_reply), &m);
	CHECK(((dh_msg_vdec_destroy_reply *)&m)->status == DH_OK, @"DESTROY");
	for (int i = 0; i < 6000; i++) {
		stats(&chans);
		if (!chans && refs(sp, MACH_PORT_RIGHT_SEND) == sp0 && refs(ds, MACH_PORT_RIGHT_SEND) == ds0)
			break;
		usleep(10000);
	}
	CHECK(!chans && !g_n && !g_bytes, @"the channel did not close: chans %d n %u bytes %llu", chans, g_n, g_bytes);
	CHECK(refs(sp, MACH_PORT_RIGHT_SEND) == sp0 && refs(ds, MACH_PORT_RIGHT_SEND) == ds0, @"the guest's rights were not released");
	CHECK(atomic_load(&g_idle) > 0, @"the connection was not told that it is idle");
	/* the channel's receive rights are gone: the guest's send rights to the doorbells are dead names */
	for (int i = 0; i < 2; i++) {
		mach_port_type_t ty = 0;
		mach_port_type(mach_task_self(), ents[i], &ty);
		CHECK(ty & MACH_PORT_TYPE_DEAD_NAME, @"doorbell %d is alive after the close", i);
	}
	/* a call on the closed handle */
	handle_call(rr, DH_MSG_VDEC_START, h);
	get_reply(rr, DH_MSG_VDEC_START_REPLY, sizeof(dh_msg_vdec_start_reply), &m);
	CHECK(((dh_msg_vdec_start_reply *)&m)->status == DH_E_HANDLE, @"a call on a closed handle");

	for (uint32_t i = 0; i < VDEC_REPLY_PORTS; i++)
		if (ents[i])
			mach_port_deallocate(mach_task_self(), ents[i]);
	puts("vdec_core_test OK");
	exit(0);
}
#endif

int main(int argc, char **argv)
{
	g_argc = argc, g_argv = argv;
#ifdef VDEC_E2E
	if (argc > 1 && !strcmp(argv[1], "--guest")) {
		mach_port_array_t reg;
		mach_msg_type_number_t n = 0;
		CHECK(!mach_ports_lookup(mach_task_self(), &reg, &n) && n >= 1 && reg[0], @"the service port did not come with the process");
		g_svc = reg[0], g_is_child = 1, g_argc = argc - 1, g_argv = argv + 1;
		e2e_run();
		return 0;
	}
#else
	vdec_test_bell_ok = bell_ok_in_process; /* the guest of these tests shares the process */
#endif
	dispatch_async(dispatch_get_main_queue(), ^{
		CHECK(!dh_chan_init(0, 1ull << 30, 1ull << 29), @"the core refused the vdec kind's schema");
		pthread_t t;
		pthread_create(&t, NULL, run, NULL);
	});
	dispatch_main();
}

/* ---- the parts of dh_provider.c that dh_channel.c calls ---- */
void dh_conn_idle(dh_chan_owner *o) { (void)o; atomic_fetch_add(&g_idle, 1); }
int dh_right_alive(mach_port_t p)
{
	mach_port_type_t ty = 0;
	return MACH_PORT_VALID(p) && !mach_port_type(mach_task_self(), p, &ty) && !(ty & MACH_PORT_TYPE_DEAD_NAME);
}
/* dh_provider.c refuses a right whose receive right the provider holds. The guest here lives in this task and holds the receive
 * rights of its doorbells, so the test asks only that the name exists. */
int dh_foreign_right(mach_port_t p)
{
	mach_port_type_t ty = 0;
	return MACH_PORT_VALID(p) && !mach_port_type(mach_task_self(), p, &ty);
}
int dh_send_reply(mach_msg_header_t *r, mach_port_t to, int32_t id, uint32_t size)
{
	r->msgh_bits = (r->msgh_bits & MACH_MSGH_BITS_COMPLEX) | MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0);
	r->msgh_size = size, r->msgh_remote_port = to, r->msgh_local_port = MACH_PORT_NULL, r->msgh_voucher_port = MACH_PORT_NULL, r->msgh_id = id;
	kern_return_t kr = !dh_right_alive(to) ? MACH_SEND_INVALID_DEST : mach_msg(r, MACH_SEND_MSG | MACH_SEND_TIMEOUT, size, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
	if (!kr)
		return 0;
	mach_msg_destroy(r);
	return -1;
}
int dh_reply_to(mach_msg_header_t *r, mach_msg_header_t *req, int32_t id, uint32_t size)
{
	if (MACH_MSGH_BITS_REMOTE(req->msgh_bits) != MACH_MSG_TYPE_PORT_SEND_ONCE) {
		mach_msg_destroy(r);
		return -1;
	}
	mach_port_t to = req->msgh_remote_port;
	req->msgh_remote_port = MACH_PORT_NULL;
	return dh_send_reply(r, to, id, size);
}
