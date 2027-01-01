/* SPDX-License-Identifier: GPL-3.0-only */
/* The vdec channel's ops table: CREATE allocates and returns the memory and doorbells, START hands the engine to its own threads
 * and answers later, close shuts down on a background queue. open, control, close and stats run on the control queue, which serves
 * every guest, so none of them waits for VideoToolbox or a join. */

#include "vdec_ctl.h"
#include "vdec_proto.h"
#include "vdec_rings.h"

#include <dispatch/dispatch.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct vsess vsess;
struct vsess {
	dh_chan *ch;
	vsess *next, *prev; /* control queue only */
	uint8_t *ring_mem, *slot_mem;
	uint64_t ring_total, slots_total;
	uint32_t conn, ring_bytes, slots, slot_bytes, low_latency;
	vdec_out_fmt fmt;
	dh_pbell bell[2];      /* the bitstream and release doorbells the guest rings */
	mach_port_t guest[2]; /* the guest's space and descriptor send rights, one dealloc each even when they are the same name */
	vdec_rings *rings;
	vdec_engine *engine;
	int started;
	atomic_uint reply; /* the START reply right until someone answers: the swap decides who */
	atomic_int vt_up;
};

/* Sessions, not bytes: each one holds engine threads and a VideoToolbox session. The numbers are VDEC_MAX_PER_CONN and VDEC_MAX_TOTAL
 * (vdec_ctl.h). A place is taken in open() and given back when the teardown has ended, just before dh_chan_closed: a guest that
 * destroys and creates in a loop, or disconnects and reconnects (a new conn_id), cannot pass the caps while old sessions are still
 * closing. place_take and place_give are the only code that knows the limits, so a per-process limit is one more test in place_take.
 * A leaf mutex guards the places; a connection's entry is gone with its last session. */
static pthread_mutex_t g_places_lock = PTHREAD_MUTEX_INITIALIZER;
static struct { uint32_t conn, n; } g_conns[VDEC_MAX_TOTAL];
static uint32_t g_places;
static vsess *g_live; /* control queue only */
static atomic_int g_vt_sessions;
static atomic_uint g_bad_releases;

#ifdef DH_TEST_HOOKS
static atomic_int g_fail_at, g_steps;
void vdec_ctl_test_fail_step(int n)
{
	atomic_store(&g_steps, 0);
	atomic_store(&g_fail_at, n);
}
static vdec_engine_cfg g_last_cfg;
vdec_engine_cfg vdec_ctl_test_last_cfg(void)
{
	return g_last_cfg;
}
static atomic_int g_fail_close_thread;
void vdec_ctl_test_fail_close_thread(int on)
{
	atomic_store(&g_fail_close_thread, on);
}
int vdec_ctl_test_steps(void)
{
	return atomic_load(&g_steps);
}
/* Each allocation in open() is one numbered step: the test makes step n fail, and reads how many steps ran. */
static int step_fails(void)
{
	int n = atomic_fetch_add(&g_steps, 1) + 1;
	return atomic_load(&g_fail_at) == n;
}
#else
static int step_fails(void)
{
	return 0;
}
#endif

static uint64_t align_up(uint64_t v, uint64_t a)
{
	return (v + a - 1) / a * a;
}

static int fmt_of(uint32_t f, vdec_out_fmt *out)
{
	switch (f) {
	case DH_VPIX_420V: *out = VDEC_OUT_420V; return 1;
	case DH_VPIX_420F: *out = VDEC_OUT_420F; return 1;
	case DH_VPIX_BGRA: *out = VDEC_OUT_BGRA; return 1;
	}
	return 0;
}

/* Planes at 64-byte rows, as the engine lays them out, rounded to the region granule. */
static uint64_t slot_bytes_for(uint64_t w, uint64_t h, int bgra)
{
	uint64_t n = bgra ? align_up(w * 4, 64) * h : align_up(w, 64) * h + align_up((w + 1) / 2 * 2, 64) * ((h + 1) / 2);
	return align_up(n, VDEC_REGION_GRANULE);
}

static int place_take(uint32_t conn)
{
	int ok = 0;
	pthread_mutex_lock(&g_places_lock);
	uint32_t i = 0, free_i = VDEC_MAX_TOTAL;
	for (; i < VDEC_MAX_TOTAL && !(g_conns[i].n && g_conns[i].conn == conn); i++)
		if (!g_conns[i].n && free_i == VDEC_MAX_TOTAL)
			free_i = i;
	if (g_places < VDEC_MAX_TOTAL && (i == VDEC_MAX_TOTAL ? free_i < VDEC_MAX_TOTAL : g_conns[i].n < VDEC_MAX_PER_CONN)) {
		if (i == VDEC_MAX_TOTAL)
			g_conns[i = free_i].conn = conn;
		g_conns[i].n++;
		g_places++;
		ok = 1;
	}
	pthread_mutex_unlock(&g_places_lock);
	return ok;
}

static void place_give(uint32_t conn)
{
	pthread_mutex_lock(&g_places_lock);
	for (uint32_t i = 0; i < VDEC_MAX_TOTAL; i++)
		if (g_conns[i].n && g_conns[i].conn == conn) {
			g_conns[i].n--;
			g_places--;
			break;
		}
	pthread_mutex_unlock(&g_places_lock);
}

static void drop_send(mach_port_t p)
{
	if (p)
		mach_port_deallocate(mach_task_self(), p);
}

static void vm_free(void *p, uint64_t n)
{
	if (p)
		mach_vm_deallocate(mach_task_self(), (mach_vm_address_t)(uintptr_t)p, n);
}

static void sess_free(vsess *s)
{
	vm_free(s->ring_mem, s->ring_total);
	vm_free(s->slot_mem, s->slots_total);
	dh_pbell_close(&s->bell[0]);
	dh_pbell_close(&s->bell[1]);
	drop_send(s->guest[0]);
	drop_send(s->guest[1]);
	free(s);
}

/* Fresh zero-filled memory as a named entry, mapped here. Not mach_vm_allocate: an entry made over an allocation above 128 MiB
 * comes back short. */
static kern_return_t region_new(uint64_t n, uint8_t **map, mach_port_t *ent)
{
	memory_object_size_t sz = n;
	mach_port_t e = MACH_PORT_NULL;
	mach_vm_address_t a = 0;
	if (step_fails() || mach_make_memory_entry_64(mach_task_self(), &sz, 0, VM_PROT_READ | VM_PROT_WRITE | MAP_MEM_NAMED_CREATE, &e,
	    MACH_PORT_NULL))
		return KERN_FAILURE;
	if (sz != n || step_fails() || mach_vm_map(mach_task_self(), &a, n, 0, VM_FLAGS_ANYWHERE, e, 0, FALSE,
	    VM_PROT_READ | VM_PROT_WRITE, VM_PROT_READ | VM_PROT_WRITE, VM_INHERIT_NONE)) {
		drop_send(e);
		return KERN_FAILURE;
	}
	*map = (uint8_t *)(uintptr_t)a;
	*ent = e;
	return KERN_SUCCESS;
}

/* A read-only entry over part of a parent entry: the guest can never get write access to a slot. */
static kern_return_t slot_entry_new(mach_port_t parent, uint64_t off, uint64_t n, mach_port_t *out)
{
	memory_object_size_t sz = n;
	if (step_fails() || mach_make_memory_entry_64(mach_task_self(), &sz, off, VM_PROT_READ, out, parent))
		return KERN_FAILURE;
	if (sz != n) {
		drop_send(*out);
		*out = MACH_PORT_NULL;
		return KERN_FAILURE;
	}
	return KERN_SUCCESS;
}

#if defined(DH_TEST_HOOKS) || defined(VDEC_TEST_BELL_OK)
/* Tests that play guest and provider in one process hold the doorbells' receive rights themselves, which the real check refuses. */
int (*vdec_test_bell_ok)(mach_port_t);
#define BELL_OK(p) (vdec_test_bell_ok ? vdec_test_bell_ok(p) : dh_bell_target_ok(p))
#else
#define BELL_OK(p) dh_bell_target_ok(p)
#endif

static int32_t vdec_open(dh_chan *ch, const dh_req *q, dh_rsp *r, void **state)
{
	if (q->id != DH_MSG_VDEC_CREATE || q->body_size != sizeof(dh_vdec_desc) || q->n_ports != 2 || !q->ports[0] || !q->ports[1])
		return DH_E_INVAL;
	/* The guest supplies both doorbells, and a send to a kernel object (a memory entry, the task or host port) ends the sender with
	 * EXC_GUARD. So each is checked once, here, before anything is taken or sent. The core releases the rights on a refusal. */
	if (!BELL_OK(q->ports[0]) || !BELL_OK(q->ports[1]))
		return DH_E_INVAL;
	dh_vdec_desc d;
	memcpy(&d, q->body, sizeof d);
	vdec_out_fmt fmt;
	if (d.codec != DH_VCODEC_AVC1)
		return DH_E_UNSUPPORTED;
	if (!fmt_of(d.out_format, &fmt))
		return DH_E_UNSUPPORTED;
	if ((d.flags & ~DH_VDEC_LOW_LATENCY) || !d.w || !d.h || d.w > VDEC_DIM_MAX || d.h > VDEC_DIM_MAX)
		return DH_E_INVAL;
	uint32_t ring = d.ring_bytes ? d.ring_bytes : VDEC_RING_DEFAULT, slots = d.slots ? d.slots : VDEC_SLOTS_DEFAULT;
	if (ring < VDEC_RING_MIN || ring > VDEC_RING_MAX || (ring & (ring - 1)) || slots < VDEC_SLOTS_MIN || slots > VDEC_MAX_SLOTS)
		return DH_E_INVAL;
	uint64_t slot_bytes = slot_bytes_for(d.w, d.h, fmt == VDEC_OUT_BGRA), ring_total = vdec_rings_total_bytes(ring, slots);
	if (!ring_total)
		return DH_E_INVAL;
	if (slot_bytes > VDEC_SLOT_MAX)
		return DH_E_LIMIT;
	if (!place_take(q->conn_id))
		return DH_E_LIMIT;
	int32_t st = dh_chan_reserve(ch, ring_total + slot_bytes * slots + vdec_rings_private_bytes(ring)); /* before anything is allocated */
	if (st) {
		place_give(q->conn_id);
		return st;
	}

	vsess *s = calloc(1, sizeof *s);
	mach_port_t ent[VDEC_REPLY_PORTS] = { 0 }, parent = MACH_PORT_NULL;
	if (!s) {
		place_give(q->conn_id);
		return DH_E_PROVIDER;
	}
	s->ch = ch;
	s->conn = q->conn_id;
	s->ring_total = ring_total;
	s->slots_total = slot_bytes * slots;
	s->ring_bytes = ring;
	s->slots = slots;
	s->slot_bytes = (uint32_t)slot_bytes;
	s->low_latency = (d.flags & DH_VDEC_LOW_LATENCY) != 0;
	s->fmt = fmt;
	/* Two memory objects, never two slices of one: the cache mode belongs to the whole object, so one page the guest may write (the
	 * rings) would let it change the mode of the slots too, and our unaligned row copies into them would end the provider. */
	if (region_new(ring_total, &s->ring_mem, &ent[VDEC_RP_RING]) || region_new(s->slots_total, &s->slot_mem, &parent))
		goto fail;
	if (step_fails() || dh_pbell_open(&s->bell[0]) || step_fails() || dh_pbell_open(&s->bell[1]))
		goto fail;
	vdec_rings_cfg rc = { .ring_base = s->ring_mem, .ring_total = ring_total, .slots_base = s->slot_mem, .ring_bytes = ring, .slots = slots,
	    .slot_bytes = s->slot_bytes, .bitstream = s->bell[0], .release = s->bell[1], .space_tx = q->ports[0], .desc_tx = q->ports[1] };
	if (step_fails() || vdec_rings_create(&rc, &s->rings))
		goto fail;
	for (uint32_t i = 0; i < slots; i++)
		if (slot_entry_new(parent, (uint64_t)i * s->slot_bytes, s->slot_bytes, &ent[VDEC_RP_SLOT0 + i]))
			goto fail;
	drop_send(parent);
	s->guest[0] = q->ports[0]; /* the channel owns the guest's rights from here, and releases them in close */
	s->guest[1] = q->ports[1];
	for (uint32_t i = VDEC_RP_RING; i < VDEC_REPLY_PORTS; i++) {
		r->ports[i].name = ent[i];
		r->ports[i].disposition = MACH_MSG_TYPE_MOVE_SEND;
	}
	r->ports[VDEC_RP_BITSTREAM].name = s->bell[0].tx;
	r->ports[VDEC_RP_BITSTREAM].disposition = MACH_MSG_TYPE_COPY_SEND; /* the provider keeps its own send right */
	r->ports[VDEC_RP_RELEASE].name = s->bell[1].tx;
	r->ports[VDEC_RP_RELEASE].disposition = MACH_MSG_TYPE_COPY_SEND;
	r->body[2] = ring;
	r->body[3] = slots;
	r->body[4] = s->slot_bytes;
	r->body[5] = (uint32_t)ring_total;
	s->next = g_live;
	if (g_live)
		g_live->prev = s;
	g_live = s;
	*state = s;
	return DH_OK;
fail:
	drop_send(parent);
	for (uint32_t i = 0; i < VDEC_REPLY_PORTS; i++)
		drop_send(ent[i]);
	if (s->rings)
		vdec_rings_destroy(s->rings);
	sess_free(s); /* the core destroys q->ports and gives the reserved bytes back */
	place_give(q->conn_id);
	return DH_E_PROVIDER;
}

static void on_started(void *ctx, int32_t status, int32_t host_status)
{
	vsess *s = ctx;
	if (!status) {
		atomic_store(&s->vt_up, 1);
		atomic_fetch_add(&g_vt_sessions, 1);
	}
	mach_port_t r = atomic_exchange(&s->reply, MACH_PORT_NULL);
	uint32_t extra = (uint32_t)host_status;
	if (r)
		dh_late_reply(r, DH_MSG_VDEC_START_REPLY, status, &extra, 1);
}

static int32_t vdec_control(dh_chan *ch, void *state, const dh_req *q, dh_rsp *r)
{
	(void)r;
	vsess *s = state;
	/* START's row has no descriptors, but a kind must not depend on that: a right that came with the request is the core's to destroy
	 * only while the reply right is not taken, so refuse before dh_take_reply(). */
	/* At most one held reply per channel: a second START is refused here, before dh_take_reply, so the core needs no cap of its own. */
	if (q->id != DH_MSG_VDEC_START || q->n_ports || s->started || !vdec_rings_has_record0(s->rings))
		return DH_E_INVAL;
	mach_port_t reply = dh_take_reply(ch);
	if (!reply)
		return DH_E_INVAL; /* nobody to answer */
	s->started = 1;
	atomic_store(&s->reply, reply);
	vdec_io io;
	vdec_rings_io(s->rings, &io);
	vdec_engine_cfg cfg = { s->slots, s->slot_bytes, s->fmt, (int)s->low_latency };
#ifdef DH_TEST_HOOKS
	g_last_cfg = cfg;
#endif
	vdec_engine *e = NULL;
	if (vdec_engine_create(&cfg, &io, on_started, s, &e)) {
		reply = atomic_exchange(&s->reply, MACH_PORT_NULL); /* no thread runs, so this is ours */
		uint32_t zero = 0;
		if (reply)
			dh_late_reply(reply, DH_MSG_VDEC_START_REPLY, DH_E_PROVIDER, &zero, 1);
		return DH_E_PROVIDER;
	}
	s->engine = e;
	/* Without the bell thread a release or a consumed descriptor is noticed at the engine's next 100 ms slice: slower, not wrong. */
	(void)vdec_rings_bind(s->rings, e);
	return DH_OK; /* ignored: the reply is the engine's */
}

static dispatch_queue_t close_queue(void)
{
	static dispatch_queue_t q;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ q = dispatch_queue_create("dh.vdec.close", DISPATCH_QUEUE_CONCURRENT); });
	return q;
}

static void teardown(vsess *s)
{
	dh_chan *ch = s->ch;
	if (s->rings)
		vdec_rings_unbind(s->rings); /* before the engine is freed: the bell thread pokes it */
	if (s->engine) {
		vdec_engine_stats st;
		vdec_engine_close_stats(s->engine, &st); /* a release counted while the engine drains is counted too */
		atomic_fetch_add(&g_bad_releases, st.bad_release);
	}
	if (atomic_load(&s->vt_up))
		atomic_fetch_sub(&g_vt_sessions, 1);
	if (s->rings)
		vdec_rings_destroy(s->rings);
	uint32_t conn = s->conn;
	sess_free(s);
	place_give(conn); /* the last thing before the core hears of it */
	dh_chan_closed(ch);
}

static void *teardown_main(void *p)
{
	teardown(p);
	return NULL;
}

static void vdec_close(dh_chan *ch, void *state)
{
	(void)ch;
	vsess *s = state;
	if (s->prev)
		s->prev->next = s->next;
	else
		g_live = s->next;
	if (s->next)
		s->next->prev = s->prev;
	mach_port_t r = atomic_exchange(&s->reply, MACH_PORT_NULL);
	if (r) {
		uint32_t zero = 0;
		dh_late_reply(r, DH_MSG_VDEC_START_REPLY, DH_E_DISCONNECTED, &zero, 1);
	}
	/* A thread of its own: a drain can take 2 s, and the shared pool also runs everyone else's VideoToolbox work. */
	pthread_t t;
	pthread_attr_t at;
	pthread_attr_init(&at);
	pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
	int bad;
#ifdef DH_TEST_HOOKS
	bad = atomic_load(&g_fail_close_thread) ? -1 : pthread_create(&t, &at, teardown_main, s);
#else
	bad = pthread_create(&t, &at, teardown_main, s);
#endif
	pthread_attr_destroy(&at);
	if (bad)
		dispatch_async(close_queue(), ^{ teardown(s); });
}

/* bad_release: the total of the sessions that are ended, plus that of the live ones. A session that is closing is in neither: close() takes
 * it off the list at once and its count joins the total when its teardown ends (a drain can take 2 s). So for that time the number can be
 * low; it is a diagnostic and complete again afterwards. */
static int vdec_stats(char *buf, size_t n)
{
	unsigned sessions, bad = atomic_load(&g_bad_releases);
	pthread_mutex_lock(&g_places_lock);
	sessions = g_places; /* every session until its teardown has ended */
	pthread_mutex_unlock(&g_places_lock);
	for (vsess *s = g_live; s; s = s->next) {
		if (s->engine) {
			vdec_engine_stats st;
			vdec_engine_stats_get(s->engine, &st);
			bad += st.bad_release;
		}
	}
	return snprintf(buf, n, "sessions=%u threads=%d vt_sessions=%d bad_release=%u", sessions, vdec_engine_live_threads() + vdec_rings_live_threads(),
	    atomic_load(&g_vt_sessions), bad);
}

const dh_channel_ops vdec_channel_ops = {
	"vdec", DH_ID_VDEC_FIRST, DH_ID_VDEC_LAST, DH_MSG_VDEC_CREATE, DH_MSG_VDEC_DESTROY,
	vdec_schema, sizeof vdec_schema / sizeof vdec_schema[0],
	vdec_open, vdec_control, vdec_close, vdec_stats,
};
