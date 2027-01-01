// SPDX-License-Identifier: GPL-3.0-only
// win_test: the window kind (provider/window/dh_window.c) in one process against the stand-in core: open, every control message and its
// validation, events, presents, the doorbell and the hostile ring. Lifetime and the cycles are in win_life.c. "ok   case" or "FAIL case"; exit 1 on any FAIL.
#include "win_helpers.h"

typedef struct { const char *name; dhw_create_body b; int32_t want; } badrow;

static void test_open(void) {
	uint32_t p0 = nports(); G g;
	int32_t st = gopen(&g, 1, FOFF, 0, wb(800, 600, 1000, 700)); // 2,838,784 bytes: not a multiple of the region unit
	CHECK("open: status, handle and the rounded region size", st == DH_OK && g.handle && dhw_region_bytes(1000, 700) % DH_REGION_UNIT && g.region_bytes == dh_region_round(dhw_region_bytes(1000, 700)));
	CHECK("open: the bytes charged are the rounded size", mc_reserved() == g.region_bytes);
	CHECK("open: the region starts empty: lock, head, tail", ((g.reg->lock_g | g.reg->lock_p) == 0) && g.reg->head == 0 && g.reg->tail == 0 && g.reg->w == 0);
	mach_port_limits_t l = { 0 }; mach_msg_type_number_t cnt = MACH_PORT_LIMITS_INFO_COUNT;
	mach_port_get_attributes(T, g.pbell, MACH_PORT_LIMITS_INFO, (mach_port_info_t)&l, &cnt);
	CHECK("open: the provider's doorbell has queue limit 1", l.mpl_qlimit == 1);
	CHECK("open: the reply carries the region and the doorbell as COPY_SEND", g.disp_ok);
	CHECK("open: the window is counted", stat_of("win_open") == 1);
	mach_port_t entry = g.entry, bell = g.pbell, rx = g.rx, gb = g.gbell; mach_port_type_t ty;
	CHECK("close: dh_chan_closed comes once", gclose(&g, 0) == 0 && mc_closed() >= 1);
	CHECK("close: nothing stays charged or counted", mc_reserved() == 0 && stat_of("win_open") == 0 && stat_of("win_closing") == 0);
	CHECK("close: the region entry and the doorbell are gone", mach_port_type(T, entry, &ty) != KERN_SUCCESS && mach_port_type(T, bell, &ty) != KERN_SUCCESS);
	CHECK("close: the guest's doorbell right was released once", mach_port_type(T, gb, &ty) != KERN_SUCCESS);
	mach_port_mod_refs(T, rx, MACH_PORT_RIGHT_RECEIVE, -1);
	CHECK("open and close leave the port names as they were", nports() == p0);
}

static void test_create_refusals(void) {
	dhw_create_body ok = wb(800, 600, 1024, 768), b;
	badrow rows[12]; int n = 0;
#define ROW(nm, field, v, st) do { b = ok; field = v; rows[n++] = (badrow){ nm, b, st }; } while (0)
	ROW("max_w 0", b.desc.max_w, 0, DH_E_INVAL); ROW("max_h 4097", b.desc.max_h, 4097, DH_E_INVAL); ROW("w above max", b.desc.w, 1025, DH_E_INVAL);
	ROW("scale 49", b.desc.scale_pct, 49, DH_E_INVAL); ROW("order 3", b.desc.pixel_order, 3, DH_E_INVAL); ROW("alpha 0", b.desc.alpha, 0, DH_E_INVAL);
	ROW("style bit", b.desc.style, 0x100, DH_E_INVAL); ROW("x 1", b.desc.x, 1, DH_E_INVAL); ROW("kind 2", b.kind, 2, DH_E_INVAL);
	uint32_t p0 = nports(); int good = 1, clean = 1;
	for (int i = 0; i < n; i++) {
		G g; int32_t st = gopen(&g, 1, FOFF, 0, rows[i].b);
		if (st != rows[i].want) { good = 0; printf("  %s: got %d\n", rows[i].name, st); }
		clean &= mc_reserved() == 0 && stat_of("win_open") == 0; gclose(&g, 1);
	}
	CHECK("create: each bad field is DH_E_INVAL", good);
	CHECK("create: a refusal leaves no charge, window or port behind", clean && nports() == p0 && mc_violations() == 0);
	G g; int32_t st = gopen(&g, 1, 0, 0, wb(800, 600, 1024, 768)); gclose(&g, 1);
	CHECK("create: a window on a connection that is not offscreen is DH_E_UNSUPPORTED", st == DH_E_UNSUPPORTED);
	st = gopen(&g, 1, FOFF, DH_MODE_OFFSCREEN, wb(800, 600, 1024, 768)); int prov = st == DH_OK; gclose(&g, 1);
	G h; st = gopen(&h, 1, 0, DH_MODE_OFFSCREEN, wb(800, 600, 1024, 768)); int off = st; gclose(&h, 1);
	CHECK("create: the core decides offscreen; the kind uses conn_flags only", prov && off == DH_E_UNSUPPORTED);
	mc_set_cap(dh_region_round(dhw_region_bytes(1024, 768)) - DH_REGION_UNIT);
	st = gopen(&g, 1, FOFF, 0, wb(800, 600, 1024, 768)); gclose(&g, 1); mc_set_cap(0);
	CHECK("create: over the byte cap is DH_E_LIMIT, nothing left", st == DH_E_LIMIT && mc_reserved() == 0 && nports() == p0);
	__atomic_store_n(&standin_region_fail, 1, __ATOMIC_RELAXED);
	st = gopen(&g, 1, FOFF, 0, wb(800, 600, 1024, 768)); gclose(&g, 1);
	CHECK("create: a region the kernel refuses gives its status, nothing left", st == DH_E_PROVIDER && mc_reserved() == 0 && stat_of("win_open") == 0 && nports() == p0);
}

static void test_queue(void) {
	G a, b, c, d;
	int32_t s1 = gopen(&a, 5, FOFF, 0, qb());
	CHECK("queue: created, and only the ring and state page long", s1 == DH_OK && a.region_bytes == DH_REGION_UNIT && mc_reserved() == DH_REGION_UNIT);
	int32_t s2 = gopen(&b, 5, FOFF, 0, qb()); gclose(&b, 1);
	CHECK("queue: a second one on the connection is DH_E_INVAL", s2 == DH_E_INVAL);
	int32_t s3 = gopen(&c, 6, FOFF, 0, qb());
	CHECK("queue: another connection has its own", s3 == DH_OK); gclose(&c, 1);
	dhw_create_body dirty = qb(); dirty.desc.max_w = 1;
	int32_t s4 = gopen(&d, 7, FOFF, 0, dirty); gclose(&d, 1);
	CHECK("queue: a descriptor word that is not 0 is DH_E_INVAL", s4 == DH_E_INVAL);
	gclose(&a, 1);
	int32_t s5 = gopen(&a, 5, FOFF, 0, qb()); gclose(&a, 1);
	CHECK("queue: after close the connection can have one again", s5 == DH_OK);
	int32_t s6 = gopen(&a, 5, 0, 0, qb()); gclose(&a, 1);
	CHECK("queue: a connection that is not offscreen may have one", s6 == DH_OK);
}

static void test_control(void) {
	G w, q, q2;
	gopen(&w, 1, FOFF, 0, wb(800, 600, 1024, 768)); gopen(&q, 1, FTEST, 0, qb()); gopen(&q2, 2, 0, 0, qb());
	dhw_set_body s = { w.handle, DH_WSET_TITLE, 0, 0, 0, 0, 0, 5, { 'h', 'e', 'l', 'l', 'o' } };
	CHECK("set: a title", ctl(&w, DH_MSG_WIN_SET, &s, sizeof s) == DH_OK);
	s.title[0] = 0xC0; s.title[1] = 0x80; s.title_len = 2;
	CHECK("set: an overlong UTF-8 title is refused", ctl(&w, DH_MSG_WIN_SET, &s, sizeof s) == DH_E_INVAL);
	s.title_len = 513; CHECK("set: a title of 513 bytes is refused", ctl(&w, DH_MSG_WIN_SET, &s, sizeof s) == DH_E_INVAL);
	s = (dhw_set_body){ .handle = w.handle, .what = DH_WSET_SHOW }; int sh = ctl(&w, DH_MSG_WIN_SET, &s, sizeof s); s.what = DH_WSET_HIDE;
	CHECK("set: show and hide", sh == DH_OK && ctl(&w, DH_MSG_WIN_SET, &s, sizeof s) == DH_OK);
	s.what = 9; CHECK("set: an unknown what is refused", ctl(&w, DH_MSG_WIN_SET, &s, sizeof s) == DH_E_INVAL);
	CHECK("set: a frame above the maximum is refused", set_frame(&w, 1025, 100) == DH_E_INVAL);
	s = (dhw_set_body){ .handle = q.handle, .what = DH_WSET_SHOW }; CHECK("set: on a queue handle is refused", ctl(&q, DH_MSG_WIN_SET, &s, sizeof s) == DH_E_INVAL);
	dhw_screen_body sc = { q.handle, 0 }; dh_rsp r; int32_t st = ctl_r(&q, DH_MSG_WIN_SCREEN, &sc, sizeof sc, &r);
	dh_screen_info_t info; memcpy(&info, r.body + 1, sizeof info);
	CHECK("screen: the fixed offscreen screen", st == DH_OK && info.w == 1440 && info.h == 900 && info.scale_pct == 100 && info.refresh_mhz == 60000 && info.vis_w == 1440 && info.vis_h == 900 && info.x == 0 && info.vis_x == 0);
	sc.index = 1; CHECK("screen: index 1 is refused", ctl(&q, DH_MSG_WIN_SCREEN, &sc, sizeof sc) == DH_E_INVAL);
	sc = (dhw_screen_body){ w.handle, 0 }; CHECK("screen: a window handle is refused", ctl(&w, DH_MSG_WIN_SCREEN, &sc, sizeof sc) == DH_E_INVAL);
	sc = (dhw_screen_body){ q2.handle, 0 }; CHECK("screen: on a connection that is not offscreen is DH_E_UNSUPPORTED", ctl(&q2, DH_MSG_WIN_SCREEN, &sc, sizeof sc) == DH_E_UNSUPPORTED);
	int good = 1;
	for (uint32_t t = 0; t <= 19; t++) {
		int32_t on_w = inject(&w, ev(t, t == DH_EV_KEY_DOWN || t == DH_EV_KEY_UP ? 0 : 1, t == DH_EV_KEY_DOWN || t == DH_EV_KEY_UP ? 0 : 1, 100)), on_q = inject(&q, ev(t, 1, 1, 100));
		int wok = (t >= 1 && t <= 12 && t != 10) || t == DH_EV_MOVE, qok = t == 10 || t == 13 || t == DH_EV_MENU || t == DH_EV_QUIT;
		if ((on_w == DH_OK) != wok || (on_q == DH_OK) != qok || (!wok && on_w != DH_E_INVAL) || (!qok && on_q != DH_E_INVAL)) { good = 0; printf("  type %u: window %d queue %d\n", t, on_w, on_q); }
	}
	CHECK("inject: window types 1-9, 11, 12, 16 and queue types 10, 13, 17, 18 only; PRESENT_DONE cannot be forged", good);
	dh_event e2[32]; int got = read_events(&w, e2, 11, 30000);
	CHECK("inject: exactly the accepted events come, in order", got == 11 && e2[0].type == 1 && e2[8].type == 9 && e2[9].type == 11 && e2[10].type == 12);
	dh_test_target tg = { 1, 0, 3 };
	CHECK("inject: a target from a connection that is not DH_TEST is DH_E_INVAL", inject_t(&q2, tg, ev(10, 0, 0, 0)) == DH_E_INVAL);
	CHECK("inject: a target from a window handle is DH_E_INVAL", inject_t(&w, tg, ev(3, 0, 0, 0)) == DH_E_INVAL);
	CHECK("inject: a target for another process is DH_E_UNSUPPORTED for now", inject_t(&q, tg, ev(3, 0, 0, 0)) == DH_E_UNSUPPORTED);
	dhw_attach_body at = { q.handle, { 1, 0, 3 } };
	CHECK("attach: DH_E_UNSUPPORTED for now, after the checks", ctl(&q, DH_MSG_WIN_ATTACH, &at, sizeof at) == DH_E_UNSUPPORTED);
	at.target.win = 0; CHECK("attach: win 0 is refused", ctl(&q, DH_MSG_WIN_ATTACH, &at, sizeof at) == DH_E_INVAL);
	at = (dhw_attach_body){ q2.handle, { 1, 0, 3 } }; CHECK("attach: without DH_TEST is refused", ctl(&q2, DH_MSG_WIN_ATTACH, &at, sizeof at) == DH_E_INVAL);
	CHECK("a short body is refused for every message", ctl(&w, DH_MSG_WIN_SET, &s, 4) == DH_E_INVAL && ctl(&q, DH_MSG_WIN_SCREEN, &sc, 4) == DH_E_INVAL && ctl(&w, DH_MSG_WIN_INJECT, &s, 8) == DH_E_INVAL && ctl(&q, DH_MSG_WIN_ATTACH, &at, 8) == DH_E_INVAL);
	CHECK("an unknown id is refused", ctl(&w, DH_MSG_WIN_ATTACH + 5, &s, sizeof s) == DH_E_INVAL);
	gclose(&w, 1); gclose(&q, 1); gclose(&q2, 1);
}

static void test_events(void) {
	G w; gopen(&w, 1, FOFF, 0, wb(800, 600, 1024, 768));
	dh_event out[8];
	inject(&w, ev(DH_EV_KEY_UP, 0, 0, 1)); int32_t bw = dh_bell_wait(w.rx, 30000 * 1000u); uint32_t d1 = 0;
	CHECK("events: an event rings the guest's doorbell", bw == DH_OK && dh_ring_pop(&w.ring, out, 1, &d1) == DH_OK && d1 == 1);
	dh_bell_ring(w.pbell);
	inject(&w, ev(DH_EV_MOUSE_MOVE, 5000, -3, 0)); int n = read_events(&w, out, 1, 30000);
	CHECK("events: a pointer position is clamped to the told size", n == 1 && out[0].x == 799 && out[0].y == 0);
	set_frame(&w, 100, 100); inject(&w, ev(DH_EV_MOUSE_MOVE, 5000, 5000, 0)); n = read_events(&w, out, 1, 30000);
	CHECK("events: a FRAME changes the clamp for later events", n == 1 && out[0].x == 99 && out[0].y == 99);
	inject(&w, ev(DH_EV_RESIZE, 640, 480, 150)); n = read_events(&w, out, 1, 30000);
	CHECK("events: a RESIZE is told with its size and scale", n == 1 && out[0].type == DH_EV_RESIZE && out[0].x == 640 && out[0].y == 480 && out[0].code == 150);
	CHECK("events: a RESIZE above the maximum is refused", inject(&w, ev(DH_EV_RESIZE, 2000, 480, 150)) == DH_E_INVAL);
	gclose(&w, 1);
	G q; gopen(&q, 1, FOFF, 0, qb()); inject(&q, ev(DH_EV_SCREEN_CHANGED, 0, 0, 1)); n = read_events(&q, out, 1, 30000);
	CHECK("events: the queue gets a screen change", n == 1 && out[0].type == DH_EV_SCREEN_CHANGED && out[0].code == 1);
	gclose(&q, 1);
}

static int bell_empty(void *a) { mach_port_status_t s; mach_msg_type_number_t c = MACH_PORT_RECEIVE_STATUS_COUNT; mach_port_get_attributes(T, *(mach_port_t *)a, MACH_PORT_RECEIVE_STATUS, (mach_port_info_t)&s, &c); return s.mps_msgcount == 0; }
static int reads_done(dh_event *e, int n, uint32_t code) { for (int i = 0; i < n; i++) if (e[i].type == DH_EV_PRESENT_DONE && e[i].code == code) return 1; return 0; }

static void test_present(void) {
	G w; gopen(&w, 1, FOFF, 0, wb(64, 64, 64, 64)); dh_event out[16];
	present(&w, 32, 32, 1); int n = read_events(&w, out, 1, 30000);
	CHECK("present: a present with notify gets its present-done, x is 0", n == 1 && out[0].type == DH_EV_PRESENT_DONE && out[0].code == 1 && out[0].x == 0);
	CHECK("present: the provider's bell is empty again after it ran", wait_until(bell_empty, &w.pbell, 10000));
	for (int i = 0; i < 5; i++) present(&w, 32, 32, 1);
	int seen = 0; n = 0; uint64_t end = now_ms() + 30000;
	while (!seen && now_ms() < end) { int m = read_events(&w, out, 16, 200); seen = reads_done(out, m, 6); n += m; }
	CHECK("present: the newest count always arrives", seen);
	// A size the guest may not write: the box is taken, no report, the provider goes on.
	w.reg->lock_g = 1; w.reg->w = 9999; w.reg->h = 10; w.reg->scale_pct = 100; w.reg->present_count = 7; w.reg->notify = 1; w.reg->x1 = 5; w.reg->y1 = 5; w.reg->lock_g = 0;
	dh_bell_ring(w.pbell);
	wait_until(bell_empty, &w.pbell, 10000); // the handler took the message, and what it does runs to its end before the next job
	inject(&w, ev(DH_EV_KEY_DOWN, 90, 0, 1)); // the marker
	int bad_done = 0, marked = 0; end = now_ms() + 30000;
	while (!marked && now_ms() < end) { int m = read_events(&w, out, 16, 200); bad_done |= reads_done(out, m, 7); for (int i = 0; i < m; i++) marked |= out[i].type == DH_EV_KEY_DOWN && out[i].code == 90; }
	present(&w, 16, 16, 1); seen = 0; end = now_ms() + 30000;
	while (!seen && now_ms() < end) { int m = read_events(&w, out, 16, 200); seen = reads_done(out, m, 8); bad_done |= reads_done(out, m, 7); }
	CHECK("present: a frame with a size past the maximum is skipped, the next one is done", seen && !bad_done);
	// Junk in the doorbell: any message ends the wait and is destroyed unread.
	struct { mach_msg_header_t h; char pad[1000]; } junk = { { MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), sizeof junk, w.pbell, MACH_PORT_NULL, 0, 0x7777 }, { 0 } };
	mach_msg(&junk.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof junk, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
	CHECK("doorbell: a message too large is taken out of the port", wait_until(bell_empty, &w.pbell, 10000));
	mach_msg_header_t small = { MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), sizeof small, w.pbell, MACH_PORT_NULL, 0, 0x7778 };
	mach_msg(&small, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof small, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
	CHECK("doorbell: a message with another id is taken out too", wait_until(bell_empty, &w.pbell, 10000));
	present(&w, 16, 16, 1); seen = 0; end = now_ms() + 30000;
	while (!seen && now_ms() < end) { int m = read_events(&w, out, 16, 200); seen = reads_done(out, m, 9); }
	CHECK("doorbell: a real ring after the junk still works", seen);
	// Someone else holds the lock and lets go without a doorbell: the retry finds the frame.
	int busy0 = stat_of("win_busy");
	w.reg->lock_g = 1; w.reg->w = 16; w.reg->h = 16; w.reg->scale_pct = 100; w.reg->present_count = 20; w.reg->notify = 1; dh_bell_ring(w.pbell);
	uint64_t t0 = now_ms(); while (stat_of("win_busy") == busy0 && now_ms() < t0 + 30000) usleep(500);
	CHECK("lock: the provider found the lock held", stat_of("win_busy") > busy0);
	w.reg->lock_g = 0; seen = 0; end = now_ms() + 30000;
	while (!seen && now_ms() < end) { int m = read_events(&w, out, 16, 200); seen = reads_done(out, m, 20); }
	CHECK("lock: released with no doorbell, present-done still arrives", seen);
	gclose(&w, 1);
}

static void test_hostile_ring(void) {
	G w; gopen(&w, 1, FOFF, 0, wb(64, 64, 64, 64)); int d0 = mc_disconnects();
	w.reg->tail = 99999; inject(&w, ev(DH_EV_KEY_DOWN, 1, 1, 1)); inject(&w, ev(DH_EV_KEY_DOWN, 1, 1, 2));
	uint64_t end = now_ms() + 30000; while (mc_disconnects() == d0 && now_ms() < end) usleep(500);
	int32_t why = mc_reason();
	CHECK("ring: a tail past the head ends the connection, once", mc_disconnects() == d0 + 1 && why == DHW_DISC_BAD_RING_TAIL);
	inject(&w, ev(DH_EV_KEY_DOWN, 1, 1, 3)); usleep(20000);
	CHECK("ring: no second disconnect", mc_disconnects() == d0 + 1);
	gclose(&w, 1);
	gopen(&w, 1, FOFF, 0, wb(64, 64, 64, 64)); d0 = mc_disconnects();
	for (int i = 0; i < 256 + 4096; i++) inject(&w, ev(DH_EV_KEY_DOWN, i, 0, 0));
	usleep(50000); int early = mc_disconnects() - d0;
	inject(&w, ev(DH_EV_KEY_DOWN, 0, 0, 0));
	end = now_ms() + 30000; while (mc_disconnects() == d0 && now_ms() < end) usleep(500);
	why = mc_reason();
	CHECK("ring: the 4,097th waiting event ends the connection, the 4,096th does not", early == 0 && mc_disconnects() == d0 + 1 && why == DHW_DISC_QUEUE_OVERFLOW);
	gclose(&w, 1);
	CHECK("no rule of dh_channel.h was broken", mc_violations() == 0);
}

static int head_ge(void *a) { G *g = a; return __atomic_load_n(&g->reg->head, __ATOMIC_ACQUIRE) >= 1; }
static int head_ge3(void *a) { G *g = a; return __atomic_load_n(&g->reg->head, __ATOMIC_ACQUIRE) >= 3; }
static int32_t set_frame_s(G *g, uint32_t w, uint32_t h, uint32_t scale) { dhw_set_body b = { g->handle, DH_WSET_FRAME, 0, 0, w, h, scale, 0, { 0 } }; return ctl(g, DH_MSG_WIN_SET, &b, sizeof b); }
// SET FRAME and the RESIZE that may follow it (dhq_frame_set), with ring_unread computed from the ring.
static void test_frame_set(void) {
	G w; dh_event out[4]; int n;
	gopen(&w, 1, FOFF, 0, wb(800, 600, 1024, 768));
	set_frame_s(&w, 400, 300, 100); inject(&w, ev(DH_EV_KEY_DOWN, 65, 0, 1)); n = read_events(&w, out, 1, 30000);
	CHECK("frame: the size and scale asked for, with nothing unread, ask for no RESIZE", n == 1 && out[0].type == DH_EV_KEY_DOWN);
	set_frame_s(&w, 400, 300, 150); n = read_events(&w, out, 1, 30000);
	CHECK("frame: a scale other than the told one queues a RESIZE with the told scale", n == 1 && out[0].type == DH_EV_RESIZE && out[0].x == 400 && out[0].y == 300 && out[0].code == 100);
	gclose(&w, 1);
	gopen(&w, 1, FOFF, 0, wb(800, 600, 1024, 768));
	inject(&w, ev(DH_EV_RESIZE, 640, 480, 100)); wait_until(head_ge, &w, 30000); // in the ring, and the guest has not read it
	set_frame_s(&w, 640, 480, 100); inject(&w, ev(DH_EV_KEY_DOWN, 67, 0, 1)); // the jobs run in order: the key is the marker
	wait_until(head_ge3, &w, 30000); n = read_events(&w, out, 3, 30000);
	CHECK("frame: a RESIZE that is still unread in the ring queues another", n == 3 && out[0].type == DH_EV_RESIZE && out[1].type == DH_EV_RESIZE && out[1].x == 640 && out[2].type == DH_EV_KEY_DOWN);
	n = read_events(&w, out, 3, 30000); // the guest drains the ring
	gclose(&w, 1);
	gopen(&w, 1, FOFF, 0, wb(800, 600, 1024, 768));
	inject(&w, ev(DH_EV_RESIZE, 640, 480, 100)); n = read_events(&w, out, 1, 30000); // the RESIZE is the newest event, and the guest has read up to it
	set_frame_s(&w, 640, 480, 100); inject(&w, ev(DH_EV_KEY_DOWN, 66, 0, 1)); n += read_events(&w, out + 1, 1, 30000);
	CHECK("frame: once the guest has read it, none", n == 2 && out[0].type == DH_EV_RESIZE && out[1].type == DH_EV_KEY_DOWN);
	gclose(&w, 1);
	gopen(&w, 1, FOFF, 0, wb(800, 600, 1024, 768));
	inject(&w, ev(DH_EV_RESIZE, 640, 480, 100)); n = read_events(&w, out, 1, 30000);
	inject(&w, ev(DH_EV_KEY_DOWN, 66, 0, 1)); n += read_events(&w, out + 1, 1, 30000); // the provider has seen the guest's tail pass the RESIZE, and nobody has asked yet
	int d0 = mc_disconnects();
	w.reg->tail = 0x7fff0000u; // a tail that breaks the ring's rules counts as unread
	set_frame_s(&w, 640, 480, 100);
	uint64_t end = now_ms() + 30000; while (mc_disconnects() == d0 && now_ms() < end) usleep(500);
	CHECK("frame: a hostile tail counts as unread, so a RESIZE is queued and the flush ends the connection", mc_disconnects() == d0 + 1);
	gclose(&w, 1);
}

// A doorbell the provider must never ring: a port of our own process, and one of each kind of kernel object. The open answers DH_E_INVAL,
// the core destroys the rights of the request (our mock does the same), no window is counted and the provider goes on.
static void test_bell_refusals(void) {
	for (int k = 0; k < DH_HOSTILE_KINDS; k++) mach_port_deallocate(T, dh_hostile_port(k)); // the names of the kernel objects that the process keeps exist from now on
	uint32_t n0 = nports(); portcount ro0 = ports_ro();
	for (int k = -1; k < DH_HOSTILE_KINDS; k++) {
		mach_port_t p = MACH_PORT_NULL; char nm[96];
		if (k < 0) { mach_port_allocate(T, MACH_PORT_RIGHT_RECEIVE, &p); mach_port_insert_right(T, p, p, MACH_MSG_TYPE_MAKE_SEND); }
		else p = dh_hostile_port(k);
		snprintf(nm, sizeof nm, "bell: a %s as the doorbell is refused, and nothing is counted or left over", k < 0 ? "port of our own" : k == 0 ? "memory entry" : k == 1 ? "semaphore" : k == 2 ? "host port" : k == 3 ? "task name port" : "clock");
		if (!p) { CHECK(nm, 0); continue; }
		dh_chan *ch = mc_new(&dh_window_ops, 1, FOFF, 0); dhw_create_body b = wb(64, 48, 64, 48); dh_rsp r;
		int32_t st = mc_open(ch, &b, sizeof b, &p, 1, &r);
		if (k < 0) mach_port_mod_refs(T, p, MACH_PORT_RIGHT_RECEIVE, -1); // the mock released the send right, the receive right was ours
		CHECK(nm, st == DH_E_INVAL && stat_of("win_open") == 0 && mc_violations() == 0);
	}
	CHECK("bell: the six refusals leave no port name behind, but for the per-thread names of a dispatch worker", nports() == n0 && ro_ok(ro0));
}

int main(void) {
	{ G g; gopen(&g, 1, FOFF, 0, wb(8, 8, 8, 8)); inject(&g, ev(DH_EV_KEY_DOWN, 0, 0, 0)); gclose(&g, 1); } // the first window makes libdispatch's own ports
	test_open(); test_create_refusals(); test_queue(); test_control(); test_events(); test_frame_set(); test_bell_refusals(); test_present(); test_hostile_ring();
	fails += win_proc_finish(); // the helper process of gopen must have ended with exit 0
	return fails ? 1 : 0;
}
