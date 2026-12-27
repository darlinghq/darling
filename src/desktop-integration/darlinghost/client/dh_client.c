// SPDX-License-Identifier: GPL-3.0-only
// libdarlinghost client: dh_connect/dh_disconnect over Mach messages, every other call DH_E_UNSUPPORTED in H0. One source, two builds:
// native arm64 guest library (private libSystem, resolves through bootstrap_look_up) and -DDH_HOST_SIDE (host libSystem, resolves once
// through dh_host_resolve, never looks up in dh_connect). Per A12 it never uses the thread's special reply port, mig_get_reply_port
// or the SYNC options: each call allocates its own reply receive right and destroys it.
#include "darlinghost.h"
#include "dh_proto.h"
#include <mach/mach.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#ifdef DH_HOST_SIDE
#include "darlinghost_host.h"
#include "dh_bootstrap_raw.h"
#else
extern kern_return_t bootstrap_look_up(mach_port_t bp, const char *name, mach_port_t *sp);
extern mach_port_t bootstrap_port;
#endif

#define SLOTS 64
#define CALL_MS 10000
#define SLOT_BITS 8
enum { S_FREE, S_RESERVED, S_LIVE };
static struct slot { uint32_t gen, state; int dead; mach_port_t port, client; } tab[SLOTS];
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
#ifdef DH_TEST_COUNTERS
uint32_t dh_test_lookups; // test only: number of bootstrap lookups made
#endif
#ifdef DH_HOST_SIDE
static mach_port_t host_svc;
static int resolve_called;
#endif

static mach_port_t self(void) { return mach_task_self(); }
static void drop_recv(mach_port_t p) { if (p != MACH_PORT_NULL) mach_port_mod_refs(self(), p, MACH_PORT_RIGHT_RECEIVE, -1); }
static void drop_send(mach_port_t p) { if (p != MACH_PORT_NULL) mach_port_deallocate(self(), p); }

// Strict decimal uint32: a leading digit, digits only up to the end, no overflow. Returns 0 on success.
static int parse_pv(const char *s, uint32_t *out)
{
	uint64_t v = 0;
	if (!s || *s < '0' || *s > '9') return -1;
	for (; *s; s++) {
		if (*s < '0' || *s > '9' || (v = v * 10 + (uint32_t)(*s - '0')) > 0xFFFFFFFFu) return -1;
	}
	*out = (uint32_t)v;
	return 0;
}

static int test_env(void) { const char *m = getenv("DH_PROVIDER_MODE"); return m && !strcmp(m, "test"); }
static const char *service_name(void)
{
	const char *s = getenv("DH_PROVIDER_SERVICE");
	return test_env() && s && *s ? s : "org.darlinghq.host";
}

static int32_t lookup(mach_port_t *svc)
{
#ifdef DH_TEST_COUNTERS
	__atomic_fetch_add(&dh_test_lookups, 1, __ATOMIC_RELAXED);
#endif
#ifdef DH_HOST_SIDE
	return dh_bs_look_up(bootstrap_port, service_name(), svc) ? DH_E_PROVIDER : DH_OK; // the host's global: no MIG call
#else
	return bootstrap_look_up(bootstrap_port, service_name(), svc) ? DH_E_PROVIDER : DH_OK;
#endif
}

#ifdef DH_HOST_SIDE
int32_t dh_host_resolve(void)
{
	uint32_t pv;
	mach_port_t svc = MACH_PORT_NULL;
	pthread_mutex_lock(&mu);
	int32_t r = resolve_called ? DH_E_INVAL : DH_OK;
	resolve_called = 1;
	pthread_mutex_unlock(&mu);
	if (r) return r;
	if (parse_pv(getenv("DH_PROVIDER_PIDVERSION"), &pv) || lookup(&svc)) return DH_E_PROVIDER;
	pthread_mutex_lock(&mu);
	host_svc = svc;
	pthread_mutex_unlock(&mu);
	return DH_OK;
}
#endif

static uint32_t handle_of(uint32_t i) { return (tab[i].gen << SLOT_BITS) | i; }
// Under mu: the live slot for a handle, or NULL.
static struct slot *find(uint32_t h)
{
	uint32_t i = h & ((1u << SLOT_BITS) - 1);
	return i < SLOTS && tab[i].state == S_LIVE && handle_of(i) == h ? &tab[i] : NULL;
}

// A message with only a header to the connection port, no reply, never blocks.
static kern_return_t send_simple(mach_port_t port, int32_t id)
{
	mach_msg_header_t h = { 0 };
	h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
	h.msgh_size = sizeof h; h.msgh_remote_port = port; h.msgh_id = id;
	kern_return_t kr = mach_msg(&h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof h, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
	if (kr == MACH_SEND_TIMED_OUT) drop_send(h.msgh_remote_port); // the kernel hands the copied right back in the header
	return kr;
}

// Handle validation plus the liveness probe: a dead connection port stays dead (DH_E_PROVIDER_GONE) for every later call.
static int32_t use(uint32_t conn)
{
	pthread_mutex_lock(&mu);
	struct slot *s = find(conn);
	int32_t r = !s ? DH_E_HANDLE : DH_OK;
	if (s && !s->dead && send_simple(s->port, DH_MSG_CONN_PING) == MACH_SEND_INVALID_DEST) s->dead = 1;
	if (s && s->dead) r = DH_E_PROVIDER_GONE;
	pthread_mutex_unlock(&mu);
	return r;
}

typedef union { mach_msg_header_t h; char b[256]; } rcv_t;

// Waits on the per-call reply right. 0 with the verified message in *m; else the DH_E_* to return. Any message that is not an
// acceptable reply is destroyed here.
static int32_t await_reply(mach_port_t rp, rcv_t *m, uint32_t pidversion)
{
	kern_return_t kr = mach_msg(&m->h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT),
	                            0, sizeof *m, rp, CALL_MS, MACH_PORT_NULL);
	if (kr == MACH_RCV_TIMED_OUT) return DH_E_TIMEOUT;
	if (kr) return DH_E_PROVIDER;
	if (m->h.msgh_id == MACH_NOTIFY_SEND_ONCE || m->h.msgh_id == MACH_NOTIFY_DEAD_NAME) { mach_msg_destroy(&m->h); return DH_E_PROVIDER_GONE; }
	const dh_msg_connect_reply *r = (const dh_msg_connect_reply *)m;
	const mach_msg_audit_trailer_t *t = (const mach_msg_audit_trailer_t *)(m->b + ((m->h.msgh_size + 3) & ~3u));
	if (m->h.msgh_id != DH_MSG_CONNECT_REPLY || m->h.msgh_size != sizeof *r || !(m->h.msgh_bits & MACH_MSGH_BITS_COMPLEX) ||
	    r->b.msgh_descriptor_count != 1 || t->msgh_trailer_type != MACH_MSG_TRAILER_FORMAT_0 || t->msgh_trailer_size < sizeof *t ||
	    t->msgh_audit.val[7] != pidversion) { mach_msg_destroy(&m->h); return DH_E_PROVIDER; }
	return DH_OK;
}

int32_t dh_connect(uint32_t api_version, uint32_t flags, uint32_t *conn, uint32_t *provider_version, uint32_t *provider_mode)
{
	uint32_t pv, idx = SLOTS;
	if (!conn || !provider_version || !provider_mode || (flags & ~(DH_OFFSCREEN | DH_TEST))) return DH_E_INVAL;
	if (parse_pv(getenv("DH_PROVIDER_PIDVERSION"), &pv)) return DH_E_PROVIDER;
	mach_port_t svc = MACH_PORT_NULL, client = MACH_PORT_NULL, rp = MACH_PORT_NULL, cport = MACH_PORT_NULL;
	int32_t r = DH_E_PROVIDER;
	pthread_mutex_lock(&mu);
	for (uint32_t i = 0; i < SLOTS && idx == SLOTS; i++) if (tab[i].state == S_FREE) idx = i;
	if (idx < SLOTS) tab[idx].state = S_RESERVED;
#ifdef DH_HOST_SIDE
	svc = host_svc; // cached by dh_host_resolve; never looked up here
#endif
	pthread_mutex_unlock(&mu);
	if (idx == SLOTS) return DH_E_LIMIT;
#ifdef DH_HOST_SIDE
	if (svc == MACH_PORT_NULL) goto out;
#else
	if (lookup(&svc)) goto out;
#endif
	if (mach_port_allocate(self(), MACH_PORT_RIGHT_RECEIVE, &client) || mach_port_allocate(self(), MACH_PORT_RIGHT_RECEIVE, &rp)) goto out;
	dh_msg_connect q = { 0 };
	q.h.msgh_bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE);
	q.h.msgh_size = sizeof q; q.h.msgh_remote_port = svc; q.h.msgh_local_port = rp; q.h.msgh_id = DH_MSG_CONNECT;
	q.b.msgh_descriptor_count = 1;
	q.client = (mach_msg_port_descriptor_t){ .name = client, .disposition = MACH_MSG_TYPE_MAKE_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	q.body = (dh_connect_body){ api_version, flags };
	kern_return_t kr = mach_msg(&q.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof q, 0, MACH_PORT_NULL, CALL_MS, MACH_PORT_NULL);
	if (kr == MACH_SEND_TIMED_OUT || kr == MACH_SEND_INTERRUPTED) { // both hand every right back; the private libSystem does not retry after a signal
		mach_msg_destroy(&q.h);
		if (MACH_MSGH_BITS_LOCAL(q.h.msgh_bits) == MACH_MSG_TYPE_MOVE_SEND_ONCE) drop_send(q.h.msgh_local_port); // the unsent reply right comes back to us
		if (kr == MACH_SEND_TIMED_OUT) r = DH_E_TIMEOUT;
		goto out;
	}
	if (kr) goto out; // the right is not consumed on failure but the receive right is all we own, destroyed below
	rcv_t m;
	// Send-once and dead-name notifications on the reply right are unauthenticated: a squatter holding the service receive right can turn
	// DH_E_PROVIDER into DH_E_PROVIDER_GONE. No connection results, so trust holds.
	if ((r = await_reply(rp, &m, pv))) goto out;
	if (MACH_PORT_VALID(m.h.msgh_remote_port)) { drop_send(m.h.msgh_remote_port); m.h.msgh_remote_port = MACH_PORT_NULL; } // a right the provider put in the header
	const dh_msg_connect_reply *rep = (const dh_msg_connect_reply *)&m;
	cport = rep->conn.name;
	if (rep->body.status) {
		int32_t st = rep->body.status;
		if (st == DH_E_VERSION) *provider_version = rep->body.provider_version;
		r = st < 0 && st >= DH_E_PROVIDER_GONE ? st : DH_E_PROVIDER;
		goto drop_reply;
	}
	r = DH_E_PROVIDER;
	if (rep->conn.type != MACH_MSG_PORT_DESCRIPTOR || rep->conn.disposition != MACH_MSG_TYPE_MOVE_SEND || !MACH_PORT_VALID(cport)) { cport = MACH_PORT_NULL; goto drop_reply; }
	// Refuse any mode bit the caller did not ask for, so a production client never attaches to a test provider.
	uint32_t allowed = ((flags & DH_OFFSCREEN) ? DH_MODE_OFFSCREEN : 0) | (((flags & DH_TEST) || test_env()) ? DH_MODE_TEST | DH_MODE_OFFSCREEN : 0);
	if (rep->body.provider_mode & ~allowed) { send_simple(cport, DH_MSG_DISCONNECT); goto out; }
	*provider_version = rep->body.provider_version; *provider_mode = rep->body.provider_mode;
	pthread_mutex_lock(&mu);
	tab[idx].gen = (tab[idx].gen + 1) & 0xFFFFFFu ? (tab[idx].gen + 1) & 0xFFFFFFu : 1;
	tab[idx].state = S_LIVE; tab[idx].dead = 0; tab[idx].port = cport; tab[idx].client = client;
	*conn = handle_of(idx);
	pthread_mutex_unlock(&mu);
	idx = SLOTS; cport = client = MACH_PORT_NULL; r = DH_OK; // now owned by the table
	goto out;
drop_reply:
	cport = MACH_PORT_NULL; // the provider sent no usable right; a refused reply carries a NULL name
	mach_msg_destroy(&m.h);
out:
	drop_recv(rp); drop_recv(client); drop_send(cport);
#ifndef DH_HOST_SIDE
	drop_send(svc);
#endif
	if (idx < SLOTS) { pthread_mutex_lock(&mu); tab[idx].state = S_FREE; pthread_mutex_unlock(&mu); }
	return r;
}

int32_t dh_disconnect(uint32_t conn)
{
	pthread_mutex_lock(&mu);
	struct slot *s = find(conn);
	if (!s) { pthread_mutex_unlock(&mu); return DH_E_HANDLE; }
	mach_port_t port = s->port, client = s->client;
	int dead = s->dead;
	s->state = S_FREE; s->port = s->client = MACH_PORT_NULL; // the generation advances at the next connect, so this handle is stale at once
	pthread_mutex_unlock(&mu);
	kern_return_t kr = dead ? MACH_SEND_INVALID_DEST : send_simple(port, DH_MSG_DISCONNECT);
	drop_send(port); drop_recv(client);
	return kr == MACH_SEND_INVALID_DEST ? DH_E_PROVIDER_GONE : DH_OK;
}

// Every channel call in H0: the NULL-buffer rule, handle validation, then unsupported.
static int32_t chan(uint32_t conn, const void *buf, uint32_t n)
{
	int32_t r = buf || !n ? use(conn) : DH_E_INVAL;
	return r ? r : DH_E_UNSUPPORTED;
}
int32_t dh_doorbell_port(uint32_t conn, uint32_t ch, uint32_t *port_name) { return chan(conn, 0, 0); }
int32_t dh_window_create(uint32_t conn, const dh_window_desc *d, uint32_t *win) { return chan(conn, 0, 0); }
int32_t dh_window_set(uint32_t conn, uint32_t win, uint32_t what, const dh_window_desc *d, const void *utf8, uint32_t buf_bytes) { return chan(conn, utf8, buf_bytes); }
int32_t dh_window_destroy(uint32_t conn, uint32_t win) { return chan(conn, 0, 0); }
int32_t dh_screen_info(uint32_t conn, uint32_t index, dh_screen_info_t *out) { return chan(conn, 0, 0); }
int32_t dh_present(uint32_t conn, uint32_t win, const dh_present_desc *pd, const void *pixels, uint32_t buf_bytes, const dh_rect *rects, uint32_t n_rects) { return !rects && n_rects ? DH_E_INVAL : n_rects > DH_MAX_RECTS ? DH_E_LIMIT : chan(conn, pixels, buf_bytes); }
int32_t dh_next_event(uint32_t conn, uint32_t win, dh_event *ev, uint32_t timeout_us) { return chan(conn, 0, 0); }
int32_t dh_readback(uint32_t conn, uint32_t win, void *out, uint32_t buf_bytes, uint32_t stride_px, uint32_t *w, uint32_t *h, uint32_t *present_count) { return chan(conn, out, buf_bytes); }
int32_t dh_inject_event(uint32_t conn, uint32_t win, const dh_event *ev) { return chan(conn, 0, 0); }
int32_t dh_test_readback(uint32_t conn, const dh_test_target *t, void *out, uint32_t buf_bytes, uint32_t stride_px, uint32_t *w, uint32_t *h, uint32_t *present_count) { return chan(conn, out, buf_bytes); }
int32_t dh_test_inject(uint32_t conn, const dh_test_target *t, const dh_event *ev) { return chan(conn, 0, 0); }
int32_t dh_audio_open(uint32_t conn, dh_audio_desc *d, uint32_t *ch) { return chan(conn, 0, 0); }
int32_t dh_audio_write(uint32_t conn, uint32_t ch, const void *frames, uint32_t buf_bytes, uint32_t timeout_us, uint32_t *frames_written) { return chan(conn, frames, buf_bytes); }
int32_t dh_audio_clock(uint32_t conn, uint32_t ch, dh_audio_clock_t *out) { return chan(conn, 0, 0); }
int32_t dh_audio_read_offscreen(uint32_t conn, uint32_t ch, void *out, uint32_t buf_bytes, uint32_t *frames) { return chan(conn, out, buf_bytes); }
int32_t dh_audio_close(uint32_t conn, uint32_t ch) { return chan(conn, 0, 0); }
int32_t dh_vdec_create(uint32_t conn, const dh_vdec_desc *d, const void *extradata, uint32_t buf_bytes, uint32_t *s) { return chan(conn, extradata, buf_bytes); }
int32_t dh_vdec_submit(uint32_t conn, uint32_t s, const dh_vdec_record *r, const void *payload, uint32_t buf_bytes, uint32_t timeout_us) { return chan(conn, payload, buf_bytes); }
int32_t dh_vdec_next(uint32_t conn, uint32_t s, dh_vdec_frame *f, uint32_t timeout_us) { return chan(conn, 0, 0); }
int32_t dh_vdec_copy_frame(uint32_t conn, uint32_t s, uint32_t slot, void *dst, uint32_t buf_bytes, const dh_plane_layout *layout) { return chan(conn, dst, buf_bytes); }
int32_t dh_vdec_release(uint32_t conn, uint32_t s, uint32_t slot) { return chan(conn, 0, 0); }
int32_t dh_vdec_flush(uint32_t conn, uint32_t s, uint32_t token_lo, uint32_t token_hi, uint32_t timeout_us) { return chan(conn, 0, 0); }
int32_t dh_vdec_destroy(uint32_t conn, uint32_t s) { return chan(conn, 0, 0); }
int32_t dh_map(uint32_t conn, uint32_t ch, uint32_t region, uint32_t flags, uint32_t *addr_lo, uint32_t *addr_hi, uint32_t *len) { return chan(conn, 0, 0); }
int32_t dh_sync(uint32_t conn, uint32_t ch, uint32_t region, uint32_t dir, uint32_t offset, uint32_t bytes) { return chan(conn, 0, 0); }
int32_t dh_unmap(uint32_t conn, uint32_t ch, uint32_t region) { return chan(conn, 0, 0); }
