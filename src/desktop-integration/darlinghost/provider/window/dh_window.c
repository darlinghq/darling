// SPDX-License-Identifier: GPL-3.0-only
// dh_window: the window kind, phase 1. One object per channel, a window or the connection's queue (win 0). The control queue runs open,
// control and close and never waits. Everything else runs on the window's own serial queue (q): the doorbell source, the flush, the
// retry timer, and the only writer of the event queue (evq) and of the ring. The object is reference counted: the channel, the
// doorbell source until its cancel handler has run, and every queued block and armed timer hold one. The last release calls dh_chan_closed().
#include "dh_window.h"
#include <dispatch/dispatch.h>
#include <os/lock.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "dh_evq.h"
#include "dh_log.h"
#include "dh_pbell.h"
#include "dh_region.h"
#include "dh_ring.h"
#include "dh_menu_proto.h"
#include "dh_window_proto.h"

// Not in dh_channel.h yet (chan-more, and N5 of the audio lane): the handle, known from open() on, and the end of the connection.

typedef struct dh_win {
	atomic_uint refs;
	dh_chan *ch;
	uint32_t conn_id, handle, provider_mode, max_w, max_h;
	int is_queue, offscreen, test;
	dh_region region;
	dhw_region *reg;
	mach_port_t guest_bell; // the guest's doorbell, a send right the channel owns
	dh_pbell bell;
	dispatch_queue_t q;
	dispatch_source_t src, timer;
	const dhw_seam *seam;
	void *draw;
	os_unfair_lock lock; // closing, pending
	int closing;
	uint32_t pending; // queued jobs; a flood of requests ends the connection, as a flood of events does
	atomic_int dead;  // the connection was ended (or is being): no more work
	// q only from here on
	dh_ring ring;
	uint32_t backoff_ms, last_count, bad_frames, last_resize; // last_resize: ring index of the newest RESIZE pushed, valid if have_resize
	int have_resize;
	int draw_due;               // a draw without a new frame is wanted: the seam asked for it and its time has come, or a wake
	uint64_t look_ns, redraw_ns; // see arm()
	uint64_t next_draw_ns;      // q only: no draw starts before this (the end of the last draw + max(4 ms, its duration))
	dhq evq;
} dh_win;

static atomic_int n_open, n_closing, n_busy; // windows open and closing; takes that found the region lock held
static _Atomic(const dhw_seam *) cur_seam;
static const dhw_seam no_seam;
void dhw_set_seam(const dhw_seam *s) { atomic_store(&cur_seam, s); }

// The connections' queues: one each, found by connection id.
static struct { uint32_t conn; dh_win *w; } queues[DH_CHAN_MAX_TOTAL];
static os_unfair_lock qlock = OS_UNFAIR_LOCK_INIT;
static int queue_exists(uint32_t conn) {
	int f = 0;
	os_unfair_lock_lock(&qlock);
	for (int i = 0; i < DH_CHAN_MAX_TOTAL; i++) f |= queues[i].w && queues[i].conn == conn;
	os_unfair_lock_unlock(&qlock);
	return f;
}
static int queue_claim(uint32_t conn, dh_win *w) {
	int at = -1;
	os_unfair_lock_lock(&qlock);
	for (int i = 0; i < DH_CHAN_MAX_TOTAL; i++) {
		if (queues[i].w && queues[i].conn == conn) { at = -2; break; }
		if (!queues[i].w && at < 0) at = i;
	}
	if (at >= 0) { queues[at].conn = conn; queues[at].w = w; }
	os_unfair_lock_unlock(&qlock);
	return at >= 0;
}
static void queue_release(dh_win *w) {
	os_unfair_lock_lock(&qlock);
	for (int i = 0; i < DH_CHAN_MAX_TOTAL; i++) if (queues[i].w == w) queues[i].w = NULL;
	os_unfair_lock_unlock(&qlock);
}

#ifdef DHW_TEST_HOOKS
uint64_t (*dh_window_now)(void);
#endif
static int can_show(void) { const dhw_seam *s = atomic_load(&cur_seam); return s && s->set; }
static uint64_t now_ns(void) {
#ifdef DHW_TEST_HOOKS
	uint64_t (*f)(void) = __atomic_load_n(&dh_window_now, __ATOMIC_ACQUIRE);
	if (f) return f();
#endif
	return clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
}
#define DHW_MIN_DRAW_GAP_NS (4ull * NSEC_PER_MSEC)
static void hold(dh_win *w) { atomic_fetch_add(&w->refs, 1); }
// The last reference was given back: the window goes away on its own queue q, never on the control queue or on the thread that gave the last
// reference (seam->close, the surface release and the unmap are the window's own work). q is released inside its own block, which it keeps alive.
static void final_close(void *p) {
	dh_win *w = p;
	dh_chan *ch = w->ch;
	if (w->seam->close) w->seam->close(w->draw);
	dh_region_destroy(&w->region);
	mach_port_deallocate(mach_task_self(), w->guest_bell);
	dispatch_release(w->src); dispatch_release(w->timer); dispatch_release(w->q); // the bell's rights went in the cancel handler, which has run: it held a reference
	free(w);
	atomic_fetch_sub(&n_closing, 1);
	dh_chan_closed(ch);
}
static void put(dh_win *w) {
	if (atomic_fetch_sub(&w->refs, 1) != 1) return;
	dispatch_async_f(w->q, w, final_close);
}

// The one place that ends the connection (N5). Any thread that holds a reference; once only.
static void win_disconnect(dh_win *w, int32_t code, const char *why) {
	if (atomic_exchange(&w->dead, 1)) return;
	dh_log_guest("dh-window: conn=%u win=%u: %s\n", w->conn_id, w->handle, why);
	dh_chan_disconnect(w->ch, code);
}

static int push_one(void *ctx, const dh_event *ev) {
	dh_win *w = ctx; uint32_t done = 0, at = w->ring.own;
	int32_t r = dh_ring_push(&w->ring, ev, 1, &done);
	if (r >= 0 && done && ev->type == DH_EV_RESIZE) { w->last_resize = at; w->have_resize = 1; }
	return r < 0 ? (int)r : (int)done;
}

// The window's one timer, for two things: look again at the region (look_ns) and call the seam again that asked for it (redraw_ns); 0 is not wanted.
// It is set to the earlier one each time, so a present never waits for a later retry of the seam. Its clock is the real one, not the tests' now_ns.
static uint64_t timer_ns(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }
static void arm(dh_win *w) { // q only
	uint64_t at = w->look_ns && (!w->redraw_ns || w->look_ns < w->redraw_ns) ? w->look_ns : w->redraw_ns, now = timer_ns();
	dispatch_source_set_timer(w->timer, at ? dispatch_time(DISPATCH_TIME_NOW, at > now ? (int64_t)(at - now) : 0) : DISPATCH_TIME_FOREVER, DISPATCH_TIME_FOREVER, 0);
}
static void look_in(dh_win *w, uint32_t ms) { w->look_ns = timer_ns() + ms * NSEC_PER_MSEC; arm(w); } // q only

static void draw_frame(dh_win *w, const dhw_frame *f) {
	uint32_t ms = 0;
	if (!w->seam->frame) return;
	uint64_t t0 = now_ns();
	int again = w->seam->frame(w->draw, f, &ms) == DHW_DRAW_RETRY;
	uint64_t t1 = now_ns(), dur = t1 - t0; // one window never uses more than about half a core: the next draw starts max(4 ms, this one's duration) after this one ended
	w->next_draw_ns = t1 + (dur > DHW_MIN_DRAW_GAP_NS ? dur : DHW_MIN_DRAW_GAP_NS);
	w->redraw_ns = again ? timer_ns() + (ms ? ms : 8) * NSEC_PER_MSEC : 0;
	arm(w);
}

static void take_frame(dh_win *w) {
	dhw_frame f;
	switch (dhw_take(w->reg, w->max_w, w->max_h, &f)) {
	case DHW_BUSY: // a guest or a driver holds the lock, and may let go without a doorbell
		atomic_fetch_add(&n_busy, 1);
		w->backoff_ms = w->backoff_ms ? (w->backoff_ms < 64 ? w->backoff_ms * 2 : 64) : 1;
		look_in(w, w->backoff_ms);
		return;
	case DHW_BAD: // the box is consumed; the guest wrote a size or scale it may not
		w->backoff_ms = 0;
		if (!(++w->bad_frames & (w->bad_frames - 1))) dh_log_guest("dh-window: conn=%u win=%u: bad frame (%u so far)\n", w->conn_id, w->handle, w->bad_frames);
		return;
	case DHW_TAKEN: break;
	default: w->backoff_ms = 0; return;
	}
	w->backoff_ms = 0;
	int changed = f.count != w->last_count;
	if (changed && (w->provider_mode & DH_MODE_TEST)) dh_log("dh-window: frame win=%u n=%u %ux%u@%u\n", w->handle, f.count, f.w, f.h, f.scale_pct);
	w->last_count = f.count;
	if (changed || f.x1 > f.x0) draw_frame(w, &f);
	if (f.notify && dhq_done(&w->evq, f.count, 0, now_ns()) == DHQ_OVERFLOW) win_disconnect(w, DHW_DISC_PRESENT_DONE_OVERFLOW, "present-done overflow");
}

// q only. The doorbell message is already taken by whoever calls this, and the region and the ring are read only now.
static void pump(dh_win *w) {
	os_unfair_lock_lock(&w->lock);
	int stop = w->closing;
	os_unfair_lock_unlock(&w->lock);
	if (stop || atomic_load(&w->dead)) return;
	if (!w->is_queue) {
		uint64_t now = now_ns();
		if (now < w->next_draw_ns) { // too soon after the last draw: what comes meanwhile stays in the region (it joins into one frame), the timer looks again
			uint64_t left = w->next_draw_ns - now;
			look_in(w, (uint32_t)((left + NSEC_PER_MSEC - 1) / NSEC_PER_MSEC));
		} else {
			take_frame(w);
			if (w->draw_due) { w->draw_due = 0; draw_frame(w, NULL); }
		}
	}
	int32_t n = dhq_flush(&w->evq, push_one, w);
	if (n < 0) { win_disconnect(w, DHW_DISC_BAD_RING_TAIL, "bad ring tail"); return; }
	if (n > 0) dh_bell_ring(w->guest_bell); // after every publish; a full queue counts as rung
}

static void on_bell(void *p) {
	dh_win *w = p;
	dh_bell_wait(w->bell.rx, 0); // take the message first. Whatever it says, look again: DH_OK only means something came
	pump(w);
}
static void on_cancel(void *p) {
	dh_win *w = p;
	dh_pbell_close(&w->bell);
	put(w); // the source's reference
}
static void on_timer(void *p) {
	dh_win *w = p; uint64_t now = timer_ns();
	if (w->look_ns && now >= w->look_ns) w->look_ns = 0;
	if (w->redraw_ns && now >= w->redraw_ns) { w->redraw_ns = 0; w->draw_due = 1; }
	pump(w);
	arm(w);
}
static void on_timer_cancel(void *p) { put(p); } // the timer's reference

// The window's wake for a seam (dhw_seam_cfg.wake). Any thread; never blocks. The window may be on its last reference, so the count is raised only
// while it is not 0. The draw itself runs on the window's own queue q, never on the control queue or on main.
static void on_wake(void *p) {
	dh_win *w = p;
	w->draw_due = 1; // q only
	pump(w);
	put(w);
}
static void win_wake(void *p) {
	dh_win *w = p; unsigned n = atomic_load(&w->refs);
	while (n && !atomic_compare_exchange_weak(&w->refs, &n, n + 1)) ;
	if (!n) return;
	os_unfair_lock_lock(&w->lock);
	int stop = w->closing;
	os_unfair_lock_unlock(&w->lock);
	if (stop || atomic_load(&w->dead)) { put(w); return; }
	dispatch_async_f(w->q, w, on_wake);
}

typedef struct { dh_win *w; int frame; dh_event ev; uint32_t fw, fh, scale; } job; // frame: the SET FRAME's size and scale
// A RESIZE that was pushed and lies at or after the guest's tail is unread. A tail that breaks the ring's rules counts as unread.
static int resize_unread(dh_win *w) {
	uint32_t n;
	if (!w->have_resize) return 0;
	if (dh_ring_avail(&w->ring, &n) != DH_OK) return 1;
	if ((int32_t)(w->ring.seen - w->last_resize) > 0) { w->have_resize = 0; return 0; } // read: nothing is pending any more
	return 1;
}
// What the connection's queue holds and the guest has not taken; a ring that breaks its rules counts as full.
enum { DHW_CHOICES_MAX = 16 };
static uint32_t choices_waiting(dh_win *w) {
	uint32_t room;
	return dh_ring_avail(&w->ring, &room) != DH_OK ? DHW_RING_N : w->evq.count + DHW_RING_N - room;
}
static void job_run(void *p) {
	job *j = p; dh_win *w = j->w; int closing;
	os_unfair_lock_lock(&w->lock);
	w->pending--; closing = w->closing;
	os_unfair_lock_unlock(&w->lock);
	if (!closing && !atomic_load(&w->dead)) {
		if (j->frame) { // offscreen the applied size and scale are the ones asked for
			if (dhq_frame_set(&w->evq, j->fw, j->fh, j->scale, j->fw, j->fh, resize_unread(w), now_ns()) == DHQ_OVERFLOW) win_disconnect(w, DHW_DISC_QUEUE_OVERFLOW, "event queue overflow");
		} else if (j->ev.type == DH_EV_MENU && choices_waiting(w) >= DHW_CHOICES_MAX) {
			const dhw_seam *s = atomic_load(&cur_seam);
			if (s && s->menu_full) s->menu_full(w);
		} else if (dhq_push(&w->evq, &j->ev) == DHQ_OVERFLOW) win_disconnect(w, DHW_DISC_QUEUE_OVERFLOW, "event queue overflow");
		pump(w);
	}
	free(j); put(w);
}
static int32_t submit(dh_win *w, const job *src) {
	job *j = malloc(sizeof *j);
	if (!j) return DH_E_PROVIDER;
	*j = *src; j->w = w;
	os_unfair_lock_lock(&w->lock);
	int ok = !w->closing && w->pending < 2 * DHQ_MAX; // more than a full queue and a ring can wait for, so a lagging queue is not mistaken for a flood
	if (ok) { w->pending++; hold(w); }
	os_unfair_lock_unlock(&w->lock);
	if (!ok) { free(j); win_disconnect(w, DHW_DISC_TOO_MANY_REQUESTS, "too many requests waiting"); return DH_E_LIMIT; }
	dispatch_async_f(w->q, j, job_run);
	return DH_OK;
}

// An event of the real window (dhw_seam_cfg.event). Any thread; the same rule for the last reference as win_wake.
static void win_event(void *p, const dh_event *ev) {
	dh_win *w = p; unsigned n = atomic_load(&w->refs);
	while (n && !atomic_compare_exchange_weak(&w->refs, &n, n + 1)) ;
	if (!n) return;
	os_unfair_lock_lock(&w->lock);
	int stop = w->closing;
	os_unfair_lock_unlock(&w->lock);
	if (!stop && !atomic_load(&w->dead)) submit(w, &(job){ .ev = *ev });
	put(w);
}

static int32_t win_open(dh_chan *ch, const dh_req *q, dh_rsp *r, void **state) {
	dhw_create_body b; int32_t st; uint64_t bytes;
	if (q->body_size < sizeof b) return DH_E_INVAL;
	memcpy(&b, q->body, sizeof b);
	if (!dh_bell_target_ok(q->ports[0])) return DH_E_INVAL; // a send to a kernel object, or to a port of ours, must never be rung; the core destroys q->ports
	dhw_ctx c = { .offscreen = !!(q->conn_flags & DH_OFFSCREEN), .test = !!(q->conn_flags & DH_TEST), .has_queue = queue_exists(q->conn_id), .can_show = can_show() };
	if ((st = dhw_check_create(&b, &c))) return st;
	int is_queue = b.kind == DHW_KIND_QUEUE;
	bytes = is_queue ? DHW_OFF_PIXELS : dhw_region_bytes(b.desc.max_w, b.desc.max_h);
	if (!bytes || !dh_region_round(bytes)) return DH_E_INVAL;
	if ((st = dh_chan_reserve(ch, dh_region_round(bytes)))) return st; // the core takes it back when this open fails
	dh_win *w = calloc(1, sizeof *w);
	if (!w) return DH_E_PROVIDER;
	w->refs = 2; // the channel and the doorbell source
	w->ch = ch; w->conn_id = q->conn_id; w->handle = dh_chan_handle(ch); w->provider_mode = q->provider_mode;
	w->is_queue = is_queue; w->offscreen = c.offscreen; w->test = c.test; w->lock = OS_UNFAIR_LOCK_INIT;
	w->max_w = is_queue ? 1 : b.desc.max_w; w->max_h = is_queue ? 1 : b.desc.max_h;
	w->seam = is_queue || !atomic_load(&cur_seam) ? &no_seam : atomic_load(&cur_seam);
	int registered = 0, seamed = 0;
	if (is_queue && !(registered = queue_claim(q->conn_id, w))) { st = DH_E_LIMIT; goto fail; }
	if ((st = dh_region_create(&w->region, bytes))) goto fail;
	w->reg = w->region.addr;
	if ((st = dh_pbell_open(&w->bell))) goto fail;
	if ((st = dh_ring_init(&w->ring, DH_RING_PRODUCER, &w->reg->head, &w->reg->tail, w->reg->events, DHW_RING_N, sizeof(dh_event)))) goto fail;
	dhq_init(&w->evq, is_queue ? 1 : b.desc.w, is_queue ? 1 : b.desc.h, is_queue ? 100 : b.desc.scale_pct, w->max_w, w->max_h);
	if (w->seam->open) {
		dhw_seam_cfg sc = { w->reg, w->max_w, w->max_h, b.desc.pixel_order, b.desc.alpha, w->conn_id, w, win_wake,
		                    w->offscreen, b.desc.w, b.desc.h, b.desc.scale_pct, b.desc.style, win_event };
		if ((st = w->seam->open(&sc, &w->draw))) goto fail;
		seamed = 1;
	}
	r->body[2] = w->region.size; // all of w that open reads is read before the source has its handlers: they then own it
	r->ports[0].name = w->region.entry; r->ports[0].disposition = MACH_MSG_TYPE_COPY_SEND;
	r->ports[1].name = w->bell.tx; r->ports[1].disposition = MACH_MSG_TYPE_COPY_SEND;
	w->q = dispatch_queue_create("dh-window", DISPATCH_QUEUE_SERIAL);
	w->src = w->q ? dispatch_source_create(DISPATCH_SOURCE_TYPE_MACH_RECV, w->bell.rx, 0, w->q) : NULL;
	if (!w->src) { st = DH_E_PROVIDER; goto fail; }
	if (!(w->timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, w->q))) { dispatch_resume(w->src); dispatch_source_cancel(w->src); dispatch_release(w->src); st = DH_E_PROVIDER; goto fail; } // a source is released only after its first resume
	w->guest_bell = q->ports[0]; // the channel owns it from here on
	dispatch_set_context(w->src, w);
	dispatch_source_set_event_handler_f(w->src, on_bell);
	dispatch_source_set_cancel_handler_f(w->src, on_cancel);
	atomic_fetch_add(&n_open, 1);
	if (w->provider_mode & DH_MODE_TEST) dh_log("dh-window: open conn=%u win=%u\n", w->conn_id, w->handle);
	*state = w;
	hold(w); // the timer
	dispatch_set_context(w->timer, w);
	dispatch_source_set_event_handler_f(w->timer, on_timer);
	dispatch_source_set_cancel_handler_f(w->timer, on_timer_cancel);
	dispatch_resume(w->timer);
	dispatch_resume(w->src);
	return DH_OK;
fail:
	if (seamed && w->seam->close) w->seam->close(w->draw);
	if (w->q) dispatch_release(w->q);
	dh_pbell_close(&w->bell);
	dh_region_destroy(&w->region);
	if (registered) queue_release(w);
	free(w);
	return st;
}

static int32_t win_control(dh_chan *ch, void *state, const dh_req *q, dh_rsp *r) {
	dh_win *w = state; (void)ch;
	dhw_ctx c = { .offscreen = w->offscreen, .test = w->test, .is_queue = w->is_queue, .has_queue = 1, .n_screens = 1, .can_show = can_show(), .max_w = w->max_w, .max_h = w->max_h };
	int32_t st;
	switch (q->id) {
	case DH_MSG_WIN_SET: {
		dhw_set_body b;
		if (q->body_size < sizeof b) return DH_E_INVAL;
		memcpy(&b, q->body, sizeof b);
		if ((st = dhw_check_set(&b, &c))) return st;
		if (!w->offscreen) w->seam->set(w->draw, &b);
		if (b.what != DH_WSET_FRAME) return DH_OK; // title, show and hide have nothing to show offscreen
		return submit(w, &(job){ .frame = 1, .fw = b.w, .fh = b.h, .scale = b.scale_pct });
	}
	case DH_MSG_WIN_SCREEN: {
		dhw_screen_body b;
		if (q->body_size < sizeof b) return DH_E_INVAL;
		memcpy(&b, q->body, sizeof b);
		dh_screen_info_t si;
		if (!w->offscreen && c.can_show) c.n_screens = atomic_load(&cur_seam)->screens(b.index, &si);
		if ((st = dhw_check_screen(&b, &c))) return st;
		if (!w->offscreen) { memcpy(r->body + 1, &si, sizeof si); return DH_OK; }
		const dh_screen_info_t info = { 0, 0, 1440, 900, 100, 60000, 0, 0, 1440, 900 }; // one fixed screen offscreen
		memcpy(r->body + 1, &info, sizeof info);
		return DH_OK;
	}
	case DH_MSG_WIN_INJECT: {
		dhw_inject_body b;
		if (q->body_size < sizeof b) return DH_E_INVAL;
		memcpy(&b, q->body, sizeof b);
		if ((st = dhw_check_inject(&b, &c))) return st;
		if (!dhw_target_zero(&b.target)) return DH_E_UNSUPPORTED; // another process's window: W8
		return submit(w, &(job){ .ev = b.ev });
	}
	case DH_MSG_WIN_ATTACH: {
		dhw_attach_body b;
		if (q->body_size < sizeof b) return DH_E_INVAL;
		memcpy(&b, q->body, sizeof b);
		if ((st = dhw_check_attach(&b, &c))) return st;
		return DH_E_UNSUPPORTED; // W8
	}
	case DH_MSG_WIN_MENU: { // q->body is this request's own copy, no other process can change it
		const dhw_seam *s = atomic_load(&cur_seam);
		if ((st = dhw_check_menu(q->body, q->body_size, &c))) return st;
		return s->menu(w, win_event, q->body, q->body_size, &r->body[1]);
	}
	case DH_MSG_WIN_QUIT: {
		dhw_quit_body b; const dhw_seam *s = atomic_load(&cur_seam);
		if (q->body_size < sizeof b) return DH_E_INVAL;
		memcpy(&b, q->body, sizeof b);
		if (!w->is_queue || b.asking > 1) return DH_E_INVAL;
		return w->offscreen || !c.can_show ? DH_E_UNSUPPORTED : s->quit_answer(w, b.asking);
	}
	default: return DH_E_INVAL;
	}
}

static void win_close(dh_chan *ch, void *state) {
	dh_win *w = state; (void)ch;
	os_unfair_lock_lock(&w->lock);
	w->closing = 1;
	os_unfair_lock_unlock(&w->lock);
	if (w->is_queue) queue_release(w);
	const dhw_seam *s = atomic_load(&cur_seam);
	if (w->is_queue && s && s->menu_gone) s->menu_gone(w); // while w is still held: no event of the menu after this
	atomic_fetch_sub(&n_open, 1); atomic_fetch_add(&n_closing, 1);
	dispatch_source_cancel(w->timer);
	dispatch_source_cancel(w->src);
	put(w); // the channel's reference
}

static int win_stats(char *buf, size_t n) { return snprintf(buf, n, "win_open=%d win_closing=%d win_busy=%d", atomic_load(&n_open), atomic_load(&n_closing), atomic_load(&n_busy)); }

const dh_channel_ops dh_window_ops = {
	.name = "window", .first_id = DH_ID_WINDOW_FIRST, .last_id = DH_ID_WINDOW_LAST, .open_id = DH_MSG_WIN_CREATE, .destroy_id = DH_MSG_WIN_DESTROY, .big_id = DH_MSG_WIN_MENU, .big_max = DHW_MENU_MSG,
	.schema = dh_window_schema, .n_schema = DH_WINDOW_N_SCHEMA, .open = win_open, .control = win_control, .close = win_close, .stats = win_stats,
};
