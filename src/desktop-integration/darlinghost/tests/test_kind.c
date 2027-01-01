// SPDX-License-Identifier: GPL-3.0-only
// test_kind: a channel kind with nothing behind it, for the tests of the channel layer. Linked only into channel.sh's test build of the
// provider. Two worker threads finish slow closes and late replies; they are never recreated, so they do not move the port counts.
#include "test_kind.h"
#include "dh_channel.h"
#include <mach/mach.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

enum { HELD = 8, JOBS = 1024 };
struct st { dh_chan *ch; uint32_t handle, flags, close_ms; int late, mute; mach_port_t held[HELD], req[2], mv, cp, mk; }; // late: late-reply jobs still queued
struct job { struct st *s; int slot; uint64_t due; unsigned gate; int32_t reply_id; uint32_t extra; }; // slot -1: finish the close; -2: dh_chan_disconnect(extra)
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static struct job jobs[JOBS]; static int njobs;
static atomic_uint gate; // SIGUSR2 adds one; a gated close waits for the next one
static atomic_int opens, closes, closed, controls, badrefs, fault;
static mach_port_t self(void) { return mach_task_self(); }

static int srefs(mach_port_t p) { mach_port_urefs_t u = 0; return mach_port_get_refs(self(), p, MACH_PORT_RIGHT_SEND, &u) ? -1 : (int)u; }
static mach_port_t newport(int sends) { mach_port_t p = 0; mach_port_allocate(self(), MACH_PORT_RIGHT_RECEIVE, &p); while (sends--) mach_port_insert_right(self(), p, p, MACH_MSG_TYPE_MAKE_SEND); return p; }

// Reply rights: every third one MOVE_SEND of mv, COPY_SEND of cp, MAKE_SEND of mk. Whatever happens to the reply, the channel must be left
// with 0, 1 and 0 send references on them.
static void fill(struct st *s, dh_rsp *r, int n)
{
	for (int i = 0; i < n; i++) {
		if (i % 3 == 0) mach_port_insert_right(self(), s->mv, s->mv, MACH_MSG_TYPE_MAKE_SEND);
		r->ports[i].name = i % 3 == 0 ? s->mv : i % 3 == 1 ? s->cp : s->mk;
		r->ports[i].disposition = i % 3 == 0 ? MACH_MSG_TYPE_MOVE_SEND : i % 3 == 1 ? MACH_MSG_TYPE_COPY_SEND : MACH_MSG_TYPE_MAKE_SEND;
	}
}

static void spoil(struct st *s, dh_rsp *r, uint32_t bad)
{
	if (bad < TK_BAD || bad >= TK_TAKE) return;
	if (r->ports[bad - TK_BAD].disposition == MACH_MSG_TYPE_MOVE_SEND) mach_port_deallocate(self(), s->mv);
	r->ports[bad - TK_BAD].name = 0x7fffff03;
}

static void drop_req(const mach_port_t *p) { for (int i = 0; i < 2; i++) if (mach_port_deallocate(self(), p[i])) badrefs++; } // refused: someone else released our reference
static void destroy(struct st *s)
{
	if (srefs(s->mv) != 0 || srefs(s->cp) != 1 || srefs(s->mk) != 0) { badrefs++; fprintf(stderr, "test-kind: send refs %d %d %d, want 0 1 0\n", srefs(s->mv), srefs(s->cp), srefs(s->mk)); }
	mach_port_deallocate(self(), s->cp);
	mach_port_t p[3] = { s->mv, s->cp, s->mk };
	for (int i = 0; i < 3; i++) mach_port_mod_refs(self(), p[i], MACH_PORT_RIGHT_RECEIVE, -1);
	free(s);
}
static void finish(struct st *s) { dh_chan *ch = s->ch; if (dh_chan_handle(ch) != s->handle) badrefs++; drop_req(s->req); destroy(s); closed++; dh_chan_closed(ch); }

static uint64_t now(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }
static int ready(const struct job *j) { return j->due <= now() && (j->slot != -1 || (!j->s->late && (!(j->s->flags & TK_GATED) || atomic_load(&gate) != j->gate))); }
static void *worker(void *a)
{
	pthread_mutex_lock(&mu);
	for (;;) {
		int i = 0; while (i < njobs && !ready(&jobs[i])) i++;
		if (i == njobs) {
			struct timespec t = { 0, 2000000 };
			if (njobs) pthread_cond_timedwait_relative_np(&cv, &mu, &t); else pthread_cond_wait(&cv, &mu);
			continue;
		}
		struct job j = jobs[i]; jobs[i] = jobs[--njobs];
		mach_port_t p = MACH_PORT_NULL;
		if (j.slot >= 0) { p = j.s->held[j.slot]; j.s->held[j.slot] = MACH_PORT_NULL; j.s->late--; } // null: close() has answered it
		pthread_mutex_unlock(&mu);
		uint32_t x[2] = { 4711, 0 };
		if (j.slot == -2) { dh_chan_disconnect(j.s->ch, (int32_t)j.extra); pthread_mutex_lock(&mu); j.s->late--; pthread_mutex_unlock(&mu); } // late keeps the finish job back
		else if (j.slot == -1) finish(j.s); else if (p != MACH_PORT_NULL) dh_late_reply(p, j.reply_id, DH_OK, x, j.extra);
		pthread_mutex_lock(&mu);
	}
	return a;
}
static void add_job(struct job j) { if (njobs == JOBS) abort(); jobs[njobs++] = j; pthread_cond_broadcast(&cv); } // under mu
static void on_gate(int sig) { (void)sig; atomic_fetch_add(&gate, 1); }
static mach_port_t main_thread; // it ends in dispatch_main(), and its name turns dead some time later
__attribute__((constructor)) static void start(void) { pthread_t t; main_thread = pthread_mach_thread_np(pthread_self()); signal(SIGUSR2, on_gate); for (int i = 0; i < 2; i++) pthread_create(&t, 0, worker, 0); }

static int32_t tk_do_open(dh_chan *ch, const dh_req *q, dh_rsp *r, void **state)
{
	const __typeof__(((tk_open *)0)->body) *b = q->body;
	struct st *s = calloc(1, sizeof *s);
	opens++;
	*s = (struct st){ .ch = ch, .handle = dh_chan_handle(ch), .flags = b->flags, .close_ms = b->close_ms, .req = { q->ports[0], q->ports[1] }, .mv = newport(0), .cp = newport(1), .mk = newport(0) };
	int32_t st = dh_chan_reserve(ch, dh_u64(b->reserve_lo, b->reserve_hi));
	if (!st && (b->flags & TK_TWICE)) st = dh_chan_reserve(ch, dh_u64(b->reserve_lo, b->reserve_hi));
	if (b->stall_ms) usleep(b->stall_ms * 1000);
	if (!st) st = b->fail;
	if (st) { destroy(s); r->ports[0].name = self(); r->ports[0].disposition = MACH_MSG_TYPE_COPY_SEND; r->body[1] = r->body[5] = 77; return st; } // junk the core must not send
	fill(s, r, TK_OPEN_REP_DESC); spoil(s, r, b->bad);
	if (b->flags & TK_DISC_OPEN) dh_chan_disconnect(ch, TK_REASON_OPEN);
	r->body[2] = q->conn_id; r->body[3] = q->conn_flags; r->body[4] = q->provider_mode; r->body[5] = dh_chan_handle(ch);
	atomic_store(&fault, (int)b->fault);
	*state = s;
	return DH_OK;
}

static int32_t tk_control(dh_chan *ch, void *state, const dh_req *q, dh_rsp *r)
{
	struct st *s = state;
	controls++;
	if (q->n_ports) {
		const __typeof__(((tk_ports *)0)->body) *b = q->body;
		if (b->bad == TK_TAKE) {
			mach_port_t p = dh_take_reply(ch);
			if (p != MACH_PORT_NULL) { mach_port_deallocate(self(), p); drop_req(q->ports); } // the rights are ours, whatever we return
			return b->status; // without a right taken they are ours only with DH_OK
		}
		fill(s, r, TK_PORTS_REP_DESC); spoil(s, r, b->bad);
		for (int i = 1; i < DH_REPLY_MAX_BODY / 4; i++) r->body[i] = (uint32_t)i;
		if (!b->status) drop_req(q->ports);
		atomic_store(&fault, (int)b->fault);
		return b->status;
	}
	const __typeof__(((tk_ctl *)0)->body) *b = q->body;
	r->body[1] = b->a_lo;
	switch (b->op) {
	case TK_FAIL: return (int32_t)b->a_lo;
	case TK_RESERVE: return dh_chan_reserve(ch, dh_u64(b->a_lo, b->a_hi));
	case TK_EARLY_CLOSED: dh_chan_closed(ch); return DH_OK;
	case TK_TAKE_TWICE: {
		mach_port_t p = dh_take_reply(ch); uint32_t second = dh_take_reply(ch);
		dh_late_reply(p, q->id + 100, DH_OK, &second, 1); // from the control queue itself
		return DH_E_FAULT; } // ignored
	case TK_DISC: for (uint32_t i = 0; i < (b->a_hi ? b->a_hi : 1); i++) dh_chan_disconnect(ch, (int32_t)b->a_lo); return DH_OK;
	case TK_FIND: {
		dh_chan *f = dh_chan_find_test(q, b->a_lo, b->a_hi);
		r->body[1] = f ? dh_chan_handle(f) : 0;
		return f && ((struct st *)dh_chan_state(f))->ch != f ? DH_E_FAULT : DH_OK; } // the state is the found channel's own
	case TK_RELABEL: dh_chan_test_relabel(ch, (int32_t)b->a_hi, b->a_lo); return DH_OK;
	case TK_DISC_LATER:
		pthread_mutex_lock(&mu); s->late++; add_job((struct job){ .s = s, .slot = -2, .due = now() + b->a_hi * 1000ull, .extra = b->a_lo }); pthread_mutex_unlock(&mu);
		return DH_OK;
	case TK_LATE: case TK_LATE_BAD: case TK_LATE_MUTE: {
		mach_port_t p = dh_take_reply(ch); int i = 0;
		if (p == MACH_PORT_NULL) return DH_OK;
		pthread_mutex_lock(&mu); s->mute |= b->op == TK_LATE_MUTE;
		while (i < HELD && s->held[i] != MACH_PORT_NULL) i++;
		if (i < HELD) { s->held[i] = p; s->late++; add_job((struct job){ .s = s, .slot = i, .due = now() + b->a_lo * 1000ull, .reply_id = q->id + 100, .extra = b->op == TK_LATE ? 1 : 2 }); }
		pthread_mutex_unlock(&mu);
		if (i == HELD) dh_late_reply(p, q->id + 100, DH_E_LIMIT, &(uint32_t){ 0 }, 1);
		return DH_E_FAULT; } // ignored
	}
	return DH_OK;
}

static void tk_close(dh_chan *ch, void *state)
{
	struct st *s = state; mach_port_t p[HELD];
	closes++; if (dh_chan_handle(ch) != s->handle) badrefs++; // still the same while closing, from any thread, until dh_chan_closed
	pthread_mutex_lock(&mu);
	for (int i = 0; i < HELD; i++) { p[i] = s->held[i]; s->held[i] = MACH_PORT_NULL; } // the jobs find nothing left to answer
	for (int i = 0; i < njobs; i++) if (jobs[i].s == s) jobs[i].due = 0;
	int now_ = (s->flags & TK_INLINE) && !s->late, mute = s->mute;
	if (s->flags & TK_DISC_CLOSE) dh_chan_disconnect(ch, TK_REASON_CLOSE); // never blocks; before the finish job can run
	if (!now_) add_job((struct job){ .s = s, .slot = -1, .due = now() + s->close_ms * 1000000ull, .gate = atomic_load(&gate) });
	pthread_mutex_unlock(&mu); // s may be gone from here on
	// only channels of the first kind hold late replies in the tests
	for (int i = 0; i < HELD; i++) if (p[i] != MACH_PORT_NULL) { if (mute) mach_port_deallocate(self(), p[i]); else dh_late_reply(p[i], TK_BASE + TK_CTL + 100, DH_E_DISCONNECTED, &(uint32_t){ 0 }, 1); }
	if (now_) finish(s);
}

// User references over every name that is not a kernel object: threads come and go with load, and their ports are kernel objects. Memory
// entries, which real channels send, are counted on their own.
static int tk_stats(char *buf, size_t n)
{
	mach_port_name_array_t nm; mach_port_type_array_t ty; mach_msg_type_number_t nn = 0, nt = 0; int refs = 0, dead = 0, recv = 0, idle = 0, entries = 0;
	if (mach_port_names(self(), &nm, &nn, &ty, &nt)) return 0;
	for (unsigned i = 0; i < nn; i++) {
		natural_t k = 0; mach_vm_address_t a; mach_port_urefs_t u = 0;
		if (nm[i] == main_thread || (!(ty[i] & MACH_PORT_TYPE_DEAD_NAME) && !mach_port_kobject(self(), nm[i], &k, &a) && k && k != IPC_OTYPE_UNKNOWN)) { entries += k == IPC_OTYPE_NAMED_ENTRY; continue; } // UNKNOWN is what macOS 26 says for an ordinary port
		mach_port_status_t ps = { 0 }; mach_msg_type_number_t c = MACH_PORT_RECEIVE_STATUS_COUNT;
		if ((ty[i] & MACH_PORT_TYPE_RECEIVE) && !mach_port_get_attributes(self(), nm[i], MACH_PORT_RECEIVE_STATUS, (mach_port_info_t)&ps, &c)) {
			if (ps.mps_srights || ps.mps_sorights || ps.mps_msgcount || ps.mps_flags) recv++; else idle++; // idle: like the reply port of each thread
		}
		if (!mach_port_get_refs(self(), nm[i], MACH_PORT_RIGHT_SEND, &u)) refs += (int)u;
		if (!mach_port_get_refs(self(), nm[i], MACH_PORT_RIGHT_SEND_ONCE, &u)) refs += (int)u;
		if (!mach_port_get_refs(self(), nm[i], MACH_PORT_RIGHT_DEAD_NAME, &u)) dead += (int)u;
	}
	vm_deallocate(self(), (vm_address_t)nm, nn * sizeof *nm); vm_deallocate(self(), (vm_address_t)ty, nt * sizeof *ty);
	return snprintf(buf, n, "opens=%d closes=%d closed=%d controls=%d badrefs=%d refs=%d dead=%d recv=%d idle=%d entries=%d", opens, closes, closed, controls, badrefs, refs, dead, recv, idle, entries);
}

static const dh_msg_schema rows[] = TK_ROWS(TK_BASE), rows2[] = TK_ROWS(TK_BASE2);
#define OPS(NAME, B, ROWS) { .name = NAME, .first_id = (B), .last_id = (B) + 199, .open_id = (B) + TK_OPEN, .destroy_id = (B) + TK_DESTROY, .schema = ROWS, \
	.n_schema = sizeof ROWS / sizeof *ROWS, .open = tk_do_open, .control = tk_control, .close = tk_close, .stats = (B) == TK_BASE ? tk_stats : 0, .max_per_process = (B) == TK_BASE2 ? 3 : 0 }
const dh_channel_ops dh_test_kind = OPS("test", TK_BASE, rows), dh_test_kind2 = OPS("test2", TK_BASE2, rows2);

static mach_port_t full; // made at start, so that it is in every baseline
__attribute__((constructor)) static void make_full(void)
{
	full = newport(1);
	for (kern_return_t kr = 0; !kr; ) {
		mach_msg_header_t q = { .msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), .msgh_size = sizeof q, .msgh_remote_port = full };
		if ((kr = mach_msg(&q, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof q, 0, 0, 0, 0))) mach_msg_destroy(&q);
	}
}

// The provider's mach_msg in this build (-Dmach_msg=dh_test_mach_msg on dh_provider.c only). A send-once right never meets a full queue, so
// for a fault the message goes to a full port instead: the kernel then hands the rights back in it exactly as in a real timeout.
mach_msg_return_t dh_test_mach_msg(mach_msg_header_t *h, mach_msg_option_t opt, mach_msg_size_t ssize, mach_msg_size_t rsize, mach_port_name_t rname, mach_msg_timeout_t ms, mach_port_name_t notify)
{
	int id = h->msgh_id, f = 0;
	if ((opt & MACH_SEND_MSG) && (id == TK_BASE + 100 + TK_OPEN || id == TK_BASE + 100 + TK_PORTS)) f = atomic_exchange(&fault, 0);
	if (!f) return mach_msg(h, opt, ssize, rsize, rname, ms, notify);
	mach_port_t to = h->msgh_remote_port;
	h->msgh_remote_port = full; h->msgh_bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
	kern_return_t kr = mach_msg(h, opt, ssize, rsize, rname, 0, notify);
	fprintf(stderr, "test-kind: fault on reply %d, kr=%#x\n", id, kr);
	mach_port_deallocate(self(), h->msgh_remote_port); // the reference that came back for the full port
	h->msgh_remote_port = to; h->msgh_bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_PORT_SEND_ONCE, 0);
	return f == TK_F_TIMED_OUT ? MACH_SEND_TIMED_OUT : MACH_SEND_INTERRUPTED;
}
