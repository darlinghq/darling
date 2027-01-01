/* SPDX-License-Identifier: GPL-3.0-only */
/* The protocol is in guest_stop.h. All accesses to state, pending and the epoch are sequentially consistent: of a thread
 * that stores RUN and then reads the epoch, and a stopper that bumps the epoch and then reads states, one sees the other.
 * No test row can see a missing instruction barrier (isb or cpuid). */
#include "guest_stop.h"

#include <errno.h>
#include <sched.h>
#include <signal.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "guest_thr.h"
#include "host/ha_trap.h"
#include "host/ha_stop.h"

#ifdef GUEST_STOP_TEST
#include "guest_stop_hooks.h"
#else
#define GS_HOOK(point, t) ((void)0)
#define GS_KILL(t) pthread_kill((t)->pthread, HA_STOP_SIGNAL)
#define GS_TIMEOUT_MS 5000
#endif

static struct guest_stop_engine g_engine;
static _Atomic uint32_t g_epoch; /* odd while a stop is in progress; also the word the stopped threads sleep on */
static uint32_t g_prev;          /* the stopper's state before begin; table lock */

/* write(2) only: a thread that will not stop may hold a stdio or allocator lock */
static void die(uint32_t id, const char *what)
{
	char msg[128], num[12];
	unsigned n = 0, d = 0;
	const char *a = "fex_host: stop-the-world: guest thread ";
	while (*a) msg[n++] = *a++;
	do num[d++] = (char)('0' + id % 10); while ((id /= 10));
	while (d) msg[n++] = num[--d];
	msg[n++] = ' ';
	while (*what && n < sizeof msg - 1) msg[n++] = *what++;
	msg[n++] = '\n';
	sys_write(2, msg, n);
	sys_exit(70);
}

/* The only way out of RUN: a signal already sent is taken here, so a later blocking call cannot get a stray EINTR. */
static uint32_t leave_run(struct guest_thr *t, uint32_t to)
{
	uint32_t old = atomic_exchange(&t->stop.state, to);
	while (atomic_load(&t->stop.pending)) {
		GS_HOOK(GS_LEAVE_RUN_SPIN, t);
		sched_yield();
	}
	return old;
}

/* from RUN (or SIG): returns once no stop is in progress */
static void gate(struct guest_thr *t)
{
	uint32_t e;
	while ((e = atomic_load(&g_epoch)) & 1) {
		leave_run(t, GUEST_STOP_GATE);
		GS_HOOK(GS_GATE_WAIT, t);
		while (atomic_load(&g_epoch) == e) ha_stop_wait(&g_epoch, e);
		GS_HOOK(GS_GATE_WOKE, t);
		atomic_store(&t->stop.state, GUEST_STOP_RUN);
	}
	ha_stop_barrier();
}

static void leave_host(struct guest_thr *t)
{
	atomic_store(&t->stop.state, GUEST_STOP_RUN);
	GS_HOOK(GS_BACK_IN_RUN, t);
	gate(t);
}

void guest_stop_start(struct guest_thr *t)
{
	/* a mask inherited over exec or pthread_create must not block it: leave_run would spin for ever */
	sigset_t s;
	sigemptyset(&s);
	sigaddset(&s, HA_STOP_SIGNAL);
	pthread_sigmask(SIG_UNBLOCK, &s, NULL);
	leave_host(t);
}

void guest_stop_enter_host(void)
{
	struct guest_thr *t = guest_thr_current();
	if (t) leave_run(t, GUEST_STOP_HOST);
}

void guest_stop_leave_host(void)
{
	struct guest_thr *t = guest_thr_current();
	if (t) leave_host(t);
}

void guest_stop_gate(void)
{
	struct guest_thr *t = guest_thr_current();
	if (t) gate(t);
}

static int translated_at(const struct guest_thr *t, uint64_t pc)
{
	return t && t->engine && g_engine.translated(t->engine, pc);
}

static void stop_signal(struct guest_thr *t, void *uc)
{
	uint64_t pc, a0, a2;
	uint32_t e, sig = GUEST_STOP_SIG;
	GS_HOOK(GS_HANDLER_TESTED, t);
	atomic_store(&t->stop.pending, 0); /* first, before any state change */
	GS_HOOK(GS_HANDLER_CLEARED, t);
	if (atomic_load(&t->stop.state) != GUEST_STOP_SIG) return; /* never CAS on a state read later */
	ha_stop_interrupted(uc, &pc, &a0, &a2);
	if (((e = atomic_load(&g_epoch)) & 1) && translated_at(t, pc)) {
		do {
			atomic_store(&t->stop.state, GUEST_STOP_PARK);
			GS_HOOK(GS_PARKING, t);
			while (atomic_load(&g_epoch) == e) ha_stop_wait(&g_epoch, e);
			GS_HOOK(GS_HANDLER_WOKE, t);
			atomic_store(&t->stop.state, GUEST_STOP_RUN);
			GS_HOOK(GS_HANDLER_UNPARKED, t);
			e = atomic_load(&g_epoch);
		} while (e & 1);
		ha_stop_barrier();
	} else {
		atomic_compare_exchange_strong(&t->stop.state, &sig, GUEST_STOP_RUN); /* missed: the stopper signals again */
	}
}

static void on_stop_signal(int sig, siginfo_t *si, void *uc)
{
	struct guest_thr *t = guest_thr_current();
	(void)sig;
	(void)si;
	if (!t || !atomic_load(&t->stop.pending)) {
		/* not ours, such as a guest's kill(getpid(), SIGEMT): end the process, as macOS would */
		GS_HOOK(GS_FOREIGN, t);
		signal(HA_STOP_SIGNAL, SIG_DFL);
		raise(HA_STOP_SIGNAL);
		return;
	}
	stop_signal(t, uc);
	GS_HOOK(GS_HANDLER_DONE, t);
}

int guest_stop_init(const struct guest_stop_engine *engine)
{
	struct sigaction sa;
	int r = guest_thr_init();
	if (r) return r;
	g_engine = *engine;
	memset(&sa, 0, sizeof sa);
	sa.sa_sigaction = on_stop_signal;
	sa.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESTART;
	sigemptyset(&sa.sa_mask);
	return sigaction(HA_STOP_SIGNAL, &sa, NULL) ? errno : 0;
}

/* The second test is the QUIRK in host/ha_stop.h: the context a fault handler gets when a stop signal was stacked under it.
 * A context at the handler's own first instruction is the same case seen one step later. Test: guest_stop_unit U16. */
int guest_stop_fault_entry(int sig, const void *uc)
{
	uint64_t pc, a0, a2;
	/* a SIGALRM that arrives with the stop signal is stacked on it like a fault, and would be lost */
	if (sig != SIGSEGV && sig != SIGBUS && sig != SIGILL && sig != SIGTRAP) return 0;
	ha_stop_interrupted(uc, &pc, &a0, &a2);
	if (translated_at(guest_thr_current(), pc)) return 0;
	return (a0 == (uint64_t)(uintptr_t)on_stop_signal && a2 == HA_STOP_SIGNAL) || pc == (uint64_t)(uintptr_t)on_stop_signal;
}

void guest_stop_fault_gate(const void *uc)
{
	uint64_t pc, a0, a2;
	struct guest_thr *t = guest_thr_current();
	ha_stop_interrupted(uc, &pc, &a0, &a2);
	if (translated_at(t, pc)) gate(t);
}

/* wait until every other slot is in a state that counts as stopped. Table lock held, epoch odd. */
static void stop_others(const struct guest_thr *self)
{
	/* Time waited, not a deadline: while the process is stopped (SIGSTOP, Ctrl-Z) the clock runs and nobody can park,
	 * so one gap between two passes counts as 100 ms at most. */
	uint64_t last = clock_gettime_nsec_np(CLOCK_UPTIME_RAW), waited = 0;
	unsigned us = 10;
	for (unsigned round = 0;; round++) {
		uint32_t waiting = 0;
		for (unsigned i = 0; i < GUEST_THR_MAX; i++) {
			struct guest_thr *t = guest_thr_slot(i);
			uint32_t s;
			if (!t->used || t == self) continue;
			s = atomic_load(&t->stop.state);
			if (s != GUEST_STOP_RUN && s != GUEST_STOP_SIG) continue;
			waiting = t->id;
			if (!atomic_load(&t->stop.pending)) {
				atomic_store(&t->stop.pending, 1);
				if (atomic_compare_exchange_strong(&t->stop.state, &s, GUEST_STOP_SIG)) { /* from SIG: the last one missed */
					GS_HOOK(GS_BEFORE_KILL, t);
					if (GS_KILL(t) != 0) die(t->id, "could not be signalled"); /* pending would never clear */
				} else {
					atomic_store(&t->stop.pending, 0);
				}
			} else if (s == GUEST_STOP_RUN) { /* a signal is already on the way */
				GS_HOOK(GS_SAW_PENDING, t);
				atomic_compare_exchange_strong(&t->stop.state, &s, GUEST_STOP_SIG);
			}
		}
		GS_HOOK(GS_ROUND, NULL);
		if (!waiting) return;
		const uint64_t now = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
		waited += now - last < 100000000ull ? now - last : 100000000ull;
		last = now;
		if (waited > GS_TIMEOUT_MS * 1000000ull) die(waiting, "did not stop");
		if (round < 8) {
			sched_yield();
		} else {
			usleep(us);
			if (us < 1000) us *= 2;
		}
	}
}

void guest_stop_begin(void)
{
	struct guest_thr *self = guest_thr_current();
	/* before blocking: a second stopper must count as stopped */
	const uint32_t prev = self ? leave_run(self, GUEST_STOP_STOPPER) : GUEST_STOP_HOST;
	if (prev == GUEST_STOP_STOPPER) die(self->id, "started a stop inside a stop"); /* it would wait for its own lock */
	guest_thr_lock();
	g_prev = prev;
	atomic_fetch_add(&g_epoch, 1);
	stop_others(self);
}

void guest_stop_end(uint64_t addr, uint64_t len)
{
	struct guest_thr *self = guest_thr_current();
	const uint32_t prev = g_prev;
	void *engines[GUEST_THR_MAX];
	unsigned n = 0;
	for (unsigned i = 0; i < GUEST_THR_MAX; i++) {
		struct guest_thr *t = guest_thr_slot(i);
		if (t->used && t->engine) engines[n++] = t->engine;
	}
	g_engine.flush(engines, n, addr, len);
	atomic_fetch_add(&g_epoch, 1);
	ha_stop_wake_all(&g_epoch);
	guest_thr_unlock();
	GS_HOOK(GS_UNLOCKED, self);
	if (!self) return;
	/* SIG is RUN with a request pending: both may run translated code next, and another stop may have begun already */
	if (prev == GUEST_STOP_RUN || prev == GUEST_STOP_SIG) leave_host(self);
	else atomic_store(&self->stop.state, prev);
}

void guest_stop_code_change(uint64_t addr, uint64_t len)
{
	guest_stop_begin();
	guest_stop_end(addr, len);
}
