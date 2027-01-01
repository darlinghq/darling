// SPDX-License-Identifier: GPL-3.0-only
/* What macOS builds when a thread-directed SIGEMT and a synchronous fault are pending together: which handler's frame is
 * on top, and what the upper handler sees as the interrupted pc and argument registers. One thread faults in a loop, another
 * signals it, one SIGEMT outstanding at a time. Usage: guest_stop_probe none|unmapped|ill [faults]. "ill" is the trap instruction of the host. */
#include <dlfcn.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "host/ha_stop.h"

static char *g_page;
static size_t g_size;
static _Atomic int g_pending, g_done;
static int g_sig; /* the synchronous signal seen */
static volatile unsigned long n_fault; /* the sender waits for it to move */
static unsigned long n_emt;
/* EMT frame below, fault frame on top: the fault handler's interrupted context is the start of the EMT delivery */
static volatile unsigned long n_under_tramp;
static unsigned long n_under_entry, n_under_args_elsewhere;
/* the other way round: the EMT handler's interrupted context is the start of the fault delivery */
static volatile unsigned long n_over_tramp;
static unsigned long n_over_entry, n_over_args_elsewhere;
static uint64_t g_under_pc, g_over_pc, g_under_a0, g_under_a2;
/* the first interrupted pc under a fault frame that carried the expected registers and was not a handler. Over a fault frame
 * the delivery can find the trampoline already some instructions in, so there the lowest pc seen is its entry */
static uint64_t g_tramp, g_over_tramp;

static void on_emt(int sig, siginfo_t *si, void *uc);
static void on_fault(int sig, siginfo_t *si, void *uc)
{
	uint64_t pc, a0, a2;
	ha_stop_interrupted(uc, &pc, &a0, &a2);
	g_sig = sig;
	n_fault++;
	if (a0 == (uint64_t)on_emt && a2 == SIGEMT) { /* return at once: the lower frame runs, the instruction faults again */
		if (!g_tramp && pc != (uint64_t)on_emt) g_tramp = pc;
		if (pc == g_tramp) n_under_tramp++;
		else if (pc == (uint64_t)on_emt) n_under_entry++;
		else n_under_args_elsewhere++;
		g_under_pc = pc, g_under_a0 = a0, g_under_a2 = a2;
		return;
	}
	if (pc == (uint64_t)on_emt || (g_tramp && pc == g_tramp)) { /* an entry without the expected registers */
		printf("unexpected: fault over entry pc=%#llx a0=%#llx a2=%llu\n", (unsigned long long)pc, (unsigned long long)a0, (unsigned long long)a2);
		_exit(3);
	}
	if (sig == SIGILL || sig == SIGTRAP) { printf("ill mode: not handled by returning\n"); _exit(3); }
	mprotect(g_page, g_size, PROT_READ);
}

static _Atomic unsigned long n_ill_skip;
static void on_ill(int sig, siginfo_t *si, void *uc);

static void on_emt(int sig, siginfo_t *si, void *uc)
{
	uint64_t pc, a0, a2;
	ha_stop_interrupted(uc, &pc, &a0, &a2);
	atomic_store(&g_pending, 0);
	n_emt++;
	if ((a0 == (uint64_t)on_fault || a0 == (uint64_t)on_ill) && (a2 == SIGBUS || a2 == SIGSEGV || a2 == SIGILL || a2 == SIGTRAP)) {
		if (pc == (uint64_t)on_fault || pc == (uint64_t)on_ill) n_over_entry++;
		else if (!g_over_tramp || pc < g_over_tramp) {
			n_over_args_elsewhere += n_over_tramp;
			g_over_tramp = pc;
			n_over_tramp = 1;
		} else if (pc == g_over_tramp) n_over_tramp++;
		else n_over_args_elsewhere++;
		g_over_pc = pc;
	}
}

/* the illegal instruction is two bytes (x86_64 ud2) or four (arm64 brk #0x1); the builtin gives either, and returning from
 * the handler reruns it, so the handler leaves by siglongjmp */
#include <setjmp.h>
static sigjmp_buf g_jb;
static void on_ill(int sig, siginfo_t *si, void *uc)
{
	uint64_t pc, a0, a2;
	ha_stop_interrupted(uc, &pc, &a0, &a2);
	g_sig = sig;
	n_fault++;
	if (a0 == (uint64_t)on_emt && a2 == SIGEMT) {
		if (!g_tramp && pc != (uint64_t)on_emt) g_tramp = pc;
		if (pc == g_tramp) n_under_tramp++;
		else if (pc == (uint64_t)on_emt) n_under_entry++;
		else n_under_args_elsewhere++;
		g_under_pc = pc;
		return;
	}
	atomic_fetch_add(&n_ill_skip, 1);
	siglongjmp(g_jb, 1);
}

static void *sender(void *arg)
{
	unsigned long last = 0;
	while (!atomic_load(&g_done)) {
		int zero = 0;
		if (n_fault == last) { sched_yield(); continue; } /* one signal per fault at most: the thread gets on */
		if (atomic_compare_exchange_strong(&g_pending, &zero, 1)) {
			last = n_fault;
			if (pthread_kill(*(pthread_t *)arg, SIGEMT)) { printf("pthread_kill failed\n"); _exit(3); }
		} else sched_yield();
	}
	return 0;
}

int main(int argc, char **argv)
{
	const char *mode = argc > 1 ? argv[1] : "none";
	const unsigned long rounds = argc > 2 ? strtoul(argv[2], 0, 10) : 100000;
	alarm(60);
	g_size = (size_t)getpagesize();
	g_page = mmap(0, g_size, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
	if (g_page == MAP_FAILED) return 2;
	struct sigaction sa;
	memset(&sa, 0, sizeof sa);
	sa.sa_flags = SA_SIGINFO | SA_RESTART;
	sa.sa_sigaction = on_emt;
	sigaction(SIGEMT, &sa, 0);
	sa.sa_sigaction = on_fault;
	sigaction(SIGBUS, &sa, 0);
	sigaction(SIGSEGV, &sa, 0);
	sa.sa_sigaction = on_ill;
	sigaction(SIGILL, &sa, 0);
	sigaction(SIGTRAP, &sa, 0);
	pthread_t self = pthread_self(), s;
	pthread_create(&s, 0, sender, &self);
	const int unmapped = !strcmp(mode, "unmapped"), ill = !strcmp(mode, "ill");
	volatile char *p = unmapped ? (volatile char *)16 : g_page;
	if (ill) {
		volatile unsigned long i = 0;
		sigsetjmp(g_jb, 1);
		if (i < rounds || (n_over_tramp < 20 && i < 100 * rounds)) i++, __builtin_trap(); /* SIGILL on x86_64 (ud2), SIGTRAP on arm64 (brk) */
	} else if (unmapped) { /* a load that always faults: skip it by jumping out */
		volatile unsigned long i = 0;
		struct sigaction u = sa;
		u.sa_sigaction = on_ill;
		sigaction(SIGBUS, &u, 0);
		sigaction(SIGSEGV, &u, 0);
		sigsetjmp(g_jb, 1);
		if (i < rounds || (n_under_tramp < 20 && i < 100 * rounds)) i++, (void)*p;
	} else {
		for (unsigned long i = 0; i < rounds || (n_under_tramp < 20 && i < 100 * rounds); i++) {
			(void)*p;
			mprotect(g_page, g_size, PROT_NONE);
		}
	}
	atomic_store(&g_done, 1);
	pthread_join(s, 0);
	Dl_info di = {0};
	const uint64_t entry = g_tramp ? g_tramp : g_over_tramp;
	const uint64_t seen = entry ? entry : g_under_pc ? g_under_pc : g_over_pc;
	dladdr((void *)seen, &di);
	printf("mode=%s sig=%d fault_deliveries=%lu emt=%lu under(EMT frame first, fault on top): sigtramp=%lu handler_entry=%lu elsewhere=%lu"
	       " over(fault first, EMT on top): sigtramp=%lu handler_entry=%lu elsewhere=%lu pc=%#llx=%s+%llu\n",
	       mode, g_sig, n_fault, n_emt, n_under_tramp, n_under_entry, n_under_args_elsewhere, n_over_tramp, n_over_entry,
	       n_over_args_elsewhere, (unsigned long long)seen, di.dli_sname ? di.dli_sname : "?",
	       (unsigned long long)(entry ? entry - (uint64_t)di.dli_saddr : 0));
	return 0;
}
