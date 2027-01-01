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
static _Atomic int f_go, f_release, f_spun, f_about, f_saw, f_in_second, f_stage, f_unlocked, f_locked, f_exit, f_freed, f_prelock;
static _Atomic int n_flush, n_park, n_gatewait, n_deliver, n_done, n_send, n_req, n_round, n_stacked, n_fault;
static int g_pipe[2];
static pthread_mutex_t g_held = PTHREAD_MUTEX_INITIALIZER;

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

static volatile char *g_page;
__attribute__((noinline)) static void reprotect(void) { CHECK(!mprotect((void *)g_page, (size_t)getpagesize(), PROT_NONE)); }

TRANSLATED static void run_faulting(struct worker *w)
{
	while (!atomic_load(&w->leave)) {
		(void)*g_page;
		atomic_fetch_add(&w->counter, 1);
		reprotect();
	}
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

/* ---- U9: a thread exits while a stop is flushing its engine ---- */

static pthread_t g_exiting;
static void *exiting_main(void *arg)
{
	struct worker *w = arg;
	struct guest_thr *t = w->t;
	guest_thr_set_current(t);
	t->pthread = pthread_self();
	guest_stop_start(t);
	guest_stop_enter_host();
	atomic_store(&w->ready, 1);
	WAIT(atomic_load(&f_exit));
	atomic_store(&f_prelock, 1);
	guest_thr_exit(t);
	free(w);
	atomic_store(&f_freed, 1);
	return 0;
}
static void w_u9(void *const *engines, unsigned n)
{
	CHECK(n == 1);
	atomic_store(&f_exit, 1);
	WAIT(atomic_load(&f_freed) || (atomic_load(&f_prelock) && blocked(g_exiting)));
	CHECK(((volatile struct worker *)engines[0])->magic == 0x51d);
}
static void u9(void)
{
	struct worker *w = calloc(1, sizeof *w);
	w->magic = 0x51d;
	guest_thr_lock();
	w->t = guest_thr_claim();
	w->t->engine = w;
	guest_thr_unlock();
	CHECK(!pthread_create(&g_exiting, 0, exiting_main, w));
	WAIT(atomic_load(&w->ready));
	g_window = w_u9;
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	CHECK(!pthread_join(g_exiting, 0));
	CHECK(n_flush == 1 && f_freed);
}

/* ---- U10: a second stop before a parked thread is back ---- */

static void h_u10(enum gs_point p, struct guest_thr *t)
{
	static _Atomic int woke;
	(void)t;
	if (p == GS_HANDLER_WOKE && !woke++) WAIT(atomic_load(&f_release));
}
static void w_u10(void *const *e, unsigned n)
{
	struct worker *a = g_w[0];
	const uint64_t c = atomic_load(&a->counter);
	(void)e, (void)n;
	if (atomic_load(&f_stage) == 2) {
		atomic_store(&f_release, 1);
		WAIT(atomic_load(&n_park) >= 2 || atomic_load(&a->counter) != c);
		if (atomic_load(&a->counter) != c) fail("counter moved during stop");
	}
	window_check(2);
}
static void u10(void)
{
	struct worker *a = spawn(b_translated);
	advances(a);
	g_hook = h_u10;
	g_window = w_u10;
	atomic_store(&f_stage, 1);
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	atomic_store(&f_stage, 2);
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	CHECK(n_flush == 2);
	CHECK(n_park >= 2);
	advances(a);
	stop_all(), join(a);
}

/* ---- rows that end in a death: the scenario runs in a child ---- */

static char g_out[4096];
static int in_child(void (*fn)(void))
{
	int p[2], st;
	size_t n = 0;
	ssize_t r;
	pid_t pid;
	CHECK(!pipe(p));
	fflush(stdout);
	pid = fork();
	CHECK(pid >= 0);
	if (!pid) {
		alarm(60);
		dup2(p[1], 1);
		dup2(p[1], 2);
		fn();
		fflush(stdout);
		_exit(0);
	}
	close(p[1]);
	while (n < sizeof g_out - 1 && (r = read(p[0], g_out + n, sizeof g_out - 1 - n)) > 0) n += (size_t)r;
	g_out[n] = 0;
	close(p[0]);
	CHECK(waitpid(pid, &st, 0) == pid);
	return st;
}
/* the child did not die the way the row expects: what it printed is the row's result */
static void expect(int ok)
{
	g_checks++;
	if (ok) return;
	fputs(g_out, stdout);
	if (!g_out[0]) printf("%s: ERROR the child ended without the expected death or a message\n", g_row);
	fflush(stdout);
	_exit(1);
}

static void b_never_stops(struct worker *w)
{
	guest_stop_start(w->t);
	atomic_store(&w->ready, 1);
	for (;;) sched_yield();
}
static void w_returned(void *const *e, unsigned n)
{
	(void)e, (void)n;
	fail("stop returned with a running thread");
}
static void c_u11(void)
{
	spawn(b_translated); /* thread 1 parks; thread 2 is the one to name */
	struct worker *a = spawn(b_never_stops);
	WAIT(atomic_load(&a->ready));
	g_window = w_returned;
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
}
static void u11(void)
{
	const uint64_t from = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
	const int st = in_child(c_u11);
	const uint64_t ms = (clock_gettime_nsec_np(CLOCK_UPTIME_RAW) - from) / 1000000;
	expect(WIFEXITED(st) && WEXITSTATUS(st) == 70 && strstr(g_out, "did not stop"));
	if (ms < GS_TIMEOUT_MS) fail("died before the timeout");
	if (!strstr(g_out, "guest thread 2 did not stop")) fail("died naming another thread");
}

static void c_foreign_no_slot(void)
{
	kill(getpid(), SIGEMT);
	fail("survived a foreign SIGEMT");
}
static void c_foreign_slot(void)
{
	guest_thr_lock();
	struct guest_thr *t = guest_thr_claim();
	guest_thr_unlock();
	t->pthread = pthread_self();
	guest_thr_set_current(t);
	kill(getpid(), SIGEMT);
	fail("survived a foreign SIGEMT");
}
static void u14(void)
{
	int st = in_child(c_foreign_no_slot);
	expect(WIFSIGNALED(st) && WTERMSIG(st) == SIGEMT);
	st = in_child(c_foreign_slot);
	expect(WIFSIGNALED(st) && WTERMSIG(st) == SIGEMT);
}

static void b_u17(struct worker *w)
{
	guest_stop_start(w->t);
	atomic_store(&w->ready, 1);
	WAIT(atomic_load(&f_go));
	guest_stop_enter_host(); /* a signal that was never sent keeps it here */
}
static int k_u17(struct guest_thr *t)
{
	atomic_store(&f_go, 1);
	WAIT(atomic_load(&t->stop.state) == GUEST_STOP_HOST);
	return ESRCH;
}
static void w_nodelivery(void *const *e, unsigned n)
{
	(void)e, (void)n;
	fail("stop returned without a delivery");
}
static void c_u17(void)
{
	struct worker *a = spawn(b_u17);
	WAIT(atomic_load(&a->ready));
	g_kill = k_u17;
	g_window = w_nodelivery;
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
}
static void u17(void)
{
	const int st = in_child(c_u17);
	expect(WIFEXITED(st) && WEXITSTATUS(st) == 70 && strstr(g_out, "could not be signalled"));
}

/* ---- U16, X7: faults and stops ---- */

static _Atomic int f_armed, f_inside, n_entry, n_delivered;
static void on_fault(int sig, siginfo_t *si, void *uc)
{
	uint64_t pc, a0, a2;
	if (guest_stop_fault_entry(sig, uc)) {
		n_stacked++;
		return;
	}
	ha_stop_interrupted(uc, &pc, &a0, &a2);
	if ((char *)si->si_addr != (char *)g_page || !is_translated(pc)) {
		char m[128];
		const int n = snprintf(m, sizeof m, "fex_host: guest memory fault: signal %d, pc in JIT code buffer: 0\n", sig);
		write(1, m, (size_t)n);
		_exit(70);
	}
	n_fault++;
	if (atomic_load(&f_armed)) { /* X7: stay in the handler until a stop signal has been taken here */
		const int me = ++n_entry;
		atomic_store(&f_inside, 1);
		WAIT(atomic_load(&n_delivered) >= me || !atomic_load(&f_armed));
		atomic_store(&f_inside, 0);
	}
	mprotect((void *)g_page, (size_t)getpagesize(), PROT_READ);
	guest_stop_fault_gate(uc);
}
static void b_faulting(struct worker *w)
{
	guest_stop_start(w->t);
	atomic_store(&w->ready, 1);
	run_faulting(w);
}
static struct worker *start_faulting(void)
{
	struct sigaction sa;
	g_page = mmap(0, (size_t)getpagesize(), PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
	CHECK(g_page != MAP_FAILED);
	memset(&sa, 0, sizeof sa);
	sa.sa_sigaction = on_fault;
	sa.sa_flags = SA_SIGINFO;
	sigemptyset(&sa.sa_mask);
	CHECK(!sigaction(SIGBUS, &sa, 0) && !sigaction(SIGSEGV, &sa, 0));
	struct worker *a = spawn(b_faulting);
	advances(a);
	return a;
}
static void w_quick0(void *const *e, unsigned n) { (void)e, (void)n; window_check(0); }
static void u16(void)
{
	struct worker *a = start_faulting();
	int stops = 0;
	g_window = w_quick0;
	while ((n_stacked < 50 || n_fault <= 100) && stops < 200000) {
		guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
		stops++;
		advances(a);
	}
	printf("U16: %d stops, %d stacked deliveries, %d faults\n", stops, n_stacked, n_fault);
	if (n_stacked < 20) fail("too few stacked deliveries to say anything");
	CHECK(n_fault > 100);
	stop_all(), join(a);
}
static void h_x7(enum gs_point p, struct guest_thr *t)
{
	static int used; /* the stopper's thread only */
	if (p == GS_BEFORE_KILL && atomic_load(&f_armed)) {
		/* or it has left RUN on its own, and then it waits for this signal */
		WAIT((atomic_load(&f_inside) && atomic_load(&n_entry) != used) || atomic_load(&t->stop.state) != GUEST_STOP_SIG);
		used = n_entry;
	}
	if (p == GS_HANDLER_DONE && atomic_load(&f_inside)) atomic_store(&n_delivered, atomic_load(&n_entry));
}
static void x7(void)
{
	struct worker *a = start_faulting();
	g_hook = h_x7;
	g_window = window_quick;
	atomic_store(&f_armed, 1);
	for (int i = 0; i < 10; i++) {
		WAIT(atomic_load(&f_inside)); /* a stop that finds it at a gate would test nothing */
		guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	}
	CHECK(n_flush == 10);
	CHECK(n_delivered > 0);
	CHECK(n_park == 0);
	atomic_store(&f_armed, 0);
	stop_all(), join(a);
}

/* ---- X1: a thread that was asked to park starts a stop of its own, and another begins right after it ---- */

static void b_x1(struct worker *w)
{
	guest_stop_start(w->t);
	atomic_store(&w->ready, 1);
	WAIT(atomic_load(&f_go));
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	run_translated(w);
}
static void h_x1(enum gs_point p, struct guest_thr *t)
{
	if (p == GS_LEAVE_RUN_SPIN) atomic_store(&f_spun, 1);
	if (p == GS_BEFORE_KILL && !n_req++) {
		atomic_store(&f_go, 1);
		WAIT(atomic_load(&f_spun)); /* it has left SIG for STOPPER */
	}
	if (p == GS_UNLOCKED && t) {
		atomic_store(&f_unlocked, 1);
		WAIT(atomic_load(&f_release));
	}
}
static void w_x1(void *const *e, unsigned n)
{
	struct worker *a = g_w[0];
	(void)e, (void)n;
	if (atomic_load(&f_stage) != 2) return;
	atomic_store(&f_release, 1);
	WAIT(state_of(a) == GUEST_STOP_GATE || atomic_load(&a->counter));
	window_check(2);
}
static void x1(void)
{
	struct worker *a = spawn(b_x1);
	WAIT(atomic_load(&a->ready));
	g_hook = h_x1;
	g_window = w_x1;
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	WAIT(atomic_load(&f_unlocked));
	atomic_store(&f_stage, 2);
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	CHECK(n_flush == 3);
	advances(a);
	stop_all(), join(a);
}

/* ---- X2: a second stop before a thread at a gate is back ---- */

static void h_x2(enum gs_point p, struct guest_thr *t)
{
	static _Atomic int woke;
	(void)t;
	if (p == GS_GATE_WAIT) n_gatewait++;
	if (p == GS_GATE_WOKE && !woke++) WAIT(atomic_load(&f_release));
}
static void w_x2(void *const *e, unsigned n)
{
	struct worker *a = g_w[0];
	(void)e, (void)n;
	if (atomic_load(&f_stage) == 1) {
		atomic_store(&f_go, 1);
		WAIT(atomic_load(&n_gatewait) >= 1);
	} else {
		atomic_store(&f_release, 1);
		WAIT(atomic_load(&n_gatewait) >= 2 || atomic_load(&a->counter));
	}
	window_check(2);
}
static void x2(void)
{
	struct worker *a = spawn(b_from_host);
	WAIT(atomic_load(&a->ready));
	g_hook = h_x2;
	g_window = w_x2;
	atomic_store(&f_stage, 1);
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	atomic_store(&f_stage, 2);
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	CHECK(n_flush == 2);
	advances(a);
	stop_all(), join(a);
}

/* ---- X3: end wakes the parked; X5: it flushes before it does ---- */

static void w_asleep(void *const *e, unsigned n)
{
	(void)e, (void)n;
	WAIT(atomic_load(&n_park) && blocked(g_w[0]->pthread));
}
static void x3(void)
{
	struct worker *a = spawn(b_translated);
	advances(a);
	g_window = w_asleep;
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	const uint64_t c = atomic_load(&a->counter);
	const uint64_t until = clock_gettime_nsec_np(CLOCK_UPTIME_RAW) + 5000000000ull;
	while (atomic_load(&a->counter) == c) {
		if (clock_gettime_nsec_np(CLOCK_UPTIME_RAW) > until) fail("a parked thread was not resumed");
		sched_yield();
	}
	g_checks++;
	stop_all(), join(a);
}
static void w_long(void *const *e, unsigned n) { (void)e, (void)n; window_check(100); }
static void x5(void)
{
	struct worker *a = spawn(b_translated);
	advances(a);
	g_window = w_long;
	for (int i = 0; i < 3; i++) guest_stop_code_change(CHANGE_AT, CHANGE_LEN), advances(a);
	CHECK(n_flush == 3);
	stop_all(), join(a);
}

/* ---- X4, X8: a stop requested by a guest thread ---- */

static void w_x4(void *const *engines, unsigned n)
{
	CHECK(n <= 1);
	if (n != 1 || engines[0] != g_w[0]) fail("the caller's engine was not flushed");
}
static void b_x4(struct worker *w)
{
	guest_stop_start(w->t);
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
}
static void x4(void)
{
	g_window = w_x4;
	struct worker *a = spawn(b_x4);
	join(a);
	CHECK(n_flush == 1);
}
static void b_x8(struct worker *w)
{
	guest_stop_start(w->t);
	guest_stop_enter_host();
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	if (state_of(w) != GUEST_STOP_HOST) fail("a caller in the host was left running");
	g_checks++;
	guest_stop_leave_host();
}
static void x8(void)
{
	struct worker *a = spawn(b_x8);
	join(a);
	CHECK(n_flush == 1);
}

/* ---- X6: no thread is parked outside translated code, where it may hold a lock ---- */

static void b_x6(struct worker *w)
{
	guest_stop_start(w->t);
	CHECK(!pthread_mutex_lock(&g_held));
	atomic_store(&f_locked, 1);
	WAIT(atomic_load(&n_done));
	CHECK(!pthread_mutex_unlock(&g_held));
	run_translated(w);
}
static void w_x6(void *const *e, unsigned n)
{
	(void)e, (void)n;
	if (pthread_mutex_trylock(&g_held)) fail("a thread was parked holding a lock");
	pthread_mutex_unlock(&g_held);
	g_checks++;
}
static void x6(void)
{
	struct worker *a = spawn(b_x6);
	WAIT(atomic_load(&f_locked));
	g_hook = h_done;
	g_window = w_x6;
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	CHECK(n_flush == 1);
	advances(a);
	stop_all(), join(a);
}

/* ---- U18: a thread that starts with the stop signal blocked ---- */

static void b_masked(struct worker *w)
{
	sigset_t s;
	sigemptyset(&s);
	sigaddset(&s, SIGEMT);
	CHECK(!pthread_sigmask(SIG_BLOCK, &s, 0));
	b_translated(w);
}
static void u18(void)
{
	struct worker *a = spawn(b_masked);
	advances(a);
	g_window = window_quick;
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	CHECK(n_flush == 1 && n_park == 1);
	advances(a);
	stop_all(), join(a);
}

/* ---- U19: the whole process stopped for longer than the timeout, in the middle of a stop ---- */

static void b_late(struct worker *w)
{
	guest_stop_start(w->t);
	atomic_store(&w->ready, 1);
	WAIT(atomic_load(&f_go));
	guest_stop_enter_host();
}
static void h_u19(enum gs_point p, struct guest_thr *t)
{
	static int rounds; /* the stopper's thread only */
	(void)t;
	if (p != GS_ROUND) return;
	if (++rounds == 1) raise(SIGSTOP);
	if (rounds == 20) atomic_store(&f_go, 1); /* some passes after the process went on */
}
static void c_u19(void)
{
	struct worker *a = spawn(b_late);
	WAIT(atomic_load(&a->ready));
	g_hook = h_u19;
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	CHECK(n_flush == 1);
	join(a);
}
static void u19(void)
{
	int st;
	pid_t pid;
	fflush(stdout);
	pid = fork();
	CHECK(pid >= 0);
	if (!pid) {
		alarm(60);
		c_u19();
		_exit(0);
	}
	CHECK(waitpid(pid, &st, WUNTRACED) == pid && WIFSTOPPED(st));
	usleep((GS_TIMEOUT_MS + 500) * 1000); /* the time that must not count */
	CHECK(!kill(pid, SIGCONT));
	CHECK(waitpid(pid, &st, 0) == pid);
	if (!WIFEXITED(st) || WEXITSTATUS(st)) fail("a stopped process counted against the timeout");
}

/* ---- U20, U21: the flags the handler is installed with ---- */

static void b_blocked_in_run(struct worker *w)
{
	char c;
	ssize_t r;
	guest_stop_start(w->t);
	atomic_store(&w->ready, 1);
	r = read(g_pipe[0], &c, 1); /* host code still counted as RUN, as a fault handler's may be */
	if (r < 0 && errno == EINTR) fail("EINTR in a blocked read");
	CHECK(r == 1);
}
static void h_u20(enum gs_point p, struct guest_thr *t)
{
	(void)t;
	if (p == GS_BEFORE_KILL && !n_req++) WAIT(blocked(g_w[0]->pthread));
	if (p == GS_HANDLER_DONE && !n_done++) CHECK(write(g_pipe[1], "x", 1) == 1);
}
static void u20(void)
{
	struct worker *a = spawn(b_blocked_in_run);
	WAIT(atomic_load(&a->ready));
	g_hook = h_u20;
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	join(a);
	CHECK(n_flush == 1 && n_done >= 1);
}

static char g_altstack[1 << 16];
static void b_altstack(struct worker *w)
{
	stack_t ss = { .ss_sp = g_altstack, .ss_size = sizeof g_altstack };
	CHECK(!sigaltstack(&ss, 0));
	b_translated(w);
}
static void h_u21(enum gs_point p, struct guest_thr *t)
{
	char here;
	(void)t;
	if (p != GS_HANDLER_TESTED) return;
	if ((uintptr_t)&here - (uintptr_t)g_altstack >= sizeof g_altstack) fail("handler not on the alternate stack");
	atomic_store(&f_saw, 1);
}
static void u21(void)
{
	struct worker *a = spawn(b_altstack);
	advances(a);
	g_hook = h_u21;
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	CHECK(f_saw);
	advances(a);
	stop_all(), join(a);
}

/* ---- U22: a stop inside a stop ---- */

static void b_nested(struct worker *w)
{
	guest_stop_start(w->t);
	guest_stop_begin();
	atomic_store(&f_about, 1);
	guest_stop_begin();
	fail("a stop inside a stop returned");
}
static void c_u22(void)
{
	struct worker *a = spawn(b_nested);
	WAIT(atomic_load(&f_about));
	for (int seen = 0; seen < 20; seen = blocked(a->pthread) ? seen + 1 : 0) usleep(5000);
	fail("a nested stop was not refused");
}
static void u22(void)
{
	const int st = in_child(c_u22);
	expect(WIFEXITED(st) && WEXITSTATUS(st) == 70 && strstr(g_out, "guest thread 1 started a stop inside a stop"));
}

/* ---- U23: the signal is taken between the RUN store and the gate of a new thread ---- */

static _Atomic int f_named, f_gw;
static void b_keeps_the_stop_waiting(struct worker *w)
{
	guest_stop_start(w->t);
	atomic_store(&w->ready, 1);
	WAIT(atomic_load(&f_gw)); /* host code in RUN */
	guest_stop_enter_host();
}
static void b_masked_late(struct worker *w)
{
	sigset_t s;
	sigemptyset(&s);
	sigaddset(&s, SIGEMT);
	CHECK(!pthread_sigmask(SIG_BLOCK, &s, 0));
	atomic_store(&w->ready, 1);
	WAIT(atomic_load(&f_go));
	guest_stop_start(w->t);
}
static void h_u23(enum gs_point p, struct guest_thr *t)
{
	if (p == GS_ROUND) atomic_store(&f_go, 1);
	if (p == GS_BACK_IN_RUN && atomic_load(&f_go) && t == g_w[1]->t) WAIT(atomic_load(&f_named));
	if (p == GS_BEFORE_KILL && t == g_w[1]->t) atomic_store(&f_named, 1);
	if (p == GS_GATE_WAIT && t == g_w[1]->t) atomic_store(&f_gw, 1);
}
static void u23(void)
{
	struct worker *b = spawn(b_keeps_the_stop_waiting), *a = spawn(b_masked_late);
	WAIT(atomic_load(&b->ready) && atomic_load(&a->ready));
	g_hook = h_u23;
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	join(a), join(b);
	CHECK(f_named && f_gw);
	CHECK(n_flush == 1);
}

/* ---- F1, F2: the fault handler's two calls, on made-up contexts ---- */

static ucontext_t *forged(uint64_t pc, uint64_t a0, uint64_t a2)
{
	static ucontext_t uc;
	static __typeof__(*uc.uc_mcontext) mc;
	uc.uc_mcontext = &mc;
	ha_stop_forge(&uc, pc, a0, a2);
	return &uc;
}
static uint64_t stop_handler(void)
{
	struct sigaction sa;
	CHECK(!sigaction(SIGEMT, 0, &sa));
	return (uint64_t)(uintptr_t)sa.sa_sigaction;
}
static void f1(void)
{
	static struct worker self;
	const uint64_t h = stop_handler(), tr = (uint64_t)(uintptr_t)tr_start, no = (uint64_t)(uintptr_t)tr_end + 64;
	guest_thr_lock();
	struct guest_thr *t = guest_thr_claim();
	t->engine = &self;
	guest_thr_unlock();
	guest_thr_set_current(t);
	static const int faults[] = { SIGSEGV, SIGBUS, SIGILL, SIGTRAP };
	for (unsigned i = 0; i < 4; i++) CHECK(guest_stop_fault_entry(faults[i], forged(no, h, SIGEMT)) == 1);
	CHECK(guest_stop_fault_entry(SIGALRM, forged(no, h, SIGEMT)) == 0);
	CHECK(guest_stop_fault_entry(SIGSEGV, forged(tr, h, SIGEMT)) == 0);
	CHECK(guest_stop_fault_entry(SIGSEGV, forged(no, h, SIGBUS)) == 0);
	CHECK(guest_stop_fault_entry(SIGSEGV, forged(no, h + 4, SIGEMT)) == 0);
	CHECK(guest_stop_fault_entry(SIGSEGV, forged(h, 0, 0)) == 1);
}

static void b_fault_in_host_code(struct worker *w)
{
	guest_stop_start(w->t);
	atomic_store(&w->ready, 1);
	WAIT(atomic_load(&f_go));
	guest_stop_fault_gate(forged((uint64_t)(uintptr_t)tr_end + 64, 0, 0));
	atomic_store(&f_saw, 1);
	guest_stop_enter_host();
}
static void w_f2(void *const *e, unsigned n)
{
	(void)e, (void)n;
	WAIT(atomic_load(&f_saw) || state_of(g_w[0]) == GUEST_STOP_GATE);
	if (!atomic_load(&f_saw)) fail("fault_gate gated outside translated code");
	g_checks++;
}
static void f2(void)
{
	struct worker *a = spawn(b_fault_in_host_code);
	WAIT(atomic_load(&a->ready));
	g_hook = h_u5; /* the stop has begun once it is about to signal */
	g_window = w_f2;
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	CHECK(n_flush == 1);
	join(a);
}

/* ---- T2: the last slot ---- */

static void w_t2(void *const *engines, unsigned n)
{
	int last = 0;
	if (n != GUEST_THR_MAX) fail("flush did not get every engine");
	for (unsigned i = 0; i < n; i++) last |= engines[i] == g_w[0];
	if (!last) fail("the last slot's engine was not flushed");
	window_check(2);
}
static void t2(void)
{
	static struct worker idle[GUEST_THR_MAX - 1]; /* NEW threads: counted as stopped, with engines */
	struct guest_thr *first[GUEST_THR_MAX - 1];
	guest_thr_lock();
	for (int i = 0; i < GUEST_THR_MAX - 1; i++) {
		first[i] = guest_thr_claim();
		CHECK(first[i]);
		first[i]->engine = &idle[i];
	}
	guest_thr_unlock();
	struct worker *a = spawn(b_translated); /* slot 63 */
	CHECK(a->t == guest_thr_slot(GUEST_THR_MAX - 1));
	advances(a);
	g_window = w_t2;
	guest_stop_code_change(CHANGE_AT, CHANGE_LEN);
	CHECK(n_flush == 1 && n_park == 1);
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
	{ "U1", u1 }, { "U2", u2 }, { "U3", u3 }, { "U4", u4 }, { "U5", u5 }, { "U6", u6 }, { "U7", u7 }, { "U8", u8 },
	{ "U9", u9 }, { "U10", u10 }, { "U11", u11 }, { "U12", u12 }, { "U13", u13 }, { "U14", u14 }, { "U15", u15 },
	{ "U16", u16 }, { "U17", u17 }, { "X1", x1 }, { "X2", x2 }, { "X3", x3 }, { "X4", x4 }, { "X5", x5 }, { "X6", x6 },
	{ "X7", x7 }, { "X8", x8 }, { "U18", u18 }, { "U19", u19 }, { "U20", u20 }, { "U21", u21 }, { "U22", u22 }, { "F1", f1 },
	{ "F2", f2 }, { "T2", t2 }, { "U23", u23 },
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
