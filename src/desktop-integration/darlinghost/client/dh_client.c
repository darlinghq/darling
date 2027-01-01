// SPDX-License-Identifier: GPL-3.0-only
// libdarlinghost client: dh_connect/dh_disconnect over Mach messages; the channel calls are DH_E_UNSUPPORTED here, except dh_map, dh_sync, dh_unmap and dh_doorbell_port (dh_client_chan.c). One source, two builds:
// native arm64 guest library (private libSystem, resolves through bootstrap_look_up) and -DDH_HOST_SIDE (host libSystem, resolves once
// through dh_host_resolve, never looks up in dh_connect). Per A12 it never uses the thread's special reply port, mig_get_reply_port
// or the SYNC options: each call allocates its own reply receive right and destroys it (dh_client_call.h).
#include "darlinghost.h"
#include "dh_client_call.h"
#include "dh_client_chan.h"
#include <mach/mach_time.h>
#include <pthread.h>
#include <sched.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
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
// Closes that could not be sent (the provider's queue was full): at most KEPT_MAX of at most KEPT_BYTES, no descriptors. The provider's queue for a connection holds 5 messages (the
// kernel's default limit of a port), so a close is kept only when the provider is behind by that much. LATE_MAX: the reply ports of timed-out requests that create something.
#define KEPT_MAX 32
#define KEPT_BYTES 64
#define LATE_MAX 8
enum { S_FREE, S_RESERVED, S_LIVE };
static struct slot { uint32_t gen, state, pidversion; int dead, notice; mach_port_t port, client; int stalled; mach_port_t probe; uint32_t nkept, nlate; uint8_t kept_len[KEPT_MAX]; uint8_t kept[KEPT_MAX][KEPT_BYTES]; struct { mach_port_t rp; int32_t open_id, destroy_id; uint32_t n_desc, destroy_size; } late[LATE_MAX]; } tab[SLOTS]; // notice: the provider said it ended the connection; stalled: see dh_call_ms, probe: the reply port of the PING that is waiting for its answer
// Mirror of the slot for dh_conn_recoveries, which takes no lock while the connection is not marked: g_handle the live handle (0: none), g_stalled the mark, g_recov the count of recoveries.
static uint32_t g_handle[SLOTS], g_stalled[SLOTS], g_recov[SLOTS];
#define PING_MS 100 // how long a request that timed out waits for the answer to the PING
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
#ifdef DH_TEST_COUNTERS
uint32_t dh_test_lookups; // test only: number of bootstrap lookups made
uint32_t dh_test_fork_resets; // test only: how many times this process reset its tables after a fork
void (*dh_test_lock_hook)(int which); // test only: called right after the table lock is taken (0: the channel table, 1: the connection slots), to hold it while a test forks
uint32_t dh_test_call_ms = CALL_MS; // test only: the time limit of a call
#undef CALL_MS
#define CALL_MS dh_test_call_ms
#endif
#ifdef DH_TEST_COUNTERS
#define LOCK_HOOK(w) do { if (dh_test_lock_hook) dh_test_lock_hook(w); } while (0)
#else
#define LOCK_HOOK(w) ((void)0)
#endif
#ifdef DH_HOST_SIDE
static mach_port_t host_svc;
static int resolve_called;
#endif

static mach_port_t self(void) { return mach_task_self(); }

// fork: see dh_client_call.h. owner: the pid that claimed the reset, done: the pid whose reset has finished. Only a CAS winner resets; a thread that lost waits for done.
static pid_t fk_owner, fk_done, fk_in; // fk_in: the pid whose reset is at the hooks, run by fk_thr
static pthread_t fk_thr;
static void (*fk_hooks[DH_FORK_HOOKS])(void);
#ifdef DH_TEST_COUNTERS
void (*dh_test_hook_slot(int i))(void) { return i >= 0 && i < DH_FORK_HOOKS ? __atomic_load_n(&fk_hooks[i], __ATOMIC_ACQUIRE) : 0; } // test only: what slot i holds
#endif
int32_t dh_fork_hook(void (*fn)(void))
{
	dh_fork_check(); // the process is claimed first: a hook registered before the first client call is there when a fork comes, and is not run by that first call
	for (int i = 0; i < DH_FORK_HOOKS; i++) {
		void (*o)(void) = __atomic_load_n(&fk_hooks[i], __ATOMIC_ACQUIRE);
		if (o == fn) return DH_OK; // the same function twice counts once
		if (!o && __atomic_compare_exchange_n(&fk_hooks[i], &o, fn, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return DH_OK;
		if (o == fn) return DH_OK;
	}
	return DH_E_LIMIT; // full: the kind sees it
}
void dh_fork_check(void)
{
	pid_t me = getpid(), o = __atomic_load_n(&fk_owner, __ATOMIC_ACQUIRE);
	if (__atomic_load_n(&fk_done, __ATOMIC_ACQUIRE) == me) return;
	if (o != me && __atomic_compare_exchange_n(&fk_owner, &o, me, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
		if (o) { // a process that used the client before: this is a child of a fork (a process that never did has nothing of a parent's, the first call only claims it)
			pthread_mutex_t fresh = PTHREAD_MUTEX_INITIALIZER;
#ifdef DH_TEST_COUNTERS
			__atomic_fetch_add(&dh_test_fork_resets, 1, __ATOMIC_RELAXED);
#endif
			mu = fresh; // no other thread of this process exists that could hold it: a lock of the parent's copy may be held for ever
			for (int i = 0; i < SLOTS; i++) { uint32_t g = tab[i].gen; tab[i] = (struct slot){ .gen = g }; g_handle[i] = g_stalled[i] = g_recov[i] = 0; } // the parent's ports (the kept PING ports too) are not released, the generation stays
#ifdef DH_HOST_SIDE
			resolve_called = 0; host_svc = MACH_PORT_NULL;
#endif
			dh_cchan_reset_child();
			fk_thr = pthread_self(); __atomic_store_n(&fk_in, me, __ATOMIC_RELEASE); // the tables are fresh now: a hook may call the client, on this thread only
			for (int i = 0; i < DH_FORK_HOOKS; i++) { void (*f)(void) = __atomic_load_n(&fk_hooks[i], __ATOMIC_ACQUIRE); if (f) f(); if (getpid() != me) { dh_fork_check(); return; } } // a hook forked, and this is its child: it has a reset of its own
		}
		__atomic_store_n(&fk_done, me, __ATOMIC_RELEASE);
	} else while (__atomic_load_n(&fk_done, __ATOMIC_ACQUIRE) != me) {
		if (__atomic_load_n(&fk_in, __ATOMIC_ACQUIRE) == me && pthread_equal(fk_thr, pthread_self())) return; // a hook of the reset calls the client
		sched_yield();
	}
}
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
	dh_fork_check();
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

#ifdef DH_TEST_COUNTERS
// test only: a new send right to the client port of a connection, for forged notices; MACH_PORT_NULL if there is none
mach_port_t dh_test_client_port(uint32_t conn)
{
	mach_port_t p = MACH_PORT_NULL;
	dh_fork_check();
	pthread_mutex_lock(&mu);
	struct slot *s = find(conn);
	if (s && !mach_port_insert_right(self(), s->client, s->client, MACH_MSG_TYPE_MAKE_SEND)) p = s->client;
	pthread_mutex_unlock(&mu);
	return p;
}
#endif

#ifdef DH_TEST_COUNTERS
// test only: how many closes of a connection are kept (the provider's queue was full), and how many late reply ports
uint32_t dh_test_kept(uint32_t conn, uint32_t which) { uint32_t n = 0; dh_fork_check(); pthread_mutex_lock(&mu); struct slot *s = find(conn); if (s) n = which ? s->nlate : s->nkept; pthread_mutex_unlock(&mu); return n; }
#endif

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

// Under mu. Looks, without waiting, for the provider's notice that it ended the connection by policy. The client has no thread to wait for it: this runs when a
// call fails, is refused or finds the connection port dead. The notice is sent before the connection port dies, so it is there by then. Every message is
// destroyed; only one from the provider's pidversion, of exactly the notice's shape, counts. A notice lost to a full client queue is never seen:
// the connection then reads as DH_E_PROVIDER_GONE.
static void poll_notice(struct slot *s)
{
	dh_reply_buf m;
	for (int i = 0; i < 64 && !s->notice && s->client != MACH_PORT_NULL; i++) {
		kern_return_t kr = mach_msg(&m.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT),
		                            0, sizeof m, s->client, 0, MACH_PORT_NULL);
		if (kr == MACH_RCV_TOO_LARGE) continue; // the kernel destroyed it
		if (kr) break;
		const mach_msg_audit_trailer_t *t = (const mach_msg_audit_trailer_t *)(m.b + ((m.h.msgh_size + 3) & ~3u));
		s->notice = m.h.msgh_id == DH_MSG_DISCONNECTED && m.h.msgh_size == sizeof(dh_msg_disconnected) && !(m.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) &&
		            t->msgh_trailer_type == MACH_MSG_TRAILER_FORMAT_0 && t->msgh_trailer_size >= sizeof *t && t->msgh_audit.val[7] == s->pidversion;
		mach_msg_destroy(&m.h);
	}
}
// Under mu: why a call on a connection whose port is dead fails.
static int32_t lost(struct slot *s) { poll_notice(s); return s->notice ? DH_E_DISCONNECTED : DH_E_PROVIDER_GONE; }

// Handle validation plus the liveness probe: a dead connection port stays dead (DH_E_PROVIDER_GONE) for every later call.
static int32_t use(uint32_t conn)
{
	dh_fork_check();
	pthread_mutex_lock(&mu);
	LOCK_HOOK(1);
	struct slot *s = find(conn);
	int32_t r = !s ? DH_E_HANDLE : DH_OK;
	if (s && !s->dead && !s->notice && send_simple(s->port, DH_MSG_CONN_PING) == MACH_SEND_INVALID_DEST) s->dead = 1;
	if (s && (s->dead || s->notice)) r = lost(s);
	pthread_mutex_unlock(&mu);
	return r;
}

// The descriptors of a message, checked to fit in it.
static mach_msg_port_descriptor_t *descs(mach_msg_header_t *h, uint32_t *n)
{
	mach_msg_body_t *b = (mach_msg_body_t *)(h + 1);
	*n = h->msgh_bits & MACH_MSGH_BITS_COMPLEX ? b->msgh_descriptor_count : 0;
	return (mach_msg_port_descriptor_t *)(b + 1);
}

// Exact id, size, descriptor count and sender; every descriptor is a send right or empty.
static int reply_ok(dh_reply_buf *m, uint32_t pidversion, int32_t id, uint32_t size, uint32_t n_desc)
{
	uint32_t n;
	const mach_msg_port_descriptor_t *d = descs(&m->h, &n);
	const mach_msg_audit_trailer_t *t = (const mach_msg_audit_trailer_t *)(m->b + ((m->h.msgh_size + 3) & ~3u));
	if (m->h.msgh_id != id || m->h.msgh_size != size || !(m->h.msgh_bits & MACH_MSGH_BITS_COMPLEX) != !n_desc || n != n_desc) return 0;
	if (t->msgh_trailer_type != MACH_MSG_TRAILER_FORMAT_0 || t->msgh_trailer_size < sizeof *t || t->msgh_audit.val[7] != pidversion) return 0;
	for (uint32_t i = 0; i < n; i++)
		if (d[i].type != MACH_MSG_PORT_DESCRIPTOR || (d[i].name != MACH_PORT_NULL && d[i].disposition != MACH_MSG_TYPE_MOVE_SEND)) return 0;
	return 1;
}

// Not wall clock time, and like the kernel's own timeouts it stands still while the machine sleeps.
static uint64_t now_ns(void) { mach_timebase_info_data_t tb; mach_timebase_info(&tb); return mach_absolute_time() * tb.numer / tb.denom; }
static mach_msg_timeout_t left_ms(uint64_t end) { uint64_t t = now_ns(); return t >= end ? 0 : (mach_msg_timeout_t)((end - t + 999999) / 1000000); }

// keep: NULL, or where the reply port goes when the request was SENT and only its answer did not come in time (dh_call_open keeps it for a late channel).
static int32_t call_port_ms(mach_port_t port, uint32_t pidversion, mach_msg_header_t *q, uint32_t size, uint32_t n_desc, dh_reply_buf *m, uint32_t ms, mach_port_t *keep)
{
	mach_port_t rp = MACH_PORT_NULL;
	int32_t r = DH_E_PROVIDER;
	uint32_t n, id = (uint32_t)q->msgh_id + 100;
	uint64_t end = now_ns() + ms * 1000000ull;
	mach_msg_port_descriptor_t *d = descs(q, &n);
	kern_return_t kr = size + sizeof(mach_msg_audit_trailer_t) > sizeof *m || mach_port_allocate(self(), MACH_PORT_RIGHT_RECEIVE, &rp) ? KERN_RESOURCE_SHORTAGE : KERN_SUCCESS;
	if (!kr) {
		q->msgh_bits = (q->msgh_bits & MACH_MSGH_BITS_COMPLEX) | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE);
		q->msgh_remote_port = port; q->msgh_local_port = rp; q->msgh_voucher_port = MACH_PORT_NULL;
		// After a signal the kernel hands the whole message back, every right in it as a MOVE, so it can be sent again as it is. Both loops end:
		// with no time left the call does not wait, and only a wait can be interrupted.
		while ((kr = mach_msg(q, MACH_SEND_MSG | MACH_SEND_TIMEOUT | MACH_SEND_INTERRUPT, q->msgh_size, 0, MACH_PORT_NULL, left_ms(end), MACH_PORT_NULL)) == MACH_SEND_INTERRUPTED) ;
	}
	if (kr && rp != MACH_PORT_NULL && MACH_MSGH_BITS_REMOTE(q->msgh_bits) != MACH_MSG_TYPE_COPY_SEND) { // handed back: a timeout, or the port died after or during a wait
		mach_msg_destroy(q);
		if (MACH_MSGH_BITS_LOCAL(q->msgh_bits) == MACH_MSG_TYPE_MOVE_SEND_ONCE) drop_send(q->msgh_local_port); // the unsent reply right comes back to us
		r = kr == MACH_SEND_TIMED_OUT ? DH_E_TIMEOUT : kr == MACH_SEND_INVALID_DEST ? DH_CALL_DEAD_PORT : DH_E_PROVIDER;
	} else if (kr) { // a dead port, or no message was built: nothing was taken. Any other error is a bad right in the request, a bug of the caller,
		// and part of it may be gone: then a leak is safer than a second release
		if (kr == MACH_SEND_INVALID_DEST || rp == MACH_PORT_NULL)
			for (uint32_t i = 0; i < n; i++) if (d[i].disposition == MACH_MSG_TYPE_MOVE_SEND && MACH_PORT_VALID(d[i].name)) drop_send(d[i].name);
		if (kr == MACH_SEND_INVALID_DEST) r = DH_CALL_DEAD_PORT;
	} else {
		while ((kr = mach_msg(&m->h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_INTERRUPT | MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT),
		                      0, sizeof *m, rp, left_ms(end), MACH_PORT_NULL)) == MACH_RCV_INTERRUPTED) ;
		if (kr == MACH_RCV_TIMED_OUT && keep) { *keep = rp; rp = MACH_PORT_NULL; }
		if (kr) r = kr == MACH_RCV_TIMED_OUT ? DH_E_TIMEOUT : DH_E_PROVIDER;
		// Send-once and dead-name notifications on the reply right are unauthenticated: a squatter holding the service receive right can turn
		// DH_E_PROVIDER into DH_E_PROVIDER_GONE. No connection results, so trust holds.
		else if (m->h.msgh_id == MACH_NOTIFY_SEND_ONCE || m->h.msgh_id == MACH_NOTIFY_DEAD_NAME) { mach_msg_destroy(&m->h); r = DH_E_PROVIDER_GONE; }
		else if (!reply_ok(m, pidversion, (int32_t)id, size, n_desc)) mach_msg_destroy(&m->h);
		else {
			if (MACH_PORT_VALID(m->h.msgh_remote_port)) drop_send(m->h.msgh_remote_port); // a right the provider put in the header
			m->h.msgh_remote_port = MACH_PORT_NULL;
			r = DH_OK;
		}
	}
	drop_recv(rp);
	return r;
}

int32_t dh_call_port(mach_port_t port, uint32_t pidversion, mach_msg_header_t *q, uint32_t size, uint32_t n_desc, dh_reply_buf *m) { return call_port_ms(port, pidversion, q, size, n_desc, m, CALL_MS, NULL); }

// What a call returns whose connection ended under it: DH_E_HANDLE if this process closed it, as darlinghost.h promises, otherwise r.
static int32_t ended(uint32_t conn, int32_t r, int dead)
{
	pthread_mutex_lock(&mu);
	struct slot *s = find(conn);
	if (s && dead) s->dead = 1;
	if (s && r == DH_E_PROVIDER_GONE) r = lost(s);
	pthread_mutex_unlock(&mu);
	return s ? r : DH_E_HANDLE;
}

// Under mu: g_stalled says "this connection has something that dh_conn_recoveries and the calls must look at": a mark, a close that is kept, a late reply port that is kept.
static void refresh(struct slot *s) { __atomic_store_n(&g_stalled[s - tab], s->stalled || s->nkept || s->nlate, __ATOMIC_RELEASE); }

// Under mu: a message without descriptors and without a reply right to the connection, never waiting. 0, MACH_SEND_TIMED_OUT (the queue is full), or another error.
static kern_return_t send_bytes(struct slot *s, const void *bytes, uint32_t n)
{
	union { mach_msg_header_t h; uint8_t b[KEPT_BYTES]; } q;
	memcpy(q.b, bytes, n);
	q.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0); q.h.msgh_size = n; q.h.msgh_remote_port = s->port; q.h.msgh_local_port = MACH_PORT_NULL; q.h.msgh_voucher_port = MACH_PORT_NULL;
	kern_return_t kr = mach_msg(&q.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, n, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
	if (kr == MACH_SEND_TIMED_OUT) drop_send(q.h.msgh_remote_port); // the kernel hands the copied right back in the header
	if (kr == MACH_SEND_INVALID_DEST) s->dead = 1;
	return kr;
}
// Under mu: the kept closes go out first, in the order they were kept, as far as the queue has room; what does not fit stays.
static void kept_flush(struct slot *s)
{
	uint32_t k = 0;
	while (k < s->nkept && !s->dead && !send_bytes(s, s->kept[k], s->kept_len[k])) k++;
	if (!k) return;
	memmove(s->kept, s->kept + k, (s->nkept - k) * sizeof s->kept[0]); memmove(s->kept_len, s->kept_len + k, s->nkept - k);
	s->nkept -= k; refresh(s);
}
// Under mu: the replies of requests that timed out and create something (dh_call_open): a channel that arrives now is nobody's, it is destroyed (a message without a reply right,
// as dh_call_close sends it), and the rights that came with it are released. A reply that is a refusal, or the notice of a dead provider, ends the entry.
static void late_poll(struct slot *s)
{
	for (uint32_t k = 0; k < LATE_MAX && s->nlate; k++) {
		if (s->late[k].rp == MACH_PORT_NULL) continue;
		dh_reply_buf m;
		kern_return_t kr = mach_msg(&m.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT), 0, sizeof m, s->late[k].rp, 0, MACH_PORT_NULL);
		if (kr == MACH_RCV_TOO_LARGE) kr = 0, m.h.msgh_id = 0; // destroyed by the kernel
		else if (kr) continue;
		else {
			const mach_msg_audit_trailer_t *t = (const mach_msg_audit_trailer_t *)(m.b + ((m.h.msgh_size + 3) & ~3u));
			uint32_t n_desc = s->late[k].n_desc; const void *body = dh_reply_body(&m, n_desc); int32_t st = 0; uint32_t handle = 0;
			int ok = m.h.msgh_id == s->late[k].open_id + 100 && (m.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) != 0 && t->msgh_trailer_type == MACH_MSG_TRAILER_FORMAT_0 && t->msgh_trailer_size >= sizeof *t &&
			         t->msgh_audit.val[7] == s->pidversion && m.h.msgh_size >= (uint32_t)((const char *)body - m.b) + 8;
			if (ok) { memcpy(&st, body, 4); memcpy(&handle, (const uint8_t *)body + 4, 4); }
			if (ok && !st && handle) { // header, the handle, zeros up to the size of the kind's DESTROY
				uint8_t d[KEPT_BYTES] = { 0 }; uint32_t n = s->late[k].destroy_size; mach_msg_header_t dh = { .msgh_id = s->late[k].destroy_id, .msgh_size = n };
				memcpy(d, &dh, sizeof dh); memcpy(d + sizeof dh, &handle, 4); kern_return_t sk = send_bytes(s, d, n);
				if (sk == MACH_SEND_TIMED_OUT && s->nkept < KEPT_MAX) { memcpy(s->kept[s->nkept], d, n); s->kept_len[s->nkept++] = (uint8_t)n; } }
			mach_msg_destroy(&m.h);
		}
		drop_recv(s->late[k].rp); s->late[k].rp = MACH_PORT_NULL; s->nlate--;
	}
	refresh(s);
}
// Under mu: everything a call or dh_conn_recoveries looks at before it goes on: the answer to the PING, late replies, and (unless the connection is marked) the kept closes.
static void service(struct slot *s);

// Under mu: the answer to the PING of a marked connection, looked for without waiting. A valid one (id, size, sender) ends the mark and counts a recovery; the notification
// that the send-once right died means the provider is dead (dead gets set, the next call says so); anything else is destroyed.
static void probe_poll(struct slot *s)
{
	if (!s->stalled || s->probe == MACH_PORT_NULL) return;
	dh_reply_buf m; uint32_t i = (uint32_t)(s - tab);
	for (int k = 0; k < 64; k++) {
		kern_return_t kr = mach_msg(&m.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT), 0, sizeof m, s->probe, 0, MACH_PORT_NULL);
		if (kr == MACH_RCV_TOO_LARGE) continue;
		if (kr) return;
		const mach_msg_audit_trailer_t *t = (const mach_msg_audit_trailer_t *)(m.b + ((m.h.msgh_size + 3) & ~3u));
		int ok = m.h.msgh_id == DH_MSG_CONN_PING_REPLY && m.h.msgh_size == sizeof(dh_msg_conn_ping_reply) && !(m.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) &&
		         t->msgh_trailer_type == MACH_MSG_TRAILER_FORMAT_0 && t->msgh_trailer_size >= sizeof *t && t->msgh_audit.val[7] == s->pidversion;
		if (m.h.msgh_id == MACH_NOTIFY_SEND_ONCE || m.h.msgh_id == MACH_NOTIFY_DEAD_NAME) s->dead = 1;
		mach_msg_destroy(&m.h);
		if (ok) {
			drop_recv(s->probe); s->probe = MACH_PORT_NULL; s->stalled = 0; refresh(s);
			__atomic_fetch_add(&g_recov[i], 1, __ATOMIC_ACQ_REL);
			return;
		}
	}
}
// Under mu: a marked connection without a PING in flight sends a new one, with timeout 0 (a full queue: the next call tries again).
static void probe_send(struct slot *s)
{
	if (!s->stalled || s->probe != MACH_PORT_NULL || s->dead) return;
	mach_port_t rp;
	if (mach_port_allocate(self(), MACH_PORT_RIGHT_RECEIVE, &rp)) return;
	mach_msg_header_t h = { 0 };
	h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE);
	h.msgh_size = sizeof h; h.msgh_remote_port = s->port; h.msgh_local_port = rp; h.msgh_id = DH_MSG_CONN_PING;
	kern_return_t kr = mach_msg(&h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof h, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
	if (!kr) { s->probe = rp; return; }
	if (kr == MACH_SEND_INVALID_DEST) s->dead = 1;
	if (kr == MACH_SEND_TIMED_OUT) { drop_send(h.msgh_remote_port); if (MACH_MSGH_BITS_LOCAL(h.msgh_bits) == MACH_MSG_TYPE_MOVE_SEND_ONCE) drop_send(h.msgh_local_port); }
	drop_recv(rp);
}

static void service(struct slot *s)
{
	if (s->stalled && !s->dead && !s->notice) { probe_poll(s); if (s->stalled) probe_send(s); }
	if (s->nlate && !s->dead) late_poll(s);
	if (s->nkept && !s->stalled && !s->dead) kept_flush(s);
}

// A request with a reply timed out, no lock held: ask whether the provider answers at all (see dh_call_ms). 0: it does, only this request was slow. 1: it does not, the
// connection is marked now (and keeps the PING's reply port for the later calls). -1: the port is dead.
static int ask_provider(uint32_t conn, mach_port_t port)
{
	mach_port_t rp; dh_reply_buf m;
	if (mach_port_allocate(self(), MACH_PORT_RIGHT_RECEIVE, &rp)) rp = MACH_PORT_NULL;
	kern_return_t kr = KERN_FAILURE; int answered = 0;
	if (rp != MACH_PORT_NULL) {
		mach_msg_header_t h = { 0 };
		h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE);
		h.msgh_size = sizeof h; h.msgh_remote_port = port; h.msgh_local_port = rp; h.msgh_id = DH_MSG_CONN_PING;
		kr = mach_msg(&h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof h, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
		if (kr == MACH_SEND_TIMED_OUT) { drop_send(h.msgh_remote_port); if (MACH_MSGH_BITS_LOCAL(h.msgh_bits) == MACH_MSG_TYPE_MOVE_SEND_ONCE) drop_send(h.msgh_local_port); }
		if (kr == MACH_SEND_INVALID_DEST) { drop_recv(rp); return -1; }
		if (!kr) {
			uint64_t end = now_ns() + (uint64_t)PING_MS * 1000000ull;
			kern_return_t rk;
			while ((rk = mach_msg(&m.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_INTERRUPT | MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT),
			                      0, sizeof m, rp, left_ms(end), MACH_PORT_NULL)) == MACH_RCV_INTERRUPTED) ;
			if (!rk) {
				const mach_msg_audit_trailer_t *t = (const mach_msg_audit_trailer_t *)(m.b + ((m.h.msgh_size + 3) & ~3u));
				answered = m.h.msgh_id == DH_MSG_CONN_PING_REPLY && m.h.msgh_size == sizeof(dh_msg_conn_ping_reply) && t->msgh_trailer_type == MACH_MSG_TRAILER_FORMAT_0 && t->msgh_trailer_size >= sizeof *t;
				int gone = m.h.msgh_id == MACH_NOTIFY_SEND_ONCE || m.h.msgh_id == MACH_NOTIFY_DEAD_NAME;
				mach_msg_destroy(&m.h);
				if (gone) { drop_recv(rp); return -1; }
			}
		}
	}
	pthread_mutex_lock(&mu);
	struct slot *s = find(conn);
	if (s && answered) { pthread_mutex_unlock(&mu); drop_recv(rp); return 0; }
	if (s && !s->stalled) {
		s->stalled = 1; refresh(s);
		if (!kr && !answered && rp != MACH_PORT_NULL) { s->probe = rp; rp = MACH_PORT_NULL; } // the PING is in flight: its port is kept
	}
	pthread_mutex_unlock(&mu);
	drop_recv(rp);
	return answered ? 0 : 1;
}

typedef struct { int32_t destroy_id; uint32_t destroy_size; } open_info;
// Keeps the reply port of a request that was sent and not answered in time; the ninth one gives up the oldest (it ends with the connection, as before).
static void keep_late(uint32_t conn, mach_port_t rp, int32_t open_id, uint32_t n_desc, const open_info *oi)
{
	pthread_mutex_lock(&mu);
	struct slot *s = find(conn); mach_port_t old = MACH_PORT_NULL;
	if (s) {
		uint32_t k = 0; while (k < LATE_MAX && s->late[k].rp != MACH_PORT_NULL) k++;
		if (k == LATE_MAX) { old = s->late[0].rp; memmove(s->late, s->late + 1, (LATE_MAX - 1) * sizeof s->late[0]); k = LATE_MAX - 1; s->nlate--; }
		s->late[k].rp = rp; s->late[k].open_id = open_id; s->late[k].destroy_id = oi->destroy_id; s->late[k].destroy_size = oi->destroy_size; s->late[k].n_desc = n_desc; s->nlate++; refresh(s); rp = MACH_PORT_NULL;
	}
	pthread_mutex_unlock(&mu);
	drop_recv(old); drop_recv(rp);
}
static int32_t call_conn(uint32_t conn, mach_msg_header_t *q, uint32_t size, uint32_t n_desc, dh_reply_buf *m, uint32_t ms, const open_info *oi)
{
	dh_fork_check();
	mach_port_t port = MACH_PORT_NULL;
	uint32_t pv = 0;
	pthread_mutex_lock(&mu);
	struct slot *s = find(conn);
	if (s) service(s); // a marked connection: has the answer come? late replies, kept closes first
	int32_t r = !s ? DH_E_HANDLE : s->notice ? DH_E_DISCONNECTED : s->dead ? DH_E_PROVIDER_GONE : s->stalled ? DH_E_TIMEOUT : DH_OK;
	if (!r) { // a reference of our own, so a dh_disconnect on another thread cannot free the name under us
		if (mach_port_mod_refs(self(), s->port, MACH_PORT_RIGHT_SEND, 1)) { s->dead = 1; r = lost(s); } // the port has died
		else { port = s->port; pv = s->pidversion; }
	}
	pthread_mutex_unlock(&mu);
	if (r) { // unsent: the request's rights are used up all the same
		uint32_t n;
		const mach_msg_port_descriptor_t *d = descs(q, &n);
		for (uint32_t i = 0; i < n; i++) if (d[i].disposition == MACH_MSG_TYPE_MOVE_SEND && MACH_PORT_VALID(d[i].name)) drop_send(d[i].name);
		return r;
	}
	mach_port_t keep = MACH_PORT_NULL; int32_t open_id = q->msgh_id;
	r = call_port_ms(port, pv, q, size, n_desc, m, ms, oi ? &keep : NULL);
	if (keep != MACH_PORT_NULL) keep_late(conn, keep, open_id, n_desc, oi);
	if (r == DH_E_TIMEOUT) { int a = ask_provider(conn, port); if (a < 0) r = DH_CALL_DEAD_PORT; } // the PING first: slow is not hanging
	drop_send(port);
	if (r == DH_CALL_DEAD_PORT || r == DH_E_PROVIDER_GONE) return ended(conn, DH_E_PROVIDER_GONE, r == DH_CALL_DEAD_PORT);
	if (r) return r == DH_E_TIMEOUT ? ended(conn, r, 0) : r;
	int32_t st;
	memcpy(&st, dh_reply_body(m, n_desc), sizeof st);
	if (!st) return DH_OK;
	mach_msg_destroy(&m->h);
	if (st == DH_E_DISCONNECTED) return ended(conn, st, 0);
	return st < 0 && st >= DH_E_PROVIDER_GONE ? st : DH_E_PROVIDER;
}
int32_t dh_call_ms(uint32_t conn, mach_msg_header_t *q, uint32_t size, uint32_t n_desc, dh_reply_buf *m, uint32_t ms) { return call_conn(conn, q, size, n_desc, m, ms, NULL); }
int32_t dh_call_open(uint32_t conn, mach_msg_header_t *q, uint32_t size, uint32_t n_desc, dh_reply_buf *m, uint32_t ms, int32_t destroy_id, uint32_t destroy_size)
{
	open_info oi = { destroy_id, destroy_size };
	if (destroy_size < 28 || destroy_size > KEPT_BYTES || destroy_size % 4) return DH_E_INVAL;
	return call_conn(conn, q, size, n_desc, m, ms, &oi);
}

// A close: a request that needs no answer in the marked state. Not marked: the normal call (its result, but DH_E_TIMEOUT counts as done: the request was sent). Marked, or
// the provider dead: see dh_client_call.h.
int32_t dh_call_close(uint32_t conn, mach_msg_header_t *q, uint32_t size, uint32_t n_desc, dh_reply_buf *m, uint32_t ms)
{
	dh_fork_check();
	if (size > KEPT_BYTES || n_desc) return DH_E_INVAL;
	pthread_mutex_lock(&mu);
	struct slot *s = find(conn);
	if (s) service(s);
	if (s && s->stalled && !s->dead && !s->notice) { // marked: sent at once, no reply right; only a full queue keeps it, and it goes out first after the recovery
		q->msgh_size = size; kern_return_t kr = send_bytes(s, q, size); int32_t r = DH_OK;
		if (kr == MACH_SEND_TIMED_OUT) { if (s->nkept < KEPT_MAX) { memcpy(s->kept[s->nkept], q, size); s->kept_len[s->nkept++] = (uint8_t)size; refresh(s); } else r = DH_E_LIMIT; }
		else if (kr == MACH_SEND_INVALID_DEST) r = lost(s);
		pthread_mutex_unlock(&mu);
		return r;
	}
	pthread_mutex_unlock(&mu);
	int32_t r = call_conn(conn, q, size, 0, m, ms, NULL);
	return r == DH_E_TIMEOUT ? DH_OK : r;
}
int32_t dh_call(uint32_t conn, mach_msg_header_t *q, uint32_t size, uint32_t n_desc, dh_reply_buf *m) { return dh_call_ms(conn, q, size, n_desc, m, CALL_MS); }

uint32_t dh_conn_recoveries(uint32_t conn)
{
	uint32_t i = conn & ((1u << SLOT_BITS) - 1), n;
	dh_fork_check();
	if (i >= SLOTS || __atomic_load_n(&g_handle[i], __ATOMIC_ACQUIRE) != conn) return 0;
	if (__atomic_load_n(&g_stalled[i], __ATOMIC_ACQUIRE)) {
		pthread_mutex_lock(&mu);
		struct slot *s = find(conn);
		if (s) service(s);
		pthread_mutex_unlock(&mu);
	}
	n = __atomic_load_n(&g_recov[i], __ATOMIC_ACQUIRE);
	return __atomic_load_n(&g_handle[i], __ATOMIC_ACQUIRE) == conn ? n : 0;
}

int32_t dh_connect(uint32_t api_version, uint32_t flags, uint32_t *conn, uint32_t *provider_version, uint32_t *provider_mode)
{
	uint32_t pv, idx = SLOTS;
	dh_fork_check();
	if (!conn || !provider_version || !provider_mode || (flags & ~(DH_OFFSCREEN | DH_TEST))) return DH_E_INVAL;
	if (parse_pv(getenv("DH_PROVIDER_PIDVERSION"), &pv)) return DH_E_PROVIDER;
	mach_port_t svc = MACH_PORT_NULL, client = MACH_PORT_NULL, cport = MACH_PORT_NULL;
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
	if (mach_port_allocate(self(), MACH_PORT_RIGHT_RECEIVE, &client)) goto out;
	dh_msg_connect q = { 0 };
	q.h.msgh_bits = MACH_MSGH_BITS_COMPLEX; q.h.msgh_size = sizeof q; q.h.msgh_id = DH_MSG_CONNECT;
	q.b.msgh_descriptor_count = 1;
	q.client = (mach_msg_port_descriptor_t){ .name = client, .disposition = MACH_MSG_TYPE_MAKE_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	q.body = (dh_connect_body){ api_version, flags };
	dh_reply_buf m;
	if ((r = dh_call_port(svc, pv, &q.h, sizeof(dh_msg_connect_reply), 1, &m))) { if (r == DH_CALL_DEAD_PORT) r = DH_E_PROVIDER_GONE; goto out; }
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
	tab[idx].state = S_LIVE; tab[idx].dead = tab[idx].notice = tab[idx].stalled = 0; tab[idx].probe = MACH_PORT_NULL; tab[idx].pidversion = pv; tab[idx].port = cport; tab[idx].client = client;
	*conn = handle_of(idx);
	__atomic_store_n(&g_stalled[idx], 0, __ATOMIC_RELEASE); __atomic_store_n(&g_recov[idx], 0, __ATOMIC_RELEASE); __atomic_store_n(&g_handle[idx], *conn, __ATOMIC_RELEASE);
	pthread_mutex_unlock(&mu);
	idx = SLOTS; cport = client = MACH_PORT_NULL; r = DH_OK; // now owned by the table
	goto out;
drop_reply:
	cport = MACH_PORT_NULL; // the provider sent no usable right; a refused reply carries a NULL name
	mach_msg_destroy(&m.h);
out:
	drop_recv(client); drop_send(cport);
#ifndef DH_HOST_SIDE
	drop_send(svc);
#endif
	if (idx < SLOTS) { pthread_mutex_lock(&mu); tab[idx].state = S_FREE; pthread_mutex_unlock(&mu); }
	return r;
}

int32_t dh_disconnect(uint32_t conn)
{
	dh_fork_check();
	pthread_mutex_lock(&mu);
	struct slot *s = find(conn);
	if (!s) { pthread_mutex_unlock(&mu); return DH_E_HANDLE; }
	poll_notice(s); // before the slot is freed: a connection the provider ended by policy is still told as that
	mach_port_t port = s->port, client = s->client;
	int dead = s->dead || s->notice, told = s->notice;
	mach_port_t probe = s->probe;
	mach_port_t late[LATE_MAX]; for (uint32_t k = 0; k < LATE_MAX; k++) { late[k] = s->late[k].rp; s->late[k].rp = MACH_PORT_NULL; } s->nlate = s->nkept = 0; // kept closes are dropped: the channels end with the connection
	__atomic_store_n(&g_handle[s - tab], 0, __ATOMIC_RELEASE);
	s->state = S_FREE; s->port = s->client = s->probe = MACH_PORT_NULL; s->stalled = 0; // the generation advances at the next connect, so this handle is stale at once
	pthread_mutex_unlock(&mu);
	drop_recv(probe);
	for (uint32_t k = 0; k < LATE_MAX; k++) drop_recv(late[k]);
	dh_cchan_drop_conn(conn);
	kern_return_t kr = dead ? MACH_SEND_INVALID_DEST : send_simple(port, DH_MSG_DISCONNECT);
	drop_send(port); drop_recv(client);
	return told ? DH_E_DISCONNECTED : kr == MACH_SEND_INVALID_DEST ? DH_E_PROVIDER_GONE : DH_OK; // told: the provider ended it
}

// See dh_client_chan.h. With ping, also the liveness probe that use() makes.
int32_t dh_conn_check(uint32_t conn, int ping)
{
	dh_fork_check();
	pthread_mutex_lock(&mu);
	struct slot *s = find(conn);
	if (ping && s) poll_notice(s); // a provider that ended the connection by policy said so before it closed anything: the notice is read first
	pthread_mutex_unlock(&mu);
	if (ping) return use(conn);
	pthread_mutex_lock(&mu);
	int32_t r = find(conn) ? DH_OK : DH_E_HANDLE;
	pthread_mutex_unlock(&mu);
	return r;
}

// Every channel call in H0: the NULL-buffer rule, handle validation, then unsupported.
static int32_t chan(uint32_t conn, const void *buf, uint32_t n)
{
	int32_t r = buf || !n ? use(conn) : DH_E_INVAL;
	return r ? r : DH_E_UNSUPPORTED;
}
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
