/* SPDX-License-Identifier: GPL-3.0-only */
/* The provider core's side of dh_channel.h for vdec_ctl_test.m, with real Mach messages to the guest. All fake state is under
 * g_m. A test waits with wait_for(): a condition and a timeout. */
#ifndef VDEC_CTL_FAKE_H
#define VDEC_CTL_FAKE_H

#import <Foundation/Foundation.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <pthread.h>
#include <stdatomic.h>

#include "vdec_ctl.h"
#include "vdec_proto.h"
#include "vdec_rings.h"

#define WAIT_MS 60000
#define CHECK(c, ...) \
	do { \
		if (!(c)) { \
			fprintf(stderr, "vdec_ctl_test: %s:%d: %s: %s\n", __FILE__, __LINE__, #c, \
			    [NSString stringWithFormat:__VA_ARGS__].UTF8String); \
			exit(1); \
		} \
	} while (0)
#define LOCKED for (int l_ = (pthread_mutex_lock(&g_m), 1); l_; l_ = (pthread_mutex_unlock(&g_m), 0)) /* no break or return inside */

/* The core's record of a channel. It stays on g_all after dh_chan_closed, so that a second call is seen and is no use after free. */
typedef struct dh_chan {
	uint32_t conn;
	uint64_t reserved;
	mach_port_t reply; /* the send-once right of the control request in progress */
	int took;
	void *state;
	vdec_rings *rings;
	const uint8_t *canary[2]; /* where the 16-byte tag is in the ring and slot memory: readable only while it is mapped */
	uint8_t tag[16];          /* 0xA5 and this channel's address: no other mapping at a reused address has it */
	atomic_int entered, closed; /* dh_chan_closed called; and finished, the reserved bytes returned */
	struct dh_chan *next;
} dh_chan;

/* The guest's session: its ports, the channel the core made for it, and what the CREATE reply carried. */
typedef struct {
	dh_chan *ch;
	int quirk, closing, got, gone; /* test input; close started; reply received; guest's ports destroyed */
	mach_port_t space, desc, rr;   /* the guest's receive rights: its doorbells and the reply port */
	mach_port_t p[VDEC_REPLY_PORTS];
	dh_vdec_create_reply_body b;
	vdec_rings *rings;
} Sess;
enum { Q_NONE, Q_NULL_RIGHT, Q_DEAD_RIGHT, Q_DEAD_REPLY, Q_SHORT_BODY, Q_SAME_PORT, Q_KOBJECT_MEMORY, Q_KOBJECT_TASK, Q_KOBJECT_HOST };

static pthread_mutex_t g_m = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_cv = PTHREAD_COND_INITIALIZER;
static dh_chan *g_all;
static _Atomic(dh_chan *) g_open_ch; /* the channel whose open() is running */
static uint64_t g_cap = UINT64_MAX, g_reserved; /* byte cap of a connection, bytes reserved in all */
static atomic_int g_late, g_rings_live, g_pool_ok;
static int g_fail_at;
static uint32_t g_conn = 1;
static dispatch_queue_t g_ctlq;

static void wake(void)
{
	LOCKED pthread_cond_broadcast(&g_cv);
}

static void cv_wait_ms(int ms)
{
	struct timespec ts = { ms / 1000, ms % 1000 * 1000000L };
	LOCKED pthread_cond_timedwait_relative_np(&g_cv, &g_m, &ts);
}

/* cond runs without the lock and reads atomics. A change that can make it true calls wake(); the 20 ms slices cover what no
 * fake sees (the stats line). Returns 0 after ms. */
static int wait_for(int (^cond)(void), int ms)
{
	for (CFAbsoluteTime end = CFAbsoluteTimeGetCurrent() + ms / 1000.0; !cond(); cv_wait_ms(20))
		if (CFAbsoluteTimeGetCurrent() > end)
			return 0;
	return 1;
}
#define WAIT(c) CHECK(wait_for(^int { return (c); }, WAIT_MS), @"timed out waiting for " #c)

int32_t dh_chan_reserve(dh_chan *ch, uint64_t bytes)
{
	CHECK(!strcmp(dispatch_queue_get_label(DISPATCH_CURRENT_QUEUE_LABEL), "dh.control"), @"dh_chan_reserve off the control queue");
	CHECK(!vdec_ctl_test_steps(), @"something was allocated before the bytes were charged");
	uint64_t n = (bytes + (VDEC_REGION_GRANULE - 1)) & ~(uint64_t)(VDEC_REGION_GRANULE - 1);
	int over = 0;
	LOCKED if (!(over = ch->reserved + n > g_cap))
		ch->reserved += n, g_reserved += n;
	return over ? DH_E_LIMIT : DH_OK;
}

static atomic_int g_reply_dead; /* the guest's reply right was already dead when the request came: the core gives the kind no right */

mach_port_t dh_take_reply(dh_chan *ch)
{
	CHECK(!ch->took, @"dh_take_reply twice");
	if (atomic_load(&g_reply_dead))
		return MACH_PORT_NULL; /* nothing taken: the core answers with the status */
	ch->took = 1;
	return ch->reply;
}

/* A timeout-0 send of {status, words} to a send-once right; a failed send destroys what the message carries. */
static kern_return_t send_once(mach_port_t so, int32_t id, int32_t status, const uint32_t *extra, uint32_t n)
{
	struct { mach_msg_header_t h; int32_t body[8]; } m = { .h = { MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0), 0, so, 0, 0, id } };
	m.h.msgh_size = (mach_msg_size_t)(sizeof m.h + 4 * (1 + n));
	m.body[0] = status;
	memcpy(m.body + 1, extra, 4 * n);
	kern_return_t kr = mach_msg(&m.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, m.h.msgh_size, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
	if (kr)
		mach_msg_destroy(&m.h);
	return kr;
}

static const dh_msg_schema *row_of(int32_t id)
{
	for (size_t i = 0; i < sizeof vdec_schema / sizeof vdec_schema[0]; i++)
		if (vdec_schema[i].id == id)
			return &vdec_schema[i];
	return NULL;
}

void dh_late_reply(mach_port_t reply, int32_t reply_id, int32_t status, const uint32_t *extra, uint32_t n_extra)
{
	const dh_msg_schema *row = row_of(reply_id);
	CHECK(row && n_extra < 8 && row->size == sizeof(mach_msg_header_t) + 4 * (1 + n_extra),
	    @"late reply %d does not fit its schema row", reply_id);
	atomic_fetch_add(&g_late, 1); /* before the send: whoever has the reply must find it counted */
	send_once(reply, reply_id, status, extra, n_extra);
	wake();
}

static int mapped(const uint8_t *canary, const uint8_t *tag)
{
	uint8_t b[16];
	mach_vm_size_t n = 0;
	return !mach_vm_read_overwrite(mach_task_self(), (mach_vm_address_t)(uintptr_t)canary, sizeof b,
	    (mach_vm_address_t)(uintptr_t)b, &n) &&
	    n == sizeof b && !memcmp(b, tag, sizeof b);
}

void dh_chan_closed(dh_chan *ch)
{
	CHECK(atomic_load(&g_pool_ok) || strcmp(dispatch_queue_get_label(DISPATCH_CURRENT_QUEUE_LABEL), "dh.vdec.close"),
	    @"the shutdown ran on a pool thread, not on a thread of its own");
	CHECK(!atomic_exchange(&ch->entered, 1), @"dh_chan_closed called twice");
	CHECK(!ch->rings, @"dh_chan_closed with the rings still alive");
	CHECK(!mapped(ch->canary[0], ch->tag) && !mapped(ch->canary[1], ch->tag),
	    @"dh_chan_closed with the ring or slot memory still mapped");
	LOCKED g_reserved -= ch->reserved;
	atomic_store(&ch->closed, 1);
	wake();
}

/* The CREATE reply at the schema's full size, on success and on failure: unused descriptors NULL, unused fields 0. */
static kern_return_t send_create_reply(mach_port_t so, int32_t status, const dh_rsp *r)
{
	dh_msg_vdec_create_reply m = { .h = { MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0) | MACH_MSGH_BITS_COMPLEX, sizeof m, so, 0, 0,
	    DH_MSG_VDEC_CREATE_REPLY }, .b = { VDEC_REPLY_PORTS } };
	for (uint32_t i = 0; i < VDEC_REPLY_PORTS; i++) {
		int used = !status && r->ports[i].name;
		m.ports[i] = (mach_msg_port_descriptor_t){ used ? r->ports[i].name : MACH_PORT_NULL, 0, 0,
		    used ? r->ports[i].disposition : MACH_MSG_TYPE_COPY_SEND, MACH_MSG_PORT_DESCRIPTOR };
	}
	m.body.status = status;
	if (!status) {
		m.body.handle = 1;
		memcpy(&m.body.ring_bytes, &r->body[2], 16);
	}
	kern_return_t kr = mach_msg(&m.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof m, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
	if (kr)
		mach_msg_destroy(&m.h); /* releases the unsent MOVE_SEND rights; MAKE_SEND and COPY_SEND names stay the channel's */
	return kr;
}

static void core_close(Sess *s)
{
	dh_chan *ch = s->ch;
	s->closing = 1;
	dispatch_sync(g_ctlq, ^{ vdec_channel_ops.close(ch, ch->state); });
}

/* CREATE as the core does it. It refuses a NULL or dead right itself. After a refused or failed open it destroys the rights and
 * gives the bytes back. If the reply of an accepted open cannot be delivered it releases the unsent rights and calls close():
 * DH_E_PROVIDER_GONE, and the channel is closed once dh_chan_closed has run. */
static int32_t core_create(Sess *s, const dh_vdec_desc *d, const mach_port_t ports[2], mach_port_t so)
{
	dh_chan *ch = calloc(1, sizeof *ch); /* kept (s->ch) once the open is accepted, else freed */
	dh_rsp rsp = { .body = { 0 } }, *r = &rsp;
	dh_req q = { .id = DH_MSG_VDEC_CREATE, .conn_id = g_conn, .body = d, .body_size = s->quirk == Q_SHORT_BODY ? sizeof *d - 4 : sizeof *d,
	    .n_ports = 2, .ports = ports };
	__block int32_t st = DH_E_INVAL;
	int valid = ports[0] != MACH_PORT_NULL && ports[0] != MACH_PORT_DEAD && ports[1] != MACH_PORT_NULL && ports[1] != MACH_PORT_DEAD;
	ch->conn = g_conn;
	if (valid) {
		vdec_ctl_test_fail_step(g_fail_at); /* restarts the step count */
		dispatch_sync(g_ctlq, ^{
			atomic_store(&g_open_ch, ch);
			st = vdec_channel_ops.open(ch, &q, r, &ch->state);
			atomic_store(&g_open_ch, NULL);
		});
	}
	if (st) {
		LOCKED g_reserved -= ch->reserved;
		for (int i = 0; i < 2; i++)
			if (ports[i] != MACH_PORT_NULL && ports[i] != MACH_PORT_DEAD)
				mach_port_deallocate(mach_task_self(), ports[i]);
	} else {
		LOCKED ch->next = g_all, g_all = ch;
		s->ch = ch;
		s->rings = ch->rings;
		for (uint32_t i = 0; i < VDEC_REPLY_PORTS; i++)
			s->p[i] = r->ports[i].name;
	}
	kern_return_t kr = send_create_reply(so, st, r);
	if (st)
		free(ch);
	else if (kr)
		core_close(s), st = DH_E_PROVIDER_GONE;
	return st;
}

/* A control request as the core runs it. The kind answers with its return value, unless dh_take_reply() gave it the right: then the core
 * sends nothing, ignores the return value, and the channel owns the rights in ports. With a status other than DH_OK the core destroys
 * ports, and it drops the reply body: only the status is sent, the other words are 0. */
static int32_t core_control_ports(Sess *s, int32_t id, mach_port_t so, const mach_port_t *ports, uint32_t n_ports)
{
	dh_chan *ch = s->ch;
	uint32_t handle = 1;
	dh_req q = { .id = id, .conn_id = ch->conn, .body = &handle, .body_size = 4, .n_ports = n_ports, .ports = ports };
	dh_rsp rsp = { .body = { 0 } }, *r = &rsp;
	__block int32_t st;
	ch->reply = so;
	ch->took = 0;
	dispatch_sync(g_ctlq, ^{ st = vdec_channel_ops.control(ch, ch->state, &q, r); });
	if (ch->took && so)
		return st; /* the channel answers, and owns ports */
	uint32_t extra = st ? 0 : r->body[1];
	if (st)
		for (uint32_t i = 0; i < n_ports; i++)
			mach_port_deallocate(mach_task_self(), ports[i]);
	if (so)
		send_once(so, id + 100, st, &extra, 1);
	return st;
}

static int32_t core_control(Sess *s, int32_t id, mach_port_t so)
{
	return core_control_ports(s, id, so, NULL, 0);
}

#endif
