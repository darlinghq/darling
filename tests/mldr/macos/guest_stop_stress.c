// SPDX-License-Identifier: GPL-3.0-only
/* S1: free-running stress of the product build of guest_stop.c, without hooks. Threads mix translated code, the host, the
 * compile gate and stops of their own, exit and come back; the flush callback checks that no translated code advances
 * inside the window. Usage: guest_stop_stress THREADS MILLISECONDS; more than GUEST_THR_MAX threads contend for slots. */
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#include "guest_stop.h"
#include "guest_thr.h"

#define NW 70
#define TRANSLATED __attribute__((section("__TEXT,__translated,regular,pure_instructions"), noinline))
extern const char tr_start[] __asm("section$start$__TEXT$__translated");
extern const char tr_end[] __asm("section$end$__TEXT$__translated");

static _Atomic uint64_t g_counter[NW];
static _Atomic int g_quit;
static _Atomic unsigned long g_stops, g_lives;

static uint64_t now_ns(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }

TRANSLATED static void run_translated(_Atomic uint64_t *counter, unsigned n)
{
	while (n--) atomic_fetch_add(counter, 1);
}

static int cb_translated(void *engine, uint64_t pc)
{
	(void)engine;
	return pc >= (uint64_t)(uintptr_t)tr_start && pc < (uint64_t)(uintptr_t)tr_end;
}

static void cb_flush(void *const *engines, unsigned n, uint64_t addr, uint64_t len)
{
	uint64_t before[NW];
	(void)engines, (void)n, (void)addr, (void)len;
	for (unsigned i = 0; i < NW; i++) before[i] = g_counter[i];
	for (const uint64_t until = now_ns() + 20000; now_ns() < until;) {}
	for (unsigned i = 0; i < NW; i++) {
		if (g_counter[i] == before[i]) continue;
		printf("S1: counter moved during stop\n");
		fflush(stdout);
		_exit(1);
	}
	g_stops++;
}

static unsigned rnd(unsigned *s)
{
	*s ^= *s << 13;
	*s ^= *s >> 17;
	*s ^= *s << 5;
	return *s;
}

static void *worker(void *arg)
{
	const unsigned me = (unsigned)(uintptr_t)arg;
	unsigned seed = 2463534242u + me * 7919u;
	while (!g_quit) {
		guest_thr_lock();
		struct guest_thr *t = guest_thr_claim();
		if (t) t->engine = &g_counter[me];
		guest_thr_unlock();
		if (!t) {
			usleep(100 + rnd(&seed) % 500);
			continue;
		}
		guest_thr_set_current(t);
		t->pthread = pthread_self();
		guest_stop_start(t);
		g_lives++;
		for (unsigned k = 20 + rnd(&seed) % 200; k && !g_quit; k--) {
			const unsigned what = rnd(&seed) % 64;
			if (what == 0) { /* a stop from translated code's helpers: the thread goes on in translated code */
				guest_stop_code_change(0, 4096);
				run_translated(&g_counter[me], 2000);
			} else if (what == 1) { /* and from the syscall handler */
				guest_stop_enter_host();
				guest_stop_code_change(0, 4096);
				guest_stop_leave_host();
			} else if (what < 12) {
				guest_stop_enter_host();
				if (what < 4) usleep(rnd(&seed) % 100);
				else sched_yield();
				guest_stop_leave_host();
			} else if (what < 24) {
				guest_stop_gate();
			} else {
				run_translated(&g_counter[me], 100 + rnd(&seed) % 3000);
			}
		}
		guest_stop_enter_host();
		guest_thr_exit(t);
	}
	return 0;
}

static void on_alarm(int sig)
{
	(void)sig;
	static const char m[] = "fex_host: guest ran too long (alarm)\n";
	write(1, m, sizeof m - 1);
	_exit(70);
}

int main(int argc, char **argv)
{
	static const struct guest_stop_engine engine = { cb_translated, cb_flush };
	const unsigned n = argc > 1 ? (unsigned)atoi(argv[1]) : 8;
	const unsigned ms = argc > 2 ? (unsigned)atoi(argv[2]) : 1500;
	pthread_t p[NW];
	if (!n || n > NW || guest_stop_init(&engine)) return 2;
	signal(SIGALRM, on_alarm);
	alarm(60);
	for (unsigned i = 0; i < n; i++) if (pthread_create(&p[i], 0, worker, (void *)(uintptr_t)i)) return 2;
	for (const uint64_t until = now_ns() + ms * 1000000ull; now_ns() < until;) {
		guest_stop_code_change(0, 4096); /* a stopper with no slot */
		usleep(50);
	}
	g_quit = 1;
	for (unsigned i = 0; i < n; i++) pthread_join(p[i], 0);
	uint64_t ran = 0;
	for (unsigned i = 0; i < n; i++) ran += g_counter[i];
	if (g_stops < 50 || !ran || g_lives < n) {
		printf("S1: too little happened: stops=%lu lives=%lu\n", (unsigned long)g_stops, (unsigned long)g_lives);
		return 1;
	}
	printf("ok S1 threads=%u stops=%lu lives=%lu\n", n, (unsigned long)g_stops, (unsigned long)g_lives);
	return 0;
}
