// SPDX-License-Identifier: GPL-3.0-only
// dh_client_audio: dh_audio_open, write, clock, read_offscreen and close on a dh_cchan. The record's kind is `struct au`: the client's
// private view of the channel (layout and wire: dh_audio_proto.h) and the owner of the ring's producer side. Everything the provider sends
// is checked against what this side asked for; the read-only object is where the provider's words are, and none is used unread.
#include "darlinghost.h"
#include "dh_audio_proto.h"
#include "dh_bell.h"
#include "dh_client_audio.h"
#include "dh_client_chan.h"
#include "dh_ring.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CLOSE_MS 10000 /* the limit of a close that is not marked: the same as every call's */
#define MAGIC 0x41554431u
#define SPIN_NS 20000000ull /* a clock page whose writer stays in the middle of a write this long is a fault of the provider */
struct au {
	uint32_t magic, channels, format, fb, ring_frames, rate, period, scratch_frames; // scratch_frames 0: not an offscreen channel
	uint8_t *rw;
	const uint8_t *ro;
	dh_ring ring;       // the producer side; wmu guards it and is never held while waiting
	pthread_mutex_t wmu, rmu; // rmu: one read_offscreen at a time, they share the scratch area
};

static void free_au(void *p) { struct au *s = p; if (!s) return; pthread_mutex_destroy(&s->wmu); pthread_mutex_destroy(&s->rmu); free(s); }

// The record's state, or NULL if the channel is not an audio channel. Between enter and leave.
static struct au *au_of(dh_cchan *c) { struct au *s = dh_cchan_kind(c); return s && s->magic == MAGIC ? s : NULL; }
static const dha_clock_page *page_of(const struct au *s) { return (const dha_clock_page *)(s->ro + DHA_CLOCK_OFF); }

static void destroy_at(uint32_t conn, uint32_t h)
{
	dha_destroy q; dh_reply_buf m;
	memset(&q, 0, sizeof q);
	q.h.msgh_size = sizeof q; q.h.msgh_id = DHA_DESTROY; q.handle = h;
	dh_call_close(conn, &q.h, sizeof(dha_destroy_rep), 0, &m, CLOSE_MS); // sent at once and kept by the client, never lost, if the provider hangs
}

// The checks the provider makes, so that what it answers can be tested against what we know.
static int32_t check_desc(const dh_audio_desc *d)
{
	if (d->flags || d->latency_us > 2000000u || d->ring_frames < 256 || d->ring_frames > (1u << 20)) return DH_E_INVAL;
	if (!d->channels || d->channels > 8) return DH_E_INVAL;
	if (d->channels > 2 || d->format < DH_AFMT_S16LE || d->format > DH_AFMT_F32BE) return DH_E_UNSUPPORTED;
	return DH_OK;
}

// retry: set when the provider's ring was too small for the device it found at the start; the caller opens once more.
static int32_t open_once(uint32_t conn, dh_audio_desc *d, uint32_t xflags, uint32_t *ch, int *retry)
{
	dh_audio_desc in;
	dha_open q; dh_reply_buf m;
	mach_port_t rx, tx, none = MACH_PORT_NULL;
	int32_t r;
	if (!d || !ch) return DH_E_INVAL;
	memcpy(&in, d, sizeof in); // the caller's struct is read once
	if ((r = check_desc(&in)) || (r = dh_conn_check(conn, 1)) || (r = dh_cchan_bell_new(&rx, &tx))) return r;
	memset(&q, 0, sizeof q);
	q.h.msgh_bits = MACH_MSGH_BITS_COMPLEX; q.h.msgh_size = sizeof q; q.h.msgh_id = DHA_OPEN; q.b.msgh_descriptor_count = 1;
	q.bell = (mach_msg_port_descriptor_t){ .name = tx, .disposition = MACH_MSG_TYPE_MOVE_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	q.body.d = in; q.body.xflags = xflags;
	r = dh_call(conn, &q.h, sizeof(dha_open_rep), 2, &m); // the MOVE_SEND right is used up, whatever happens
	if (r) { dh_cchan_bell_free(&rx, &none); return r; }
	struct { int32_t status; uint32_t handle, ring_frames, rate_hz, period_frames, latency_us, rw_bytes, ro_bytes, pending; } b;
	memcpy(&b, dh_reply_body(&m, 2), sizeof b); // read once
	uint32_t fb = dha_frame_bytes(in.channels, in.format), ring = b.ring_frames;
	int off = b.ro_bytes == dha_ro_bytes(1);
	if (!b.handle || ring < in.ring_frames || (ring & (ring - 1)) || ring > (1u << 20) || b.pending > 1 ||
	    (b.pending ? (b.rate_hz || b.period_frames || b.latency_us) : (b.rate_hz < 8000 || b.rate_hz > 384000 || !b.period_frames || b.period_frames > (1u << 20) || b.latency_us > 10000000u)) || b.rw_bytes != dha_rw_bytes(ring, fb) || (!off && b.ro_bytes != dha_ro_bytes(0)) ||
	    !MACH_PORT_VALID(dh_reply_port(&m, 0)) || !MACH_PORT_VALID(dh_reply_port(&m, 1))) {
		mach_msg_destroy(&m.h);
		if (b.handle) destroy_at(conn, b.handle);
		dh_cchan_bell_free(&rx, &none);
		return DH_E_PROVIDER;
	}
	struct au *s = calloc(1, sizeof *s);
	dh_cregion_desc reg[2] = { { 1, dh_reply_port(&m, 0), b.rw_bytes, DH_MAP_READ | DH_MAP_WRITE, 1 }, { 2, dh_reply_port(&m, 1), b.ro_bytes, DH_MAP_READ, 1 } };
	mach_port_t brx[DH_CCHAN_BELLS] = { rx, MACH_PORT_NULL }, btx[DH_CCHAN_BELLS] = { MACH_PORT_NULL, MACH_PORT_NULL };
	if (s) {
		s->magic = MAGIC; s->channels = in.channels; s->format = in.format; s->fb = fb; s->ring_frames = ring; s->rate = b.rate_hz; s->period = b.period_frames;
		s->scratch_frames = off ? DHA_SCRATCH_BYTES / (in.channels * 4) : 0;
		pthread_mutex_init(&s->wmu, 0); pthread_mutex_init(&s->rmu, 0);
	}
	r = dh_cchan_add(conn, b.handle, DH_CK_AUDIO, reg, 2, brx, btx, s, free_au); // takes every right and the state, also when it fails
	if (!r) {
		dh_cchan *c = dh_cchan_enter(conn, b.handle, DH_CK_AUDIO);
		uint64_t a1 = 0, a2 = 0;
		if (!c) r = DH_E_HANDLE;
		else {
			s = dh_cchan_kind(c);
			if ((r = dh_cchan_region(c, 1, &a1)) || (r = dh_cchan_region(c, 2, &a2))) r = DH_E_PROVIDER;
			else {
				s->rw = (uint8_t *)(uintptr_t)a1; s->ro = (const uint8_t *)(uintptr_t)a2;
				if (dh_ring_init(&s->ring, DH_RING_PRODUCER, (uint32_t *)(s->rw + DHA_HEAD_OFF), (uint32_t *)(uintptr_t)(s->ro + DHA_TAIL_OFF), s->rw + DHA_DATA_OFF, ring, fb)) r = DH_E_PROVIDER;
			}
			dh_cchan_leave(c);
		}
		if (r) dh_cchan_remove(conn, b.handle);
	}
	if (r) { destroy_at(conn, b.handle); return r == DH_E_HANDLE ? DH_E_PROVIDER : r; }
	if (b.pending) { // the engine of a device channel is made by the provider's start queue: wait for it, with no lock held
		dha_start sq; dh_reply_buf sm;
		memset(&sq, 0, sizeof sq);
		sq.h.msgh_size = sizeof sq; sq.h.msgh_id = DHA_START; sq.handle = b.handle;
		r = dh_call(conn, &sq.h, sizeof(dha_start_rep), 0, &sm);
		uint32_t x[3] = { 0 };
		if (!r) memcpy(x, (const uint32_t *)dh_reply_body(&sm, 0) + 1, sizeof x); // read once: rate, period, latency
		if (!r && !x[0]) { *retry = x[1] > ring && x[1] <= (1u << 20); r = DH_E_PROVIDER; } // refused: the ring is too small for the device
		else if (!r && (x[0] < 8000 || x[0] > 384000 || !x[1] || x[1] > (1u << 20) || x[2] > 10000000u)) r = DH_E_PROVIDER;
		if (r) { dh_cchan_remove(conn, b.handle); destroy_at(conn, b.handle); return r; }
		b.rate_hz = x[0]; b.period_frames = x[1]; b.latency_us = x[2];
		dh_cchan *c = dh_cchan_enter(conn, b.handle, DH_CK_AUDIO);
		if (!c || !au_of(c)) { if (c) dh_cchan_leave(c); destroy_at(conn, b.handle); return DH_E_PROVIDER; }
		struct au *a = au_of(c); a->rate = b.rate_hz; a->period = b.period_frames;
		dh_cchan_leave(c);
	}
	d->ring_frames = ring; d->rate_hz = b.rate_hz; d->period_frames = b.period_frames; d->latency_us = b.latency_us;
	*ch = b.handle;
	return DH_OK;
}

int32_t dh_audio_open(uint32_t conn, dh_audio_desc *d, uint32_t *ch) { return dh_audio_open_ex(conn, d, 0, ch); }

int32_t dh_audio_open_ex(uint32_t conn, dh_audio_desc *d, uint32_t xflags, uint32_t *ch)
{
	int retry = 0;
	int32_t r = open_once(conn, d, xflags, ch, &retry);
	if (r && retry) { retry = 0; r = open_once(conn, d, xflags, ch, &retry); } // the provider has learned the device's period
	return r;
}

#ifdef DHA_TEST_HOOKS
void (*dha_test_after_wait)(void); // test builds only: called once right after the wait of a write ran out, before the last look at the ring
#endif
int32_t dh_audio_write(uint32_t conn, uint32_t ch, const void *frames, uint32_t buf_bytes, uint32_t timeout_us, uint32_t *frames_written)
{
	uint64_t end = timeout_us == DH_WAIT_FOREVER ? 0 : dh_bell_now_ns() + (uint64_t)timeout_us * 1000; // the one deadline, taken first
	uint32_t done = 0, total;
	int32_t r, late = 0;
	if (frames_written) *frames_written = 0;
	if (!frames_written || (!frames && buf_bytes)) return DH_E_INVAL;
	if ((r = dh_conn_check(conn, 1))) return r;
	dh_cchan *c = dh_cchan_enter(conn, ch, DH_CK_AUDIO);
	struct au *s = c ? au_of(c) : NULL;
	if (!s) { if (c) dh_cchan_leave(c); return DH_E_HANDLE; }
	if (buf_bytes % s->fb) r = DH_E_INVAL;
	else for (total = buf_bytes / s->fb, r = DH_OK;;) {
		uint32_t put = 0;
		if (__atomic_load_n(&page_of(s)->status, __ATOMIC_RELAXED)) { r = DH_E_DISCONNECTED; break; } // the stream ended: nothing would be played
		pthread_mutex_lock(&s->wmu);
		r = dh_ring_push(&s->ring, (const uint8_t *)frames + (size_t)done * s->fb, total - done, &put);
		pthread_mutex_unlock(&s->wmu);
		done += put;
		if (r || done == total) break; // r: the provider's tail word broke the rules, DH_E_DISCONNECTED
		if (dh_cchan_closing(c)) { r = DH_E_HANDLE; break; }
		uint64_t t = dh_bell_now_ns();
		if (late || (timeout_us != DH_WAIT_FOREVER && t >= end)) { r = DH_E_TIMEOUT; break; }
		r = dh_cchan_wait(c, 0, timeout_us == DH_WAIT_FOREVER ? DH_WAIT_FOREVER : (uint32_t)((end - t + 999) / 1000));
		if (r == DH_E_TIMEOUT) { // one more look at the ring: space may have come at the last moment
			late = 1; r = DH_OK;
#ifdef DHA_TEST_HOOKS
			if (dha_test_after_wait) { void (*h)(void) = dha_test_after_wait; dha_test_after_wait = 0; h(); }
#endif
		} else if (r) break; // DH_E_HANDLE here means this process ended the channel or the connection; a provider that ends says so with the next request (dh_call), not through this wait
	}
	*frames_written = done;
	dh_cchan_leave(c);
	return r;
}

#ifdef DHA_TEST_HOOKS
// Test builds only (build_client.sh host -DDHA_TEST_HOOKS): called once in the middle of the next clock read, where a publish makes a torn copy.
void (*dha_test_mid_clock)(void);
#endif
int32_t dh_audio_clock(uint32_t conn, uint32_t ch, dh_audio_clock_t *out)
{
	uint32_t w[12] = { 0 };
	int32_t r, st = 0, ok = 0;
	if (!out) return DH_E_INVAL;
	if ((r = dh_conn_check(conn, 1))) return r;
	dh_cchan *c = dh_cchan_enter(conn, ch, DH_CK_AUDIO);
	struct au *s = c ? au_of(c) : NULL;
	if (!s) { if (c) dh_cchan_leave(c); return DH_E_HANDLE; }
	const dha_clock_page *p = page_of(s);
	uint64_t end = dh_bell_now_ns() + SPIN_NS;
	do {
		uint32_t s1 = __atomic_load_n(&p->seq, __ATOMIC_ACQUIRE);
		if (s1 & 1) continue;
		st = __atomic_load_n(&p->status, __ATOMIC_RELAXED);
#ifdef DHA_TEST_HOOKS
		for (int i = 0; i < 12; i++) { w[i] = __atomic_load_n(&p->w[i], __ATOMIC_RELAXED); if (i == 3 && dha_test_mid_clock) { void (*h)(void) = dha_test_mid_clock; dha_test_mid_clock = NULL; h(); } }
#else
		for (int i = 0; i < 12; i++) w[i] = __atomic_load_n(&p->w[i], __ATOMIC_RELAXED);
#endif
		__atomic_thread_fence(__ATOMIC_ACQUIRE);
		ok = __atomic_load_n(&p->seq, __ATOMIC_RELAXED) == s1;
	} while (!ok && dh_bell_now_ns() < end);
	uint32_t rate = s->rate, period = s->period; // copied before the leave: the last call out frees the record of a closed channel
	dh_cchan_leave(c);
	uint64_t frames = dh_u64(w[2], w[3]), consumed = dh_u64(w[4], w[5]);
	if (!ok || consumed > frames || w[6] != rate || w[7] != period || !w[10]) return DH_E_PROVIDER; // w: dh_audio_clock_t, rate at 6, period 7, timebase denominator 10
	if (st) return DH_E_DISCONNECTED;
	memcpy(out, w, sizeof w);
	return DH_OK;
}

int32_t dh_audio_read_offscreen(uint32_t conn, uint32_t ch, void *out, uint32_t buf_bytes, uint32_t *frames)
{
	int32_t r;
	if (frames) *frames = 0;
	if (!frames || (!out && buf_bytes)) return DH_E_INVAL;
	if ((r = dh_conn_check(conn, 1))) return r;
	dh_cchan *c = dh_cchan_enter(conn, ch, DH_CK_AUDIO);
	struct au *s = c ? au_of(c) : NULL;
	if (!s) { if (c) dh_cchan_leave(c); return DH_E_HANDLE; }
	uint32_t fb = s->channels * 4, n = buf_bytes / fb, done = 0;
	if (!s->scratch_frames) r = DH_E_UNSUPPORTED;
	else {
		pthread_mutex_lock(&s->rmu);
		for (r = DH_OK; !r && done < n; ) {
			uint32_t chunk = n - done < s->scratch_frames ? n - done : s->scratch_frames;
			dha_read q; dh_reply_buf m;
			memset(&q, 0, sizeof q);
			q.h.msgh_size = sizeof q; q.h.msgh_id = DHA_READ; q.body.handle = ch; q.body.frames = chunk;
			r = dh_call(conn, &q.h, sizeof(dha_read_rep), 0, &m);
			if (r == DH_E_DISCONNECTED && dh_cchan_closing(c)) r = DH_E_HANDLE; // closed by this process during the call
			if (r) break;
			uint32_t took;
			memcpy(&took, (const uint32_t *)dh_reply_body(&m, 0) + 1, sizeof took);
			if (took > chunk) { r = DH_E_PROVIDER; break; }
			memcpy((uint8_t *)out + (size_t)done * fb, s->ro + DHA_SCRATCH_OFF, (size_t)chunk * fb);
			done += chunk;
		}
		pthread_mutex_unlock(&s->rmu);
	}
	*frames = done;
	dh_cchan_leave(c);
	return r;
}

int32_t dh_audio_close(uint32_t conn, uint32_t ch)
{
	int32_t r = dh_conn_check(conn, 0);
	dh_cchan *c = r ? NULL : dh_cchan_enter(conn, ch, DH_CK_AUDIO);
	if (r) return r;
	int ok = c && au_of(c);
	if (c) dh_cchan_leave(c);
	if (!ok) return DH_E_HANDLE;
	dh_cchan_remove(conn, ch); // the waiters wake; the last call out unmaps
	dha_destroy q; dh_reply_buf m;
	memset(&q, 0, sizeof q);
	q.h.msgh_size = sizeof q; q.h.msgh_id = DHA_DESTROY; q.handle = ch;
	return dh_call_close(conn, &q.h, sizeof(dha_destroy_rep), 0, &m, CLOSE_MS);
}

// dh_audio_get_device: ONE query channel per connection, made by the first call; only one question per connection is on its way at a time, and a caller that comes while
// it is shares its answer (so the provider's work is bounded by the number of connections, not of threads, and a hung CoreAudio holds one call, not one per thread).
// The program never sees the handle. The entry ends with the channel: the record's free_kind (connection end, close) clears it, and a fork clears them all in the child.
// A failed open leaves nothing and the next call tries again. A question that times out leaves the channel: the next question uses it.
struct qent { struct qent *next; int used, busy, waiters; uint32_t conn, ch; uint64_t qid, seq; int32_t rc; dh_audio_device_info res; };
struct qstate { uint32_t magic; struct qent *e; uint64_t qid; }; // the kind of the channel record; magic first, like struct au, and 0: au_of does not take it for a device channel
static pthread_mutex_t qmu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t qcv = PTHREAD_COND_INITIALIZER;
static struct qent *qlist; // entries are never freed: one per connection that asked, reused when it is gone
static uint64_t qserial;

// A fork: the child has the parent's entries, which name rights that are not its own, and qmu may be locked by a thread that does not exist there. The hook (run by the
// library in a real child before any other thread is let in) frees every entry and makes the lock and the condition fresh. It is registered every time right before qmu is
// taken (a fork between the registration and the lock is covered by the hook, a fork before it by the next call), never once: see dh_fork_hook in dh_client_call.h.
static void qreset(void)
{
	pthread_mutex_t fm = PTHREAD_MUTEX_INITIALIZER; pthread_cond_t fc = PTHREAD_COND_INITIALIZER;
	qmu = fm; qcv = fc;
	for (struct qent *p = qlist; p; p = p->next) { p->used = 0; p->busy = 0; p->ch = 0; p->waiters = 0; }
}
static int32_t qlock(void) // DH_E_LIMIT: the library's table of hooks is full; the entry point that can say so does
{
	int32_t r = dh_fork_hook(qreset);
	pthread_mutex_lock(&qmu);
	return r;
}

static void qfree(void *p) // the record is gone (connection ended, or closed): its entry no longer names a channel
{
	struct qstate *st = p; if (!st) return;
	qlock();
	if (st->e->ch && st->e->qid == st->qid) { st->e->ch = 0; if (!st->e->busy) st->e->used = 0; }
	pthread_mutex_unlock(&qmu);
	free(st);
}
static int32_t query_open(struct qent *e, uint32_t conn, uint32_t *ch)
{
	dha_open q; dh_reply_buf m; mach_port_t rx, tx, none = MACH_PORT_NULL; int32_t r;
	if ((r = dh_cchan_bell_new(&rx, &tx))) return r;
	memset(&q, 0, sizeof q);
	q.h.msgh_bits = MACH_MSGH_BITS_COMPLEX; q.h.msgh_size = sizeof q; q.h.msgh_id = DHA_OPEN; q.b.msgh_descriptor_count = 1;
	q.bell = (mach_msg_port_descriptor_t){ .name = tx, .disposition = MACH_MSG_TYPE_MOVE_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	q.body.xflags = DHA_X_QUERY;
	r = dh_call(conn, &q.h, sizeof(dha_open_rep), 2, &m); // the doorbell right is used up; the provider needs none for a query
	dh_cchan_bell_free(&rx, &none);
	if (r) return r;
	uint32_t h; memcpy(&h, (const uint32_t *)dh_reply_body(&m, 2) + 1, sizeof h); // read once
	mach_msg_destroy(&m.h);
	struct qstate *st = calloc(1, sizeof *st);
	qlock(); uint64_t id = ++qserial; pthread_mutex_unlock(&qmu);
	if (st) { st->magic = 0; st->e = e; st->qid = id; }
	if (!h) { free(st); return DH_E_PROVIDER; }
	// the entry names the channel before the record can end (a connection that ends right now runs qfree, which must find it)
	qlock(); e->ch = h; e->qid = id; pthread_mutex_unlock(&qmu);
	r = dh_cchan_add(conn, h, DH_CK_AUDIO, NULL, 0, NULL, NULL, st, qfree); // takes the state, also when it fails (qfree runs)
	if (r) { qlock(); if (e->qid == id) e->ch = 0; pthread_mutex_unlock(&qmu); destroy_at(conn, h); return r; }
	*ch = h;
	return DH_OK;
}

// One question on this connection's channel (made if there is none). The entry is busy: nobody else uses it.
static int32_t query_once(struct qent *e, uint32_t conn, dh_audio_device_info *out)
{
	int32_t r = DH_OK;
	for (int again = 0; again < 2; again++) {
		uint32_t ch; dha_device q; dh_reply_buf m;
		qlock(); ch = e->ch; pthread_mutex_unlock(&qmu);
		if (!ch && (r = query_open(e, conn, &ch))) return r;
		memset(&q, 0, sizeof q);
		q.h.msgh_size = sizeof q; q.h.msgh_id = DHA_DEVICE; q.body.handle = ch;
		r = dh_call(conn, &q.h, sizeof(dha_device_rep), 0, &m);
		if (r == DH_E_HANDLE || r == DH_E_DISCONNECTED || r == DH_E_INVAL) { // the channel is gone (or the provider lost it): once more with a new one, the old one ended
			qlock(); if (e->ch == ch) e->ch = 0; pthread_mutex_unlock(&qmu);
			if (r == DH_E_INVAL) { dh_cchan_remove(conn, ch); destroy_at(conn, ch); }
			continue;
		}
		if (r) return r; // also DH_E_TIMEOUT: the channel stays, the next question uses it
		uint32_t w[5]; memcpy(w, (const uint32_t *)dh_reply_body(&m, 0) + 1, sizeof w); // read once
		if (w[0] & ~DH_AUDIO_DEVICE_PRESENT) return DH_E_PROVIDER;
		if (w[0] ? (w[1] < 8000 || w[1] > 384000 || !w[2] || w[2] > (1u << 20) || w[3] > (1u << 24)) : (w[1] || w[2] || w[3])) return DH_E_PROVIDER;
		*out = (dh_audio_device_info){ w[0], w[1], w[2], w[3], w[4] };
		return DH_OK;
	}
	return r;
}

#ifdef DHA_TEST_HOOKS
// Test builds only. mid_query: called in the asking thread after the question, before the entry is given back (it is still busy). mid_share: called once in a sharer with
// the lock released, after it took note of the question it waits for, so that the entry can be freed and taken by another connection at exactly that moment.
void (*dha_test_mid_query)(void);
void (*dha_test_mid_share)(void);
const void *dha_test_entry_of(uint32_t conn) { const void *r = NULL; qlock(); for (struct qent *p = qlist; p; p = p->next) if (p->used && p->conn == conn) r = p; pthread_mutex_unlock(&qmu); return r; }
#endif
int32_t dh_audio_get_device(uint32_t conn, dh_audio_device_info *out)
{
	int32_t r;
	if (!out) return DH_E_INVAL;
	if ((r = dh_conn_check(conn, 1))) return r;
	if ((r = qlock())) { pthread_mutex_unlock(&qmu); return r; } // the table of fork hooks is full: this kind cannot reset after a fork, so it does not run
	struct qent *e = NULL, *spare = NULL;
	for (struct qent *p = qlist; p; p = p->next) { if (p->used && p->conn == conn) e = p; else if (!p->waiters && (!p->used || (!p->busy && !p->ch)) && !spare) spare = p; } // free, or an entry with no channel that nobody waits on
	if (!e) {
		if (!spare) { spare = calloc(1, sizeof *spare); if (!spare) { pthread_mutex_unlock(&qmu); return DH_E_PROVIDER; } spare->next = qlist; qlist = spare; }
		e = spare; e->used = 1; e->busy = 0; e->conn = conn; e->ch = 0; e->seq++; // seq only rises
		pthread_cond_broadcast(&qcv);
	}
	if (e->busy) { // a question of this connection is on its way: share its answer
		uint64_t mine = e->seq; e->waiters++; // a counted sharer keeps the entry: no other connection can take it while it sleeps, so the answer is the answer of its own question
#ifdef DHA_TEST_HOOKS
		if (dha_test_mid_share) { void (*h)(void) = dha_test_mid_share; dha_test_mid_share = 0; pthread_mutex_unlock(&qmu); h(); qlock(); }
#endif
		while (e->busy && e->seq == mine) pthread_cond_wait(&qcv, &qmu);
		e->waiters--;
		r = e->rc; if (!r) *out = e->res;
		pthread_mutex_unlock(&qmu);
		return r;
	}
	e->busy = 1;
	pthread_mutex_unlock(&qmu);
	dh_audio_device_info res; memset(&res, 0, sizeof res);
	r = query_once(e, conn, &res);
#ifdef DHA_TEST_HOOKS
	if (dha_test_mid_query) { void (*h)(void) = dha_test_mid_query; dha_test_mid_query = 0; h(); }
#endif
	qlock();
	e->rc = r; if (!r) e->res = res;
	e->seq++; e->busy = 0;
	pthread_cond_broadcast(&qcv);
	pthread_mutex_unlock(&qmu);
	if (!r) *out = res;
	return r;
}
