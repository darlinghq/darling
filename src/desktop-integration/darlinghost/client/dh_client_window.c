// SPDX-License-Identifier: GPL-3.0-only
// dh_client_window: the client side of the window channel (dh_window_proto.h). One file of the guest library and of the host archive,
// written like the other kinds' client files: a request through dh_call, then dh_cchan_add. The state of a channel (wst) is the record's
// kind pointer and is freed by the record, once, after the last call has left. Every call is bracketed by dh_cchan_enter and dh_cchan_leave.
// Win 0 is the connection queue: a ring and a doorbell without pixels. It is opened by the first call that needs it, under qmu, and is registered
// as channel 0 although the provider's handle for it is not 0 (wst.handle). The provider's region is the record's internal region 1.
#include "darlinghost.h"
#include "dh_bell.h"
#include "dh_client_call.h"
#include "dh_client_chan.h"
#include "dh_ring.h"
#include "dh_menu_proto.h"
#include "dh_window_proto.h"
#include <pthread.h>
#include <sched.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct wst {
	uint32_t handle, is_queue, max_w, max_h; // handle: the provider's
	pthread_mutex_t rmu;                      // the ring object: one reader at a time is the contract, this makes a second one memory-safe
	pthread_mutex_t pmu;                      // one present at a time per window: the region's two-word lock has one holder per word
	dh_ring ring;
} wst;
static void wst_free(void *p) { wst *s = p; pthread_mutex_destroy(&s->rmu); pthread_mutex_destroy(&s->pmu); free(s); }
// One lock per stripe of connections for the first open of the queue: that call can wait for the provider for up to 10 s, and a provider that stands
// still on one connection must not hold up another. Two connections on one stripe still share a lock.
#define QSTRIPES 64
static pthread_mutex_t qmu[QSTRIPES] = { [0 ... QSTRIPES - 1] = PTHREAD_MUTEX_INITIALIZER };
// The child of a fork has no connection: the stripe locks that another thread of the parent held are set back. Only this, and it never calls the client.
static void qmu_reset(void) { for (int i = 0; i < QSTRIPES; i++) pthread_mutex_init(&qmu[i], NULL); }
#ifdef DH_TEST_QLOCK
void dh_test_qlock(int hold) { for (int i = 0; i < QSTRIPES; i++) hold ? pthread_mutex_lock(&qmu[i]) : pthread_mutex_unlock(&qmu[i]); } // test only
#endif

static int32_t destroy_remote(uint32_t conn, uint32_t handle)
{
	dhw_msg_destroy q; dh_reply_buf m;
	memset(&q, 0, sizeof q);
	q.h.msgh_size = sizeof q; q.h.msgh_id = DH_MSG_WIN_DESTROY; q.body.handle = handle;
	return dh_call(conn, &q.h, sizeof(dhw_msg_status_reply), 0, &m);
}

// The ring of a new record, on the provider's region. Checked with the record entered, so the mapping is there.
static int32_t ring_init(uint32_t conn, uint32_t ch, wst *s)
{
	uint64_t a; int32_t r;
	dh_cchan *c = dh_cchan_enter(conn, ch, DH_CK_WINDOW);
	if (!c) return DH_E_HANDLE;
	if ((r = dh_cchan_region(c, 1, &a)) == DH_OK) {
		dhw_region *g = (dhw_region *)(uintptr_t)a;
		r = dh_ring_init(&s->ring, DH_RING_CONSUMER, &g->head, &g->tail, g->events, DHW_RING_N, sizeof(dh_event));
	}
	dh_cchan_leave(c);
	return r;
}

// CREATE of a window (d) or of the connection queue (d NULL). *out is the provider's handle. Nothing is left behind on an error.
static int32_t open_chan(uint32_t conn, uint32_t kind, const dh_window_desc *d, uint32_t *out)
{
	dh_window_desc z; dh_reply_buf m; dhw_msg_create q;
	mach_port_t rx, tx, nul = MACH_PORT_NULL;
	memset(&z, 0, sizeof z); memset(&q, 0, sizeof q);
	if (!d) d = &z;
	// What the provider promised: its size rounded to the region unit, which is the size of the queue's region (DHW_OFF_PIXELS).
	uint64_t want = kind == DHW_KIND_QUEUE ? DHW_OFF_PIXELS : dhw_region_bytes(d->max_w, d->max_h);
	want = (want + DHW_OFF_PIXELS - 1) / DHW_OFF_PIXELS * DHW_OFF_PIXELS;
	int32_t r = dh_cchan_bell_new(&rx, &tx);
	if (r) return r;
	q.h.msgh_bits = MACH_MSGH_BITS_COMPLEX; q.h.msgh_size = sizeof q; q.h.msgh_id = DH_MSG_WIN_CREATE; q.b.msgh_descriptor_count = 1;
	q.doorbell = (mach_msg_port_descriptor_t){ .name = tx, .disposition = MACH_MSG_TYPE_MOVE_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	q.body.kind = kind; q.body.desc = *d;
	r = dh_call(conn, &q.h, sizeof(dhw_msg_create_reply), 2, &m); // tx is used up, whatever happens
	if (r) { dh_cchan_bell_free(&rx, &nul); return r; }
	uint32_t body[3];
	memcpy(body, dh_reply_body(&m, 2), sizeof body); // read once: status, handle, size
	uint32_t handle = body[1], ch = kind == DHW_KIND_QUEUE ? 0 : handle;
	mach_port_t entry = dh_reply_port(&m, 0), pbell = dh_reply_port(&m, 1);
	wst *s = NULL;
	r = DH_E_PROVIDER;
	// A handle that is already ours is a lie: refuse it, and do not destroy the window that really has that handle.
	dh_cchan *x = handle ? dh_cchan_enter(conn, ch, DH_CK_WINDOW) : NULL;
	int dup = x != NULL;
	if (x) dh_cchan_leave(x);
	if (!dup && handle && body[2] == want && MACH_PORT_VALID(entry) && MACH_PORT_VALID(pbell) && (s = calloc(1, sizeof *s))) {
		s->handle = handle; s->is_queue = kind == DHW_KIND_QUEUE; s->max_w = d->max_w; s->max_h = d->max_h;
		pthread_mutex_init(&s->rmu, NULL); pthread_mutex_init(&s->pmu, NULL);
		dh_cregion_desc reg = { 1, entry, (uint32_t)want, DH_MAP_READ | DH_MAP_WRITE, 1 };
		mach_port_t brx[DH_CCHAN_BELLS] = { rx, MACH_PORT_NULL }, btx[DH_CCHAN_BELLS] = { pbell, MACH_PORT_NULL };
		r = dh_cchan_add(conn, ch, DH_CK_WINDOW, &reg, 1, brx, btx, s, wst_free); // takes every right and s, also when it fails
		if (r == DH_OK && (r = ring_init(conn, ch, s))) dh_cchan_remove(conn, ch);
		if (r == DH_OK) { *out = handle; return DH_OK; }
		if (r != DH_E_HANDLE) r = DH_E_PROVIDER;
	} else {
		free(s);
		if (MACH_PORT_VALID(entry)) mach_port_deallocate(mach_task_self(), entry);
		if (MACH_PORT_VALID(pbell)) mach_port_deallocate(mach_task_self(), pbell);
		dh_cchan_bell_free(&rx, &nul);
	}
	if (handle && !dup) destroy_remote(conn, handle);
	return r;
}

// The record of win, or of the queue for win 0, which this call opens if it is the first. NULL: *err says why.
static dh_cchan *enter_win(uint32_t conn, uint32_t win, int32_t *err)
{
	uint32_t h;
	dh_cchan *c = dh_cchan_enter(conn, win, DH_CK_WINDOW);
	*err = c ? DH_OK : DH_E_HANDLE;
	if (c || win) return c;
	pthread_mutex_t *qm = &qmu[conn % QSTRIPES];
	if (dh_fork_hook(qmu_reset)) { *err = DH_E_LIMIT; return NULL; } // before the lock, every time: a fork after the lock but before this would leave the child a locked stripe
	pthread_mutex_lock(qm); // two threads that are first: one opens, the other finds it
	if (!(c = dh_cchan_enter(conn, 0, DH_CK_WINDOW))) {
		*err = open_chan(conn, DHW_KIND_QUEUE, NULL, &h);
		if (!*err && !(c = dh_cchan_enter(conn, 0, DH_CK_WINDOW))) *err = DH_E_HANDLE;
	}
	pthread_mutex_unlock(qm);
	if (c) *err = DH_OK;
	return c;
}

// One request with a reply of rsize bytes and no rights. A DISCONNECTED that is only our own close of the channel is a HANDLE.
static int32_t ctl(uint32_t conn, dh_cchan *c, mach_msg_header_t *q, uint32_t size, uint32_t rsize, dh_reply_buf *m)
{
	q->msgh_size = size;
	int32_t r = dh_call(conn, q, rsize, 0, m);
	return r == DH_E_DISCONNECTED && dh_cchan_closing(c) ? DH_E_HANDLE : r;
}

int32_t dh_window_create(uint32_t conn, const dh_window_desc *d, uint32_t *win)
{
	if (!d || !win) return DH_E_INVAL;
	dh_window_desc dd = *d; // the caller may change it meanwhile
	dhw_create_body b = { DHW_KIND_WINDOW, dd };
	dhw_ctx cx = { .offscreen = 1 }; // whether the provider can show it is its answer
	int32_t r = dhw_check_create(&b, &cx);
	if (r == DH_OK && (r = dh_conn_check(conn, 1)) == DH_OK) r = open_chan(conn, DHW_KIND_WINDOW, &dd, win);
	return r;
}

int32_t dh_window_destroy(uint32_t conn, uint32_t win)
{
	if (!win) return DH_E_INVAL; // the queue lives as long as the connection
	dh_cchan *c = dh_cchan_enter(conn, win, DH_CK_WINDOW);
	if (!c) return DH_E_HANDLE;
	dh_cchan_leave(c);
	dh_cchan_remove(conn, win); // first: waiters wake, calls that are inside finish
	return destroy_remote(conn, win);
}

int32_t dh_window_set(uint32_t conn, uint32_t win, uint32_t what, const dh_window_desc *d, const void *utf8, uint32_t buf_bytes)
{
	dhw_msg_set q; dh_reply_buf m;
	if (!win || what < DH_WSET_TITLE || what > DH_WSET_HIDE || (what == DH_WSET_FRAME && !d)) return DH_E_INVAL;
	if (what == DH_WSET_TITLE && (buf_bytes > DHW_TITLE_MAX || (buf_bytes && !utf8))) return buf_bytes > DHW_TITLE_MAX ? DH_E_TOO_BIG : DH_E_INVAL;
	dh_cchan *c = dh_cchan_enter(conn, win, DH_CK_WINDOW);
	if (!c) return DH_E_HANDLE;
	const wst *s = dh_cchan_kind(c);
	memset(&q, 0, sizeof q);
	q.h.msgh_id = DH_MSG_WIN_SET; q.body.handle = s->handle; q.body.what = what;
	if (what == DH_WSET_FRAME) {
		dh_window_desc dd = *d;
		q.body.x = dd.x; q.body.y = dd.y; q.body.w = dd.w; q.body.h = dd.h; q.body.scale_pct = dd.scale_pct;
	} else if (what == DH_WSET_TITLE) { memcpy(q.body.title, utf8, buf_bytes); q.body.title_len = buf_bytes; }
	dhw_ctx cx = { .is_queue = s->is_queue, .max_w = s->max_w, .max_h = s->max_h };
	int32_t r = dhw_check_set(&q.body, &cx);
	if (r == DH_OK) r = ctl(conn, c, &q.h, sizeof q, sizeof(dhw_msg_status_reply), &m);
	dh_cchan_leave(c);
	return r;
}

int32_t dh_screen_info(uint32_t conn, uint32_t index, dh_screen_info_t *out)
{
	dhw_msg_screen q; dh_reply_buf m; int32_t r;
	if (!out) return DH_E_INVAL;
	dh_cchan *c = enter_win(conn, 0, &r);
	if (!c) return r;
	memset(&q, 0, sizeof q);
	q.h.msgh_id = DH_MSG_WIN_SCREEN; q.body.handle = ((const wst *)dh_cchan_kind(c))->handle; q.body.index = index;
	if ((r = ctl(conn, c, &q.h, sizeof q, sizeof(dhw_msg_screen_reply), &m)) == DH_OK) {
		dh_screen_info_t si;
		memcpy(&si, (const char *)dh_reply_body(&m, 0) + 4, sizeof si); // after the status
		// The screen and the area of it that a window can use: a size, a scale, and a visible area that lies in it.
		if (!si.w || !si.h || !dhw_scale_valid(si.scale_pct) || (int64_t)si.vis_x < (int64_t)si.x || (int64_t)si.vis_y < (int64_t)si.y ||
		    (int64_t)si.vis_x + si.vis_w > (int64_t)si.x + si.w || (int64_t)si.vis_y + si.vis_h > (int64_t)si.y + si.h) r = DH_E_PROVIDER;
		else *out = si;
	}
	dh_cchan_leave(c);
	return r;
}

int32_t dh_menu_set(uint32_t conn, const dh_menu_item *items, uint32_t count, const void *text, uint32_t text_len, uint32_t *serial)
{
	dh_reply_buf m; int32_t r;
	if (!serial || (count && !items) || (text_len && !text)) return DH_E_INVAL;
	if (count > DHW_MENU_ITEMS || text_len > DHW_MENU_TEXT) return DH_E_INVAL;
	uint32_t body = dhw_menu_size(count, text_len), size = (uint32_t)sizeof(mach_msg_header_t) + body;
	if (size > DHW_MENU_MSG) return DH_E_INVAL;
	dh_cchan *c = enter_win(conn, 0, &r);
	if (!c) return r;
	mach_msg_header_t *h = calloc(1, size);
	if (!h) { dh_cchan_leave(c); return DH_E_PROVIDER; }
	dhw_menu_body *b = (dhw_menu_body *)(h + 1);
	h->msgh_id = DH_MSG_WIN_MENU; b->handle = ((const wst *)dh_cchan_kind(c))->handle; b->count = count; b->text_len = text_len;
	if (count) memcpy(b + 1, items, count * sizeof *items);
	if (text_len) memcpy((char *)(b + 1) + count * sizeof *items, text, text_len);
	dhw_ctx cx = { .is_queue = 1, .can_show = 1 }; // whether the provider can show it is its answer
	if ((r = dhw_check_menu(b, body, &cx)) == DH_OK && (r = ctl(conn, c, h, size, sizeof(dhw_msg_menu_reply), &m)) == DH_OK) {
		uint32_t s; memcpy(&s, (const char *)dh_reply_body(&m, 0) + 4, sizeof s);
		if (s) *serial = s; else r = DH_E_PROVIDER;
	}
	free(h);
	dh_cchan_leave(c);
	return r;
}

int32_t dh_quit_answer(uint32_t conn, uint32_t asking)
{
	dhw_msg_quit q; dh_reply_buf m; int32_t r;
	if (asking > 1) return DH_E_INVAL;
	dh_cchan *c = enter_win(conn, 0, &r);
	if (!c) return r;
	memset(&q, 0, sizeof q);
	q.h.msgh_id = DH_MSG_WIN_QUIT; q.body.handle = ((const wst *)dh_cchan_kind(c))->handle; q.body.asking = asking;
	r = ctl(conn, c, &q.h, sizeof q, sizeof(dhw_msg_status_reply), &m);
	dh_cchan_leave(c);
	return r;
}

int32_t dh_inject_event(uint32_t conn, uint32_t win, const dh_event *ev)
{
	dhw_msg_inject q; dh_reply_buf m; int32_t r;
	if (!ev) return DH_E_INVAL;
	dh_cchan *c = enter_win(conn, win, &r);
	if (!c) return r;
	const wst *s = dh_cchan_kind(c);
	memset(&q, 0, sizeof q);
	q.h.msgh_id = DH_MSG_WIN_INJECT; q.body.handle = s->handle; q.body.ev = *ev;
	dhw_ctx cx = { .offscreen = 1, .is_queue = s->is_queue, .max_w = s->max_w, .max_h = s->max_h };
	if ((r = dhw_check_inject(&q.body, &cx)) == DH_OK) r = ctl(conn, c, &q.h, sizeof q, sizeof(dhw_msg_status_reply), &m);
	dh_cchan_leave(c);
	return r;
}

// The wait for the region lock: spin, yield, then 100 us sleeps, at most 2 s. It also ends when the channel closes, and pings the provider every 100 ms.
typedef struct { dh_cchan *c; uint32_t conn; uint64_t start, ping_at; } lockwait;
static int32_t lock_pause(uint32_t n, void *p)
{
	lockwait *x = p;
	if (dh_cchan_closing(x->c)) return DH_E_HANDLE;
	if (n < 64) return DH_OK;
	if (n < 128) { sched_yield(); return DH_OK; }
	uint64_t t = dh_bell_now_ns();
	if (t - x->start >= 2000000000ull) return DH_E_TIMEOUT;
	if (t >= x->ping_at) { x->ping_at = t + 100000000ull; int32_t r = dh_conn_check(x->conn, 1); if (r) return r; }
	struct timespec ts = { 0, 100000 };
	nanosleep(&ts, NULL);
	return DH_OK;
}

// The window's present mutex, taken by trying: a thread that waits ends with DH_E_HANDLE when the window closes, with DH_E_TIMEOUT after 2 s.
static int32_t present_lock(wst *s, dh_cchan *c, uint32_t conn)
{
	lockwait x = { c, conn, dh_bell_now_ns(), 0 };
	x.ping_at = x.start + 100000000ull;
	for (uint32_t n = 0;; n++) {
		if (!pthread_mutex_trylock(&s->pmu)) return DH_OK;
		int32_t r = lock_pause(n, &x);
		if (r) return r;
	}
}

int32_t dh_present(uint32_t conn, uint32_t win, const dh_present_desc *pd, const void *pixels, uint32_t buf_bytes, const dh_rect *rects, uint32_t n_rects)
{
	if (!pd || !pixels || !win) return DH_E_INVAL;
	if (!rects && n_rects) return DH_E_INVAL;
	if (n_rects > DH_MAX_RECTS) return DH_E_LIMIT;
	dh_cchan *c = dh_cchan_enter(conn, win, DH_CK_WINDOW);
	if (!c) return DH_E_HANDLE;
	wst *s = dh_cchan_kind(c);
	dh_present_desc d = *pd; // one read: the flags here and the sizes in dhw_publish are the same values
	uint64_t a;
	int32_t r = d.flags & ~DH_PRESENT_NOTIFY ? DH_E_INVAL : dh_conn_check(conn, 1);
	if (r == DH_OK && (r = dh_cchan_region(c, 1, &a)) == DH_OK && (r = present_lock(s, c, conn)) == DH_OK) {
		lockwait x = { c, conn, dh_bell_now_ns(), 0 };
		dhw_wait wt = { 0xFFFFFFFFu, lock_pause, &x };
		x.ping_at = x.start + 100000000ull;
		r = dhw_publish((dhw_region *)(uintptr_t)a, s->max_w, s->max_h, &d, pixels, buf_bytes, rects, n_rects, d.flags & DH_PRESENT_NOTIFY, &wt);
		pthread_mutex_unlock(&s->pmu);
		if (r == DH_OK) dh_cchan_ring(c, 0); // after the unlock; a dead provider shows at the next call
	}
	dh_cchan_leave(c);
	return r;
}

// What a window or the queue may deliver, and the values of the fields that a provider could get wrong; the text of key events is in darlinghost.h.
// 0: drop the event.
static int sane(wst *s, dh_event *e)
{
	uint32_t t = e->type;
	if (s->is_queue ? !dhw_type_for_queue(t) : !(dhw_type_for_window(t) || t == DH_EV_PRESENT_DONE)) return 0;
	e->flags &= DH_EVF_REPEAT | DH_EVF_INSIDE;
	e->mods &= DH_MOD_SHIFT | DH_MOD_CTRL | DH_MOD_ALT | DH_MOD_CMD | DH_MOD_CAPS;
	if (t == DH_EV_KEY_DOWN) {
		if (e->x && !dhw_scalar_ok((uint32_t)e->x)) e->x = 0;
		if (e->y && !dhw_scalar_ok((uint32_t)e->y)) e->y = 0;
		if (e->code >= 54 && e->code <= 63) { e->x = e->y = 0; e->flags &= ~DH_EVF_REPEAT; }
	} else if (t == DH_EV_KEY_UP) e->x = e->y = 0;
	else if (t == DH_EV_TEXT && !dhw_scalar_ok(e->code)) e->code = 0;
	else if (t == DH_EV_RESIZE) {
		if (e->x < 1 || (uint32_t)e->x > s->max_w || e->y < 1 || (uint32_t)e->y > s->max_h || !dhw_scale_valid(e->code)) return 0;
	} else if (t >= DH_EV_MOUSE_MOVE && t <= DH_EV_SCROLL) {
		// The provider clamps to the current size, which DH_WSET_FRAME changes without a RESIZE: the client only keeps absurd positions out, within the
		// largest size the window can have. A button is 0 to 31.
		if (t == DH_EV_MOUSE_MOVE) e->code = 0;
		else if (t == DH_EV_SCROLL ? e->code == 0 : e->code > 31) return 0;
		int32_t mx = (int32_t)(s->max_w - 1), my = (int32_t)(s->max_h - 1);
		e->x = e->x < 0 ? 0 : e->x > mx ? mx : e->x;
		e->y = e->y < 0 ? 0 : e->y > my ? my : e->y;
	} else if (t == DH_EV_MOVE) {
		if (!dhw_coord_ok(e->x) || !dhw_coord_ok(e->y)) return 0;
	} else if (t == DH_EV_FOCUS && e->code > 1) return 0;
	return 1;
}

// One record out of the ring. 1: taken, 2: taken and dropped, 0: none, below 0: the provider broke the ring's rules, which stays so.
static int32_t pop_event(wst *s, dh_event *e)
{
	uint32_t n = 0;
	pthread_mutex_lock(&s->rmu);
	int32_t r = dh_ring_pop(&s->ring, e, 1, &n);
	int32_t k = r ? DH_E_PROVIDER : n ? (sane(s, e) ? 1 : 2) : 0;
	pthread_mutex_unlock(&s->rmu);
	return k;
}

// The ring is broken (the provider broke its rules) or too many events were dropped: DH_E_PROVIDER, unless the provider is gone or ended the connection, which a
// program that reconnects on those statuses must still learn.
static int32_t broken(uint32_t conn) { int32_t g = dh_conn_check(conn, 1); return g ? g : DH_E_PROVIDER; }

int32_t dh_next_event(uint32_t conn, uint32_t win, dh_event *ev, uint32_t timeout_us)
{
	int32_t r;
	if (!ev) return DH_E_INVAL;
	dh_cchan *c = enter_win(conn, win, &r);
	if (!c) return r;
	wst *s = dh_cchan_kind(c);
	uint64_t end = timeout_us == DH_WAIT_FOREVER ? 0 : dh_bell_now_ns() + (uint64_t)timeout_us * 1000;
	for (uint32_t dropped = 0;;) {
		dh_event e;
		if ((r = pop_event(s, &e)) > 0) {
			dh_cchan_ring(c, 0); // after every release of ring space, so a provider with events waiting learns of it
			if (r == 2) { if (++dropped > 4 * DHW_RING_N) { r = broken(conn); break; } continue; }
			*ev = e; r = DH_OK; break;
		}
		if (r < 0) { r = broken(conn); break; }
		if (dh_cchan_closing(c)) { r = DH_E_HANDLE; break; }
		uint64_t t = end ? dh_bell_now_ns() : 0;
		// ANY message ends the wait, so DH_OK only says: look again
		r = dh_cchan_wait(c, 0, !end ? DH_WAIT_FOREVER : t >= end ? 0 : (uint32_t)((end - t + 999) / 1000));
		if (r == DH_E_TIMEOUT && end && dh_bell_now_ns() < end) r = DH_OK;
		if (r == DH_E_TIMEOUT) { // the last look, after the last wait
			int32_t k = pop_event(s, &e);
			if (k == 1) { dh_cchan_ring(c, 0); *ev = e; r = DH_OK; }
			else if (k < 0) r = broken(conn);
			break;
		}
		if (r != DH_OK) break;
	}
	dh_cchan_leave(c);
	return r;
}
