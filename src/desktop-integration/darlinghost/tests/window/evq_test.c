// SPDX-License-Identifier: GPL-3.0-only
// Unit tests of dh_evq.h. Prints "ok   case" or "FAIL case", exits 1 on any FAIL.
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dh_evq.h"

static int fails;
#define CHECK(name, cond) do { if (cond) printf("ok   %s\n", name); else { printf("FAIL %s\n", name); fails++; } } while (0)

typedef struct { dh_event got[DHQ_MAX + 8]; uint32_t n, room; } sink; // room: how many more the "ring" takes
static int take(void *c, const dh_event *e) { sink *s = c; if (s->room == 0 || s->n >= DHQ_MAX + 8) return 0; s->room--; s->got[s->n++] = *e; return 1; }
static dh_event E(uint32_t type, int32_t x, int32_t y, uint32_t code) { dh_event e = { type, 0, x, y, code, 0, 0, 0 }; return e; }
static dhq *mk(void) { dhq *q = malloc(sizeof *q); dhq_init(q, 800, 600, 100, 1024, 768); return q; }
static void block(dhq *q) { sink s = { .room = 0 }; dhq_flush(q, take, &s); } // the ring is full: what is queued now waits
static void push(dhq *q, dh_event e) { dhq_push(q, &e); }

static void test_joins(void) {
	dhq *q = mk(); sink s = { .room = 100 }; dh_event m = E(DH_EV_MOUSE_MOVE, 1, 1, 0);
	dhq_push(q, &m); dhq_push(q, &m);
	CHECK("two moves with nothing waiting stay two", q->count == 2);
	block(q); push(q, E(DH_EV_MOUSE_MOVE, 5, 5, 0));
	CHECK("waiting: a move joins the last waiting move", q->count == 2 && q->ev[(q->head + q->count - 1) % DHQ_MAX].x == 5);
	free(q); q = mk(); push(q, E(DH_EV_MOUSE_MOVE, 1, 1, 0)); block(q);
	push(q, E(DH_EV_MOUSE_DOWN, 1, 1, 1)); push(q, E(DH_EV_MOUSE_MOVE, 2, 2, 0)); push(q, E(DH_EV_MOUSE_UP, 2, 2, 1));
	dhq_flush(q, take, &s);
	CHECK("order move, down, move, up: nothing joins across the button", s.n == 4 && s.got[0].x == 1 && s.got[1].type == DH_EV_MOUSE_DOWN && s.got[2].type == DH_EV_MOUSE_MOVE && s.got[2].x == 2 && s.got[3].type == DH_EV_MOUSE_UP);
	free(q); q = mk(); push(q, E(DH_EV_MOUSE_MOVE, 1, 1, 0)); block(q); push(q, E(DH_EV_MOUSE_DRAG, 2, 2, 0));
	CHECK("a drag does not join a move", q->count == 2);
	free(q); q = mk(); push(q, E(DH_EV_MOUSE_DRAG, 1, 1, 1)); block(q); push(q, E(DH_EV_MOUSE_DRAG, 2, 2, 2));
	CHECK("a drag of another button does not join", q->count == 2);
	push(q, E(DH_EV_MOUSE_DRAG, 3, 3, 2));
	CHECK("a drag of the same button joins", q->count == 2 && q->ev[(q->head + 1) % DHQ_MAX].x == 3);
	free(q); q = mk(); push(q, E(DH_EV_KEY_DOWN, 1, 1, 7)); block(q); push(q, E(DH_EV_KEY_DOWN, 1, 1, 7)); push(q, E(DH_EV_MOUSE_DOWN, 1, 1, 1)); push(q, E(DH_EV_MOUSE_DOWN, 1, 1, 1));
	CHECK("keys and button downs never join", q->count == 4);
	free(q); q = mk(); push(q, E(DH_EV_MOVE, 1, 1, 0)); push(q, E(DH_EV_MOVE, 2, 2, 0)); CHECK("two places with nothing waiting stay two", q->count == 2);
	free(q); q = mk(); push(q, E(DH_EV_MOUSE_MOVE, 1, 1, 0)); block(q); { int bad = 0;
	for (int i = 0; i < 4 * (int)DHQ_MAX; i++) { dh_event r = E(DH_EV_RESIZE, 100 + i % 500, 50, 100), m = E(DH_EV_MOVE, -i, i, 0); bad |= dhq_push(q, &r) != DHQ_OK || dhq_push(q, &m) != DHQ_OK; }
	uint32_t n = 0; int32_t x = 0; for (uint32_t i = 0; i < q->count; i++) { dh_event *w = &q->ev[(q->head + i) % DHQ_MAX]; if (w->type == DH_EV_MOVE) { n++; x = w->x; } }
	CHECK("waiting: resizing at the left edge without end does not overflow and keeps the newest place", !bad && q->count <= 4 && n == 1 && x == -(4 * (int)DHQ_MAX - 1)); }
	free(q); q = mk(); push(q, E(DH_EV_MOUSE_MOVE, 1, 1, 0)); block(q); dhq_flush(q, take, &s); push(q, E(DH_EV_MOUSE_MOVE, 2, 2, 0)); push(q, E(DH_EV_MOUSE_MOVE, 3, 3, 0));
	CHECK("after the ring took everything, moves no longer join", q->count == 2 && !q->blocked);
	free(q);
}

static void test_limit(void) {
	dhq *q = mk(); sink *s = calloc(1, sizeof *s); int ok = 1;
	for (uint32_t i = 0; i < DHQ_MAX; i++) { dh_event e = E(DH_EV_KEY_DOWN, 0, 0, i); ok &= dhq_push(q, &e) == DHQ_OK; }
	dh_event k = E(DH_EV_KEY_DOWN, 0, 0, 99999);
	CHECK("4096 events are accepted", ok && q->count == DHQ_MAX);
	CHECK("the 4097th reports overflow and is not queued", dhq_push(q, &k) == DHQ_OVERFLOW && q->count == DHQ_MAX);
	block(q); dh_event m = E(DH_EV_MOUSE_MOVE, 1, 1, 0); k = E(DH_EV_KEY_DOWN, 0, 0, 5);
	CHECK("a full queue still reports overflow for a move after a key", dhq_push(q, &m) == DHQ_OVERFLOW);
	s->room = DHQ_MAX; dhq_flush(q, take, s); ok = s->n == DHQ_MAX;
	for (uint32_t i = 0; i < DHQ_MAX && ok; i++) ok = s->got[i].code == i;
	CHECK("all 4096 keys come out in order", ok && q->count == 0);
	free(q); q = mk(); memset(s, 0, sizeof *s);
	for (uint32_t i = 0; i < DHQ_MAX - 1; i++) { dh_event e = E(DH_EV_MOUSE_DOWN, 0, 0, 1); dhq_push(q, &e); }
	m = E(DH_EV_MOUSE_MOVE, 1, 1, 0); dhq_push(q, &m); block(q); m.x = 2;
	CHECK("a full queue whose last entry is a waiting move: the next move joins it", dhq_push(q, &m) == DHQ_OK && q->count == DHQ_MAX && q->ev[(q->head + q->count - 1) % DHQ_MAX].x == 2);
	// wrap: head moves round the array more than once
	free(q); q = mk(); ok = 1;
	for (uint32_t r = 0; r < 3; r++) {
		for (uint32_t i = 0; i < DHQ_MAX - 10; i++) { dh_event e = E(DH_EV_KEY_UP, 0, 0, r * 10000 + i); ok &= dhq_push(q, &e) == DHQ_OK; }
		memset(s, 0, sizeof *s); s->room = DHQ_MAX; dhq_flush(q, take, s); ok &= s->n == DHQ_MAX - 10 && s->got[DHQ_MAX - 11].code == r * 10000 + DHQ_MAX - 11;
	}
	CHECK("the queue wraps its array and keeps order", ok);
	free(q); free(s);
}

static void test_done(void) {
	dhq *q = mk(); sink s = { .room = 0 };
	dhq_done(q, 5, 9, 1000); dhq_done(q, 7, 9, 2000);
	CHECK("a refused flush keeps the present-done pending", dhq_flush(q, take, &s) == 0 && dhq_waiting(q));
	dhq_done(q, 8, 3, 3000); dhq_done(q, 9, 9, 4000); s.room = 5; push(q, E(DH_EV_KEY_DOWN, 0, 0, 1));
	CHECK("queued events come out before the reports", dhq_flush(q, take, &s) == 3 && s.got[0].type == DH_EV_KEY_DOWN && s.got[1].type == DH_EV_PRESENT_DONE && s.got[2].type == DH_EV_PRESENT_DONE);
	CHECK("one report per window, each with the newest count, oldest window first", s.got[1].x == 9 && s.got[1].code == 9 && s.got[1].time_lo == 4000 && s.got[2].x == 3 && s.got[2].code == 8 && s.got[2].time_lo == 3000);
	CHECK("they are delivered once", dhq_flush(q, take, &s) == 0 && !dhq_waiting(q) && s.n == 3);
	dhq_done(q, 0xFFFFFFFFu, 0, 0x100000001ull); dhq_flush(q, take, &s);
	CHECK("a count of 2^32-1 and a time over 2^32", s.n == 4 && s.got[3].code == 0xFFFFFFFFu && s.got[3].time_hi == 1 && s.got[3].time_lo == 1);
	s.n = 0; s.room = 1; dhq_done(q, 1, 1, 0); dhq_done(q, 2, 2, 0); dhq_flush(q, take, &s); dhq_done(q, 3, 2, 0);
	CHECK("a report that could not be delivered is still replaced by a newer one of its window", s.n == 1 && dhq_waiting(q) && (s.room = 5, dhq_flush(q, take, &s) == 1) && s.got[1].x == 2 && s.got[1].code == 3);
	int ok = 1; for (uint32_t i = 0; i < DHQ_DONE_MAX; i++) ok &= dhq_done(q, i, 100 + i, 0) == DHQ_OK;
	CHECK("the report table holds DHQ_DONE_MAX windows, the next one overflows, a known one does not", ok && dhq_done(q, 1, 999, 0) == DHQ_OVERFLOW && dhq_done(q, 77, 100, 0) == DHQ_OK);
	free(q); q = mk(); sink *f = calloc(1, sizeof *f); f->room = DHQ_MAX; ok = 1;
	for (uint32_t i = 0; i < DHQ_MAX; i++) { dh_event e = E(DH_EV_KEY_DOWN, 0, 0, i); ok &= dhq_push(q, &e) == DHQ_OK; }
	dhq_done(q, 11, 0, 0); dhq_flush(q, take, f); f->room = 1; dhq_flush(q, take, f);
	CHECK("a report needs no room in a full queue, and arrives after it", ok && f->n == DHQ_MAX + 1 && f->got[DHQ_MAX].code == 11 && f->got[DHQ_MAX].type == DH_EV_PRESENT_DONE);
	free(q); free(f);
}
static int bad_tail(void *c, const dh_event *e) { (void)e; ++*(int *)c; return -1; }
static void test_bad_push(void) {
	dhq *q = mk(); int calls = 0; push(q, E(DH_EV_KEY_DOWN, 0, 0, 1)); push(q, E(DH_EV_KEY_DOWN, 0, 0, 2)); dhq_done(q, 1, 1, 0);
	CHECK("a push that returns -1 is reported, nothing counts as delivered and the events stay", dhq_flush(q, bad_tail, &calls) == -1 && calls == 1 && q->count == 2 && dhq_waiting(q));
	sink s = { .room = 5 }; q->count = 0;
	CHECK("with no events, a report refused as invalid is reported too", dhq_flush(q, bad_tail, &calls) == -1 && q->n_done == 1);
	free(q); (void)s;
}

static void test_geometry(void) {
	dhq *q = mk(); sink s = { .room = 100 };
	push(q, E(DH_EV_MOUSE_MOVE, 5000, -7, 0)); push(q, E(DH_EV_MOUSE_DOWN, 799, 599, 1)); push(q, E(DH_EV_MOUSE_UP, 800, 600, 1)); push(q, E(DH_EV_MOUSE_DRAG, -1, 99999, 1));
	dhq_flush(q, take, &s);
	CHECK("positions are clamped to the told size", s.got[0].x == 799 && s.got[0].y == 0 && s.got[1].x == 799 && s.got[1].y == 599 && s.got[2].x == 799 && s.got[2].y == 599 && s.got[3].x == 0 && s.got[3].y == 599);
	s.n = 0; push(q, E(DH_EV_SCROLL, -40, 9999, DH_SCROLL_CODE(-3, 5))); push(q, E(DH_EV_KEY_DOWN, 9999, -5, 7)); dhq_flush(q, take, &s);
	CHECK("a scroll position is clamped and its amounts are kept", s.got[0].x == 0 && s.got[0].y == 599 && s.got[0].code == DH_SCROLL_CODE(-3, 5));
	CHECK("key events are not clamped", s.got[1].x == 9999 && s.got[1].y == -5 && s.got[1].code == 7);
	s.n = 0; push(q, E(DH_EV_MOUSE_MOVE, 500, 500, 0));
	CHECK("a RESIZE is queued", dhq_resize(q, 100, 100, 150, 5) == DHQ_OK && q->count == 2);
	push(q, E(DH_EV_MOUSE_MOVE, 500, 500, 0)); dhq_flush(q, take, &s);
	CHECK("a RESIZE changes the clamping only for later events", s.n == 3 && s.got[0].x == 500 && s.got[0].y == 500 && s.got[2].x == 99 && s.got[2].y == 99);
	CHECK("the RESIZE event carries size, scale and time", s.got[1].type == DH_EV_RESIZE && s.got[1].x == 100 && s.got[1].y == 100 && s.got[1].code == 150 && s.got[1].time_lo == 5);
	CHECK("the same size and scale again is no event", dhq_resize(q, 100, 100, 150, 6) == DHQ_OK && q->count == 0);
	CHECK("a new scale alone is an event", dhq_resize(q, 100, 100, 200, 6) == DHQ_OK && q->count == 1 && q->told.scale_pct == 200);
	s.n = 0; dhq_flush(q, take, &s);
	CHECK("a RESIZE above the maximum is clamped, to zero to 1", dhq_resize(q, 5000, 0, 200, 0) == DHQ_OK && q->ev[(q->head + q->count - 1) % DHQ_MAX].x == 1024 && q->ev[(q->head + q->count - 1) % DHQ_MAX].y == 1);
	s.n = 0; dhq_flush(q, take, &s); dhq_frame(q, 200, 50);
	CHECK("a FRAME updates the told size and sends nothing", q->count == 0 && q->told.w == 200 && q->told.h == 50 && q->told.scale_pct == 200);
	push(q, E(DH_EV_MOUSE_MOVE, 500, 500, 0)); dhq_flush(q, take, &s);
	CHECK("after a FRAME positions are clamped to the new size", s.got[s.n - 1].x == 199 && s.got[s.n - 1].y == 49);
	CHECK("a RESIZE to the size a FRAME set is no event", dhq_resize(q, 200, 50, 200, 0) == DHQ_OK && q->count == 0);
	dhq_frame(q, 99999, 0);
	CHECK("a FRAME size is clamped to the maximum and to 1", q->told.w == 1024 && q->told.h == 1);
	free(q); q = mk(); s.n = 0; s.room = 100; push(q, E(DH_EV_MOUSE_MOVE, 5, 5, 0)); block(q); push(q, E(DH_EV_MOUSE_MOVE, 9000, -3, 0));
	CHECK("a move that joins a waiting move is clamped too", q->count == 1 && q->ev[q->head].x == 799 && q->ev[q->head].y == 0);
	free(q); q = mk(); for (uint32_t i = 0; i < DHQ_MAX; i++) push(q, E(DH_EV_KEY_UP, 0, 0, i));
	dh_event rz = E(DH_EV_RESIZE, 100, 80, 150);
	CHECK("a RESIZE on a full queue overflows, queues nothing and does not change the told size", dhq_push(q, &rz) == DHQ_OVERFLOW && q->count == DHQ_MAX && q->told.w == 800 && q->told.h == 600 && q->told.scale_pct == 100);
	free(q); q = mk(); rz.time_lo = 0x89abcdefu; rz.time_hi = 0x1234u; s.n = 0; dhq_push(q, &rz); dhq_flush(q, take, &s);
	CHECK("a pushed RESIZE keeps the event's time stamp", s.n == 1 && s.got[0].time_lo == 0x89abcdefu && s.got[0].time_hi == 0x1234u);
	free(q); q = mk(); s.n = 0; push(q, E(DH_EV_RESIZE, 100, 80, 150)); push(q, E(DH_EV_MOUSE_MOVE, 500, 500, 0)); dhq_flush(q, take, &s);
	CHECK("a RESIZE pushed like any event updates the told size", s.got[0].type == DH_EV_RESIZE && s.got[0].x == 100 && s.got[0].y == 80 && s.got[0].code == 150 && s.got[1].x == 99 && s.got[1].y == 79 && q->told.scale_pct == 150);
	push(q, E(DH_EV_RESIZE, 100, 80, 150));
	CHECK("a pushed RESIZE that changes nothing is dropped, one beyond the maximum is clamped", q->count == 0 && (push(q, E(DH_EV_RESIZE, 9999, 9999, 150)), q->ev[q->head].x == 1024 && q->ev[q->head].y == 768));
	free(q);
}

static dh_event S(int32_t x, int32_t y, int dx, int dy, uint32_t mods) { dh_event e = E(DH_EV_SCROLL, x, y, DH_SCROLL_CODE(dx, dy)); e.mods = mods; return e; }
static dh_event R(uint32_t type, uint32_t code) { dh_event e = E(type, 0, 0, code); e.flags = DH_EVF_REPEAT; return e; }
static void test_p2_scroll(void) {
	dhq *q = mk(); sink s = { .room = 100 };
	push(q, S(1, 1, 0, -1, 0)); block(q); push(q, S(10, 20, 0, -2, 0)); push(q, S(30, 40, 1, 3, 0));
	CHECK("scroll: a waiting scroll with the same mods takes the new amounts, position and flags", q->count == 1 && DH_SCROLL_DX(dhq_last(q)->code) == 1 && DH_SCROLL_DY(dhq_last(q)->code) == 0 && dhq_last(q)->x == 30 && dhq_last(q)->y == 40);
	free(q); q = mk(); push(q, S(1, 1, 0, 1, 0)); block(q); push(q, S(1, 1, 0, 1, 2));
	CHECK("scroll: other mods do not join", q->count == 2);
	free(q); q = mk(); push(q, S(1, 1, 0, 1, 0)); push(q, S(1, 1, 0, 1, 0));
	CHECK("scroll: nothing joins while the ring took everything", q->count == 2);
	free(q); q = mk(); push(q, S(1, 1, 0, 1, 0)); block(q); push(q, E(DH_EV_KEY_DOWN, 0, 0, 1)); push(q, S(1, 1, 0, 1, 0));
	CHECK("scroll: never across another entry", q->count == 3);
	free(q); q = mk(); push(q, S(1, 1, 3, 3, 0)); block(q); push(q, S(1, 1, -3, -3, 0));
	CHECK("scroll: amounts that cancel out remove the waiting scroll", q->count == 0);
	free(q); q = mk(); push(q, S(1, 1, 30000, -30000, 0)); block(q); push(q, S(1, 1, 30000, -30000, 0)); push(q, S(1, 1, 5, -5, 0));
	CHECK("scroll: each axis is limited to the int16 range", q->count == 1 && DH_SCROLL_DX(dhq_last(q)->code) == 32767 && DH_SCROLL_DY(dhq_last(q)->code) == -32768);
	free(q); q = mk(); push(q, S(1, 1, 0, 1, 0)); block(q); push(q, S(9999, -9, 0, 1, 0));
	CHECK("scroll: the joined position is clamped", dhq_last(q)->x == 799 && dhq_last(q)->y == 0);
	free(q); q = mk(); push(q, S(1, 1, 0, 1, 0)); block(q); push(q, S(1, 1, 0, 1, 0)); dhq_flush(q, take, &s);
	CHECK("scroll: the flushed entry holds the sum", s.n == 1 && DH_SCROLL_DY(s.got[0].code) == 2);
	free(q); q = mk(); int ok = 1; push(q, S(1, 1, 0, 1, 0)); block(q);
	for (int i = 0; i < 120 * 60; i++) ok &= dhq_push(q, &(dh_event){ .type = DH_EV_SCROLL, .x = i % 800, .y = 5, .code = DH_SCROLL_CODE(i & 1, -1) }) == DHQ_OK;
	CHECK("scroll: one minute at 120 Hz with a stopped reader stays under the limit", ok && q->count < 10 && q->count < DHQ_MAX);
	CHECK("scroll: and nothing of it is lost", DH_SCROLL_DY(dhq_last(q)->code) == -7199 && DH_SCROLL_DX(dhq_last(q)->code) == 3600);
	free(q);
}
static void test_p2_repeat(void) {
	dhq *q = mk(); sink s = { .room = 100 }; int ok = 1;
	push(q, E(DH_EV_KEY_DOWN, 0, 0, 7)); block(q);
	for (int i = 0; i < 100 * 60; i++) { dh_event k = R(DH_EV_KEY_DOWN, 7), t = R(DH_EV_TEXT, 'a'); ok &= dhq_push(q, &k) == DHQ_OK && dhq_push(q, &t) == DHQ_OK; }
	CHECK("repeat: one minute of a held key at 100 Hz with a stopped reader stays under the limit", ok && q->count == 1);
	dh_event up = E(DH_EV_KEY_UP, 0, 0, 7); dhq_push(q, &up);
	CHECK("repeat: the key-up is kept", q->count == 2 && dhq_last(q)->type == DH_EV_KEY_UP);
	free(q); q = mk(); dh_event k = R(DH_EV_KEY_DOWN, 7), t = R(DH_EV_TEXT, 'a'); push(q, k); push(q, t);
	CHECK("repeat: with room in the ring a repeat is queued", q->count == 2);
	free(q); q = mk(); push(q, E(DH_EV_KEY_DOWN, 0, 0, 7)); block(q); k = E(DH_EV_KEY_DOWN, 0, 0, 7); t = E(DH_EV_TEXT, 0, 0, 'a'); push(q, k); push(q, t);
	CHECK("repeat: a first press and its text are never dropped", q->count == 3);
	free(q); q = mk(); push(q, E(DH_EV_KEY_DOWN, 0, 0, 7)); block(q); t = R(DH_EV_TEXT, 'a'); push(q, t);
	CHECK("repeat: a repeated text alone is dropped too", q->count == 1);
	free(q); (void)s;
}
static void test_p2_resize(void) {
	dhq *q = mk(); sink s = { .room = 100 };
	CHECK("resize: a RESIZE that joins a waiting last RESIZE replaces it", dhq_resize(q, 100, 100, 100, 1) == DHQ_OK && (block(q), dhq_resize(q, 200, 150, 100, 2) == DHQ_OK) && dhq_resize(q, 300, 250, 100, 3) == DHQ_OK && q->count == 1 && dhq_last(q)->x == 300 && dhq_last(q)->y == 250 && dhq_last(q)->time_lo == 3 && q->told.w == 300);
	free(q); q = mk(); dhq_resize(q, 100, 100, 100, 1); dhq_resize(q, 200, 100, 100, 2);
	CHECK("resize: nothing joins while the ring took everything", q->count == 2);
	free(q); q = mk(); dhq_resize(q, 100, 100, 100, 1); block(q); push(q, E(DH_EV_KEY_DOWN, 0, 0, 1)); dhq_resize(q, 200, 100, 100, 2);
	CHECK("resize: never across another entry", q->count == 3);
	free(q); q = mk(); push(q, E(DH_EV_RESIZE, 100, 100, 100)); block(q); push(q, E(DH_EV_RESIZE, 200, 100, 100)); dhq_flush(q, take, &s);
	CHECK("resize: a pushed RESIZE joins the same way, and it is delivered once", s.n == 1 && s.got[0].x == 200 && q->n_resize == 0);
	free(q); q = mk(); for (uint32_t i = 0; i < DHQ_MAX - 1; i++) push(q, E(DH_EV_KEY_UP, 0, 0, i));
	dhq_resize(q, 100, 100, 100, 1); block(q);
	CHECK("resize: replacing a waiting RESIZE needs no room", q->count == DHQ_MAX && dhq_resize(q, 200, 100, 100, 2) == DHQ_OK && dhq_last(q)->x == 200);
	// FRAME: req_* is what was asked, at the scale of the call
	free(q); q = mk();
	CHECK("frame: the result is what was asked: no event, the told size follows", dhq_frame_set(q, 400, 300, 100, 400, 300, 0, 5) == DHQ_OK && q->count == 0 && q->told.w == 400 && q->told.h == 300);
	CHECK("frame: another size than asked sends a RESIZE with the told scale", dhq_frame_set(q, 400, 300, 100, 380, 300, 0, 6) == DHQ_OK && q->count == 1 && dhq_last(q)->x == 380 && dhq_last(q)->y == 300 && dhq_last(q)->code == 100 && dhq_last(q)->time_lo == 6 && q->told.w == 380);
	free(q); q = mk();
	CHECK("frame: a scale of the call that is not the told scale sends a RESIZE", dhq_frame_set(q, 400, 300, 200, 400, 300, 0, 0) == DHQ_OK && q->count == 1 && dhq_last(q)->code == 100 && q->told.scale_pct == 100);
	free(q); q = mk();
	CHECK("frame: an unread RESIZE in the ring sends a new one", dhq_frame_set(q, 400, 300, 100, 400, 300, 1, 0) == DHQ_OK && q->count == 1 && dhq_last(q)->type == DH_EV_RESIZE && dhq_last(q)->x == 400);
	free(q); q = mk(); dhq_resize(q, 100, 100, 100, 1);
	CHECK("frame: a RESIZE waiting in the queue sends a new one", dhq_frame_set(q, 400, 300, 100, 400, 300, 0, 0) == DHQ_OK && q->count == 2 && dhq_last(q)->x == 400);
	dhq_flush(q, take, &s); s.n = 0;
	CHECK("frame: once it is read, the next FRAME with the asked result sends nothing", dhq_frame_set(q, 400, 300, 100, 400, 300, 0, 0) == DHQ_OK && q->count == 0);
	free(q); q = mk(); for (uint32_t i = 0; i < DHQ_MAX; i++) push(q, E(DH_EV_KEY_UP, 0, 0, i));
	CHECK("frame: overflow is reported and the told size is unchanged", dhq_frame_set(q, 10, 10, 100, 9, 10, 0, 0) == DHQ_OVERFLOW && q->told.w == 800);
	free(q);
}
static void test_p2_cross(void) {
	dhq *q = mk(); sink s = { .room = 100 };
	push(q, E(DH_EV_MOUSE_MOVE, 1, 1, 0)); block(q); push(q, S(5, 5, 0, 1, 0)); push(q, E(DH_EV_MOUSE_MOVE, 9, 9, 0)); dhq_flush(q, take, &s);
	CHECK("cross: a move joins an earlier move across a scroll, and the order scroll, move stays", s.n == 2 && s.got[0].type == DH_EV_SCROLL && s.got[1].type == DH_EV_MOUSE_MOVE && s.got[1].x == 9);
	free(q); q = mk(); s.n = 0; push(q, S(1, 1, 0, 1, 0)); block(q); push(q, E(DH_EV_MOUSE_MOVE, 3, 3, 0)); push(q, E(DH_EV_MOUSE_DRAG, 4, 4, 1)); push(q, S(7, 8, 0, 2, 0)); dhq_flush(q, take, &s);
	CHECK("cross: a scroll joins an earlier scroll across moves and drags, its sum at the newest place", s.n == 3 && s.got[0].type == DH_EV_MOUSE_MOVE && s.got[1].type == DH_EV_MOUSE_DRAG && s.got[2].type == DH_EV_SCROLL && DH_SCROLL_DY(s.got[2].code) == 3 && s.got[2].x == 7);
	free(q); q = mk(); s.n = 0; push(q, E(DH_EV_MOUSE_MOVE, 1, 1, 0)); block(q); push(q, E(DH_EV_KEY_DOWN, 0, 0, 1)); push(q, S(1, 1, 0, 1, 0)); push(q, E(DH_EV_MOUSE_MOVE, 2, 2, 0));
	CHECK("cross: a move never passes a key", q->count == 4);
	free(q); q = mk(); push(q, E(DH_EV_MOUSE_MOVE, 1, 1, 0)); block(q); push(q, E(DH_EV_MOUSE_DOWN, 1, 1, 0)); push(q, E(DH_EV_MOUSE_MOVE, 2, 2, 0));
	CHECK("cross: a move never passes a button", q->count == 3);
	free(q); q = mk(); push(q, S(1, 1, 0, 1, 0)); block(q); push(q, E(DH_EV_KEY_DOWN, 0, 0, 1)); push(q, S(1, 1, 0, 1, 0));
	CHECK("cross: a scroll never passes a key", q->count == 3);
	free(q); q = mk(); push(q, S(1, 1, 0, 1, 2)); block(q); push(q, E(DH_EV_MOUSE_MOVE, 2, 2, 0)); push(q, S(1, 1, 0, 1, 0)); push(q, S(1, 1, 0, 1, 2));
	CHECK("cross: a scroll with other mods stops at the scroll it finds", q->count == 4);
	free(q); q = mk(); push(q, S(1, 1, 0, 1, 0)); block(q); dhq_resize(q, 100, 100, 100, 0); push(q, S(1, 1, 0, 1, 0));
	CHECK("cross: a scroll never passes a RESIZE", q->count == 3);
	free(q); q = mk(); push(q, S(1, 1, 0, 1, 0)); block(q); push(q, E(DH_EV_FOCUS, 0, 0, 1)); push(q, S(1, 1, 0, 1, 0));
	CHECK("cross: a scroll never passes FOCUS", q->count == 3);
	free(q); q = mk(); push(q, S(1, 1, 0, 1, 0)); block(q); push(q, E(DH_EV_MOUSE_UP, 1, 1, 0)); push(q, S(1, 1, 0, 1, 0));
	CHECK("cross: a scroll never passes a button up", q->count == 3);
	free(q); q = mk(); push(q, E(DH_EV_MOUSE_MOVE, 1, 1, 0)); block(q); push(q, E(DH_EV_TEXT, 0, 0, 'a')); push(q, E(DH_EV_MOUSE_MOVE, 2, 2, 0));
	CHECK("cross: a move never passes TEXT", q->count == 3);
	free(q); q = mk(); push(q, E(DH_EV_MOUSE_DRAG, 1, 1, 1)); block(q); push(q, E(DH_EV_MOUSE_DRAG, 2, 2, 0)); push(q, E(DH_EV_MOUSE_DRAG, 3, 3, 1));
	CHECK("cross: a drag never passes a drag of another button", q->count == 3);
	free(q); q = mk(); for (uint32_t i = 0; i < DHQ_MAX - 1; i++) push(q, E(DH_EV_KEY_UP, 0, 0, i));
	s.n = 0; s.room = DHQ_MAX; dhq_flush(q, take, &s); s.n = 0; s.room = 100; // head is now at the last place of the array
	push(q, E(DH_EV_MOUSE_MOVE, 1, 1, 0)); block(q); push(q, S(5, 5, 0, 1, 0)); push(q, E(DH_EV_MOUSE_MOVE, 9, 9, 0)); dhq_flush(q, take, &s);
	CHECK("cross: removing across the end of the array keeps the order", q->head < 3 && s.n == 2 && s.got[0].type == DH_EV_SCROLL && s.got[1].type == DH_EV_MOUSE_MOVE && s.got[1].x == 9);
	free(q); q = mk(); push(q, E(DH_EV_MOUSE_MOVE, 1, 1, 0)); block(q); dhq_resize(q, 100, 100, 100, 0); push(q, E(DH_EV_MOUSE_MOVE, 2, 2, 0));
	CHECK("cross: a move never passes a RESIZE", q->count == 3);
	free(q); q = mk(); push(q, E(DH_EV_MOUSE_MOVE, 1, 1, 0)); block(q);
	for (int i = 0; i < 9; i++) push(q, S(1, 1, 0, 1, (uint32_t)(i & 1) * 4));
	push(q, E(DH_EV_MOUSE_MOVE, 2, 2, 0));
	CHECK("cross: a join looks back over at most 8 entries", q->count == 11);
	int ok = 1; long dy = 0;
	for (int t = 0; t < 2; t++) { // moves, then drags
	free(q); q = mk(); ok = 1; dy = 0; push(q, S(1, 1, 0, 1, 0)); block(q);
	for (int i = 0; i < 120 * 60; i++) {
		dh_event sc = S(i % 800, 5, 0, 1, 0), mv = E(t ? DH_EV_MOUSE_MOVE : DH_EV_MOUSE_DRAG, i % 800, 5, t ? 0 : 1);
		ok &= dhq_push(q, &sc) == DHQ_OK && dhq_push(q, &mv) == DHQ_OK;
	}
	for (uint32_t i = 0; i < q->count; i++) { const dh_event *l = &q->ev[(q->head + i) % DHQ_MAX]; if (l->type == DH_EV_SCROLL) dy += DH_SCROLL_DY(l->code); }
	CHECK("cross: one minute of scroll and moves alternating at 120 Hz with a stopped reader stays small", ok && q->count <= 4);
	CHECK("cross: and no scrolling is lost", dy == 1 + 120 * 60);
	}
	free(q); q = mk(); s.n = 0; push(q, S(1, 1, 0, 1, 0)); block(q); dh_event j = S(20, 30, 0, 1, 0); j.flags = DH_EVF_INSIDE; j.time_lo = 77; j.time_hi = 5; dhq_push(q, &j); dhq_flush(q, take, &s);
	CHECK("scroll: a joined scroll has the flags and the time of the newest", s.n == 1 && s.got[0].flags == DH_EVF_INSIDE && s.got[0].time_lo == 77 && s.got[0].time_hi == 5 && s.got[0].x == 20);
	free(q); q = mk();
	CHECK("frame: a height that is not what was asked sends a RESIZE", dhq_frame_set(q, 400, 300, 100, 400, 290, 0, 0) == DHQ_OK && q->count == 1 && dhq_last(q)->y == 290);
	free(q); q = mk();
	CHECK("frame: a width above the maximum is clamped, in the event and the told size", dhq_frame_set(q, 5000, 300, 100, 5000, 300, 0, 0) == DHQ_OK && q->told.w == 1024 && q->count == 0);
	free(q); q = mk();
	CHECK("frame: a result of 0 is clamped to 1", dhq_frame_set(q, 0, 0, 100, 0, 0, 0, 0) == DHQ_OK && q->told.w == 1 && q->told.h == 1);
	free(q); (void)ok;
}

enum { KEYS = 20000 };
static dhq *tq; static pthread_mutex_t tm = PTHREAD_MUTEX_INITIALIZER; static atomic_int tdone, lost_wait;
static void push_wait(const dh_event *e) { // a full queue is retried, bounded: the real provider closes the connection instead
	for (int tries = 0; tries < 1000000; tries++) {
		pthread_mutex_lock(&tm); int r = dhq_push(tq, e) == DHQ_OK; pthread_mutex_unlock(&tm);
		if (r) return;
		sched_yield();
	}
}
static void *producer(void *a) {
	(void)a;
	for (uint32_t i = 0; i < KEYS; i++) {
		dh_event k = E(DH_EV_KEY_DOWN, 0, 0, i), m = E(DH_EV_MOUSE_MOVE, (int32_t)i, 0, 0);
		push_wait(&k); push_wait(&m);
	}
	atomic_store(&tdone, 1); return 0;
}
static void test_threads(void) { // the window's event queue is serial: one lock around every call, the ring takes at most 3 per flush
	tq = mk(); sink *s = calloc(1, sizeof *s); pthread_t p; uint32_t keys = 0, next = 0; int ordered = 1;
	pthread_create(&p, 0, producer, 0);
	for (long it = 0; it < 50000000 && keys < KEYS; it++) {
		s->n = 0; s->room = 3;
		pthread_mutex_lock(&tm); dhq_flush(tq, take, s); pthread_mutex_unlock(&tm);
		for (uint32_t i = 0; i < s->n; i++) if (s->got[i].type == DH_EV_KEY_DOWN) { ordered &= s->got[i].code == next; next++; keys++; }
		if (s->n == 0) sched_yield();
	}
	atomic_store(&lost_wait, keys < KEYS); pthread_join(p, 0);
	CHECK("two threads: every key arrives, in order, through a ring that takes 3 at a time", ordered && keys == KEYS && !atomic_load(&lost_wait));
	free(tq); free(s);
}

int main(void) {
	test_joins(); test_limit(); test_done(); test_bad_push(); test_geometry(); test_p2_scroll(); test_p2_repeat(); test_p2_resize(); test_p2_cross(); test_threads();
	puts(fails ? "evq_test: FAILED" : "evq_test: ok");
	return fails != 0;
}
