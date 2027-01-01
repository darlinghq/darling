// SPDX-License-Identifier: GPL-3.0-only
/* Rows for guest_stop.c and guest_thr.c, one process per row: guest_stop_unit ROW. "Translated code" is the functions in
 * the __translated section, a thread's engine is its struct worker, and the flush callback is where a row looks into the
 * stopped window. Interleavings are forced through the hooks of guest_stop_hooks.h, never by sleeping; the sleeps in the
 * window only give a thread that wrongly runs the time to show it. guest_stop_probes.py plants at least one defect per row. */
#include <errno.h>
#include <mach/mach.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <sys/mman.h>

#include "guest_stop.h"
#include "guest_stop_hooks.h"
#include "guest_thr.h"
#include "host/ha_stop.h"

#define CHANGE_AT 0x5000 /* every stop of a row names this range, and the flush must get it */
#define CHANGE_LEN 4096
#define TRANSLATED __attribute__((section("__TEXT,__translated,regular,pure_instructions"), noinline))
extern const char tr_start[] __asm("section$start$__TEXT$__translated");
extern const char tr_end[] __asm("section$end$__TEXT$__translated");

struct worker {
	uint32_t magic;
	struct guest_thr *t;
	pthread_t pthread;
	void (*body)(struct worker *);
	_Atomic uint64_t counter;
	_Atomic int attached, ready, leave;
};

static const char *g_row;
static unsigned long g_checks;
static struct worker *g_w[4];
static unsigned g_nw;
static void (*g_window)(void *const *engines, unsigned n); /* runs inside the next flushes */
static void (*g_hook)(enum gs_point p, struct guest_thr *t);
static int (*g_kill)(struct guest_thr *t);
/* what the hooks and the threads of a row tell each other */
static _Atomic int f_go, f_release, f_spun, f_about, f_saw, f_in_second;
static _Atomic int n_flush, n_park, n_deliver, n_done, n_send, n_req, n_round;
static int g_pipe[2];

static void fail(const char *what)
{
	printf("%s: %s\n", g_row, what);
	fflush(stdout);
	_exit(1);
}
#define CHECK(c) do { g_checks++; if (!(c)) { printf("%s: check %s:%d: %s\n", g_row, __FILE__, __LINE__, #c); fflush(stdout); _exit(1); } } while (0)
#define WAIT(c) do { while (!(c)) sched_yield(); } while (0)

static int is_translated(uint64_t pc) { return pc >= (uint64_t)(uintptr_t)tr_start && pc < (uint64_t)(uintptr_t)tr_end; }
static int cb_translated(void *engine, uint64_t pc)
{
	(void)engine;
	return is_translated(pc);
}
static void cb_flush(void *const *engines, unsigned n, uint64_t addr, uint64_t len)
{
	if (addr != CHANGE_AT || len != CHANGE_LEN) fail("flush got another range");
	n_flush++;
	if (g_window) g_window(engines, n);
}

void gs_hook(enum gs_point p, struct guest_thr *t)
{
	if (p == GS_PARKING) n_park++;
	if (g_hook) g_hook(p, t);
}
int gs_kill(struct guest_thr *t)
{
	int r;
	if (g_kill) return g_kill(t);
	r = pthread_kill(t->pthread, HA_STOP_SIGNAL);
	n_send++;
	return r;
}

/* is the thread blocked in the kernel? The one observation of it that needs no cooperation */
static int blocked(pthread_t p)
{
	thread_basic_info_data_t info;
	mach_msg_type_number_t cnt = THREAD_BASIC_INFO_COUNT;
	if (thread_info(pthread_mach_thread_np(p), THREAD_BASIC_INFO, (thread_info_t)&info, &cnt)) return 0;
	return info.run_state == TH_STATE_WAITING;
}

static uint32_t state_of(const struct worker *w) { return atomic_load(&w->t->stop.state); }

static void *thread_main(void *arg)
{
	struct worker *w = arg;
	struct guest_thr *t = w->t;
	guest_thr_set_current(t);
	t->pthread = w->pthread = pthread_self();
	atomic_store(&w->attached, 1);
	w->body(w);
	guest_stop_enter_host();
	guest_thr_exit(t);
	return 0;
}

static struct worker *spawn(void (*body)(struct worker *))
{
	struct worker *w = calloc(1, sizeof *w);
	pthread_t p;
	w->magic = 0x51d;
	w->body = body;
	guest_thr_lock();
	w->t = guest_thr_claim();
	if (w->t) w->t->engine = w;
	guest_thr_unlock();
	CHECK(w->t);
	g_w[g_nw++] = w;
	CHECK(!pthread_create(&p, 0, thread_main, w));
	WAIT(atomic_load(&w->attached));
	return w;
}

static void join(struct worker *w) { CHECK(!pthread_join(w->pthread, 0)); }

/* nothing may move while the other threads are stopped */
static void window_check(unsigned ms)
{
	uint64_t before[4];
	for (unsigned i = 0; i < g_nw; i++) before[i] = atomic_load(&g_w[i]->counter);
	if (ms) usleep(ms * 1000);
	else sched_yield();
	for (unsigned i = 0; i < g_nw; i++) if (atomic_load(&g_w[i]->counter) != before[i]) fail("counter moved during stop");
	g_checks++;
}
static void window_quick(void *const *e, unsigned n) { (void)e, (void)n; window_check(2); }

/* ---- guest code ---- */

TRANSLATED static void run_translated(struct worker *w)
{
	while (!atomic_load(&w->leave)) atomic_fetch_add(&w->counter, 1);
}

/* ---- bodies ---- */

static void b_translated(struct worker *w)
{
	guest_stop_start(w->t);
	atomic_store(&w->ready, 1);
	run_translated(w);
}

static void stop_all(void)
{
	for (unsigned i = 0; i < g_nw; i++) atomic_store(&g_w[i]->leave, 1);
}

/* the thread gets on: a stop left nothing behind */
static void advances(struct worker *w)
{
	const uint64_t c = atomic_load(&w->counter);
	WAIT(atomic_load(&w->counter) > c);
}

/* ---- U1: running threads park before the flush ---- */

static void w_u1(void *const *e, unsigned n)
{
	(void)e;
	CHECK(n == 2);
	window_check(2);
}

static void u1(void)
{
	struct worker *a = spawn(b_translated), *b = spawn(b_translated);
	advances(a), advances(b);
	g_window = w_u1;
	for (int i = 0; i < 100; i++) {
		guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
		advances(a), advances(b);
	}
	CHECK(n_flush == 100);
	CHECK(n_park > 0);
	stop_all(), join(a), join(b);
}

/* ---- U2: a thread blocked in the host is not waited for ---- */

static void b_blocked(struct worker *w)
{
	char c;
	guest_stop_start(w->t);
	guest_stop_enter_host();
	atomic_store(&w->ready, 1);
	CHECK(read(g_pipe[0], &c, 1) == 1);
	guest_stop_leave_host();
}

static void u2(void)
{
	struct worker *a = spawn(b_blocked);
	WAIT(atomic_load(&a->ready) && blocked(a->pthread));
	g_window = window_quick;
	for (int i = 0; i < 5; i++) guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	CHECK(n_flush == 5);
	CHECK(n_send == 0);
	CHECK(write(g_pipe[1], "x", 1) == 1);
	join(a);
}

/* ---- U3, U8: coming back from the host, or starting, during a stop ---- */

static void b_from_host(struct worker *w)
{
	guest_stop_start(w->t);
	guest_stop_enter_host();
	atomic_store(&w->ready, 1);
	WAIT(atomic_load(&f_go));
	guest_stop_leave_host();
	run_translated(w);
}

static void b_new(struct worker *w)
{
	atomic_store(&w->ready, 1);
	WAIT(atomic_load(&f_go));
	guest_stop_start(w->t);
	run_translated(w);
}

static void w_arrives(void *const *e, unsigned n)
{
	struct worker *a = g_w[0];
	(void)e, (void)n;
	atomic_store(&f_go, 1);
	WAIT(state_of(a) == GUEST_STOP_GATE || atomic_load(&a->counter));
	window_check(2);
	CHECK(state_of(a) == GUEST_STOP_GATE);
}

static void gated_arrival(void (*body)(struct worker *))
{
	struct worker *a = spawn(body);
	WAIT(atomic_load(&a->ready));
	g_window = w_arrives;
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	CHECK(n_flush == 1);
	advances(a);
	stop_all(), join(a);
}
static void u3(void) { gated_arrival(b_from_host); }
static void u8(void) { gated_arrival(b_new); }

/* ---- U4: a thread that only ever reaches the compile gate ---- */

static void b_gates(struct worker *w)
{
	guest_stop_start(w->t);
	while (!atomic_load(&w->leave)) {
		guest_stop_gate();
		atomic_fetch_add(&w->counter, 1);
	}
}

static void u4(void)
{
	struct worker *a = spawn(b_gates);
	advances(a);
	g_window = window_quick;
	for (int i = 0; i < 50; i++) {
		guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
		advances(a);
	}
	CHECK(n_flush == 50);
	CHECK(n_park == 0);
	stop_all(), join(a);
}

/* ---- U5: a second stopper ---- */

static void b_second(struct worker *w)
{
	guest_stop_start(w->t);
	atomic_store(&w->ready, 1);
	WAIT(atomic_load(&f_go));
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
}
static void h_u5(enum gs_point p, struct guest_thr *t)
{
	(void)t;
	if (p == GS_BEFORE_KILL) atomic_store(&f_go, 1);
}
static void u5(void)
{
	struct worker *a = spawn(b_second);
	WAIT(atomic_load(&a->ready)); /* a thread still NEW is not signalled */
	g_hook = h_u5;
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	join(a);
	CHECK(n_flush == 2);
}

/* ---- U6: a missed signal is sent again ---- */

static void b_after_miss(struct worker *w)
{
	guest_stop_start(w->t);
	atomic_store(&w->ready, 1);
	WAIT(atomic_load(&n_done));
	run_translated(w);
}
static void h_done(enum gs_point p, struct guest_thr *t)
{
	(void)t;
	if (p == GS_HANDLER_DONE) n_done++;
}
static void u6(void)
{
	struct worker *a = spawn(b_after_miss);
	WAIT(atomic_load(&a->ready));
	g_hook = h_done;
	g_window = window_quick;
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	CHECK(n_send >= 2);
	CHECK(n_park == 1);
	advances(a);
	stop_all(), join(a);
}

/* ---- U7, U12: no signal of ours reaches a later blocking call ---- */

static void block_in_select(struct worker *w)
{
	fd_set r;
	char c;
	int n;
	guest_stop_enter_host();
	atomic_store(&f_about, 1);
	FD_ZERO(&r);
	FD_SET(g_pipe[0], &r);
	n = select(g_pipe[0] + 1, &r, 0, 0, 0); /* never restarted, so a signal shows */
	if (n < 0 && errno == EINTR) fail("EINTR");
	CHECK(n == 1 && read(g_pipe[0], &c, 1) == 1);
	guest_stop_leave_host();
	(void)w;
}
static void w_feed(void *const *e, unsigned n)
{
	(void)e, (void)n;
	WAIT(!atomic_load(&g_w[0]->t->stop.pending));
	CHECK(write(g_pipe[1], "x", 1) == 1);
}
static void b_u7(struct worker *w)
{
	guest_stop_start(w->t);
	atomic_store(&w->ready, 1);
	WAIT(atomic_load(&f_go));
	block_in_select(w);
}
static int blocked_or_waiting_for_it(void)
{
	return atomic_load(&f_spun) || (atomic_load(&f_about) && blocked(g_w[0]->pthread));
}
static void h_u7(enum gs_point p, struct guest_thr *t)
{
	(void)t;
	if (p == GS_LEAVE_RUN_SPIN) atomic_store(&f_spun, 1);
	if (p == GS_BEFORE_KILL && !n_req++) {
		atomic_store(&f_go, 1); /* the thread leaves RUN before the signal is sent */
		WAIT(blocked_or_waiting_for_it());
	}
}
static void h_u12(enum gs_point p, struct guest_thr *t)
{
	(void)t;
	if (p == GS_LEAVE_RUN_SPIN) atomic_store(&f_spun, 1);
	if (p == GS_HANDLER_CLEARED && !n_deliver++) WAIT(atomic_load(&n_req) >= 2); /* the stopper acts in between */
	if (p == GS_HANDLER_DONE && !n_done++) atomic_store(&f_go, 1);
	if (p == GS_BEFORE_KILL && ++n_req == 2) WAIT(blocked_or_waiting_for_it());
	if (p == GS_ROUND && atomic_load(&n_req) == 1) WAIT(atomic_load(&n_deliver)); /* no second pass before it is in there */
	if (p == GS_FOREIGN) fail("late signal treated as foreign");
}
static void late_signal(void (*hook)(enum gs_point, struct guest_thr *))
{
	struct worker *a = spawn(b_u7);
	WAIT(atomic_load(&a->ready));
	g_hook = hook;
	g_window = w_feed;
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	join(a);
	CHECK(n_flush == 1);
	CHECK(f_spun);
}
static void u7(void) { late_signal(h_u7); }
static void u12(void)
{
	late_signal(h_u12);
	CHECK(n_req >= 2);
}

/* ---- U13: one signal of ours outstanding at a time ---- */

static _Atomic int f_held, n_held_from;
static void b_miss_then_gate(struct worker *w)
{
	guest_stop_start(w->t);
	atomic_store(&w->ready, 1);
	WAIT(atomic_load(&n_done));
	while (!atomic_load(&w->leave)) guest_stop_gate();
}
static void h_u13(enum gs_point p, struct guest_thr *t)
{
	(void)t;
	if (p == GS_FOREIGN) fail("own signal treated as foreign");
	if (p == GS_HANDLER_DONE) n_done++;
	if (p == GS_HANDLER_TESTED) {
		if (++n_deliver == 1) {
			n_held_from = n_round;
			atomic_store(&f_held, 1);
			WAIT(atomic_load(&f_release));
		} else {
			atomic_store(&f_in_second, 1);
		}
	}
	if (p == GS_ROUND) {
		n_round++;
		/* three passes of the stopper with the handler held before it clears pending */
		if (atomic_load(&f_held) && !atomic_load(&f_release) && n_round >= n_held_from + 3) {
			const int sent_again = n_send > 1;
			atomic_store(&f_release, 1);
			if (sent_again) WAIT(atomic_load(&f_in_second));
		}
	}
}
static void u13(void)
{
	struct worker *a = spawn(b_miss_then_gate);
	WAIT(atomic_load(&a->ready));
	g_hook = h_u13;
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	CHECK(f_held && f_release);
	CHECK(n_flush == 1);
	stop_all(), join(a);
}

/* ---- U15: marked SIG with no signal on the way, just after the handler read RUN ---- */

static void h_u15(enum gs_point p, struct guest_thr *t)
{
	static _Atomic int unparked;
	(void)t;
	if (p == GS_HANDLER_UNPARKED && !unparked++) {
		atomic_store(&f_go, 1);
		WAIT(atomic_load(&n_send) >= 2); /* the second stop signals a thread that is momentarily RUN */
	}
	if (p == GS_HANDLER_TESTED && ++n_deliver == 2) {
		atomic_store(&f_in_second, 1);
		WAIT(atomic_load(&f_saw));
	}
	if (p == GS_SAW_PENDING && atomic_load(&f_in_second) && !atomic_load(&f_saw)) {
		atomic_store(&f_saw, 1);
		WAIT(atomic_load(&n_done) >= 2);
	}
	if (p == GS_HANDLER_DONE) n_done++;
}
static void u15(void)
{
	struct worker *a = spawn(b_translated);
	advances(a);
	g_hook = h_u15;
	g_window = window_quick;
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	WAIT(atomic_load(&f_go));
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	WAIT(atomic_load(&f_in_second));
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	CHECK(f_saw);
	CHECK(n_send >= 3);
	CHECK(n_flush == 3);
	advances(a);
	stop_all(), join(a);
}

static void on_alarm(int sig)
{
	(void)sig;
	static const char m[] = "fex_host: guest ran too long (alarm)\n";
	write(1, m, sizeof m - 1);
	_exit(70);
}

static const struct { const char *name; void (*fn)(void); } rows[] = {
	{ "U1", u1 }, { "U2", u2 }, { "U3", u3 }, { "U4", u4 }, { "U5", u5 }, { "U6", u6 }, { "U7", u7 },
	{ "U8", u8 }, { "U12", u12 }, { "U13", u13 }, { "U15", u15 },
};

int main(int argc, char **argv)
{
	static const struct guest_stop_engine engine = { cb_translated, cb_flush };
	if (argc == 2 && !strcmp(argv[1], "--rows")) {
		for (unsigned i = 0; i < sizeof rows / sizeof rows[0]; i++) puts(rows[i].name);
		return 0;
	}
	setvbuf(stdout, 0, _IOLBF, 0);
	signal(SIGALRM, on_alarm);
	alarm(60);
	for (unsigned i = 0; argc == 2 && i < sizeof rows / sizeof rows[0]; i++) {
		if (strcmp(argv[1], rows[i].name)) continue;
		g_row = rows[i].name;
		CHECK(!guest_stop_init(&engine));
		CHECK(!pipe(g_pipe));
		rows[i].fn();
		printf("ok %s checks=%lu\n", g_row, g_checks);
		return 0;
	}
	fprintf(stderr, "usage: guest_stop_unit ROW | --rows\n");
	return 2;
}
