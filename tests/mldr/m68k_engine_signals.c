// Copyright (C) 2026 Darling contributors
//
// Host-side test of the 68k engine's fault guard against signals that are not the guest's faults (macOS arm64, where the engine
// runs in a window of the host's address space). Darwin gives a SIGSEGV that pthread_kill sends si_code 2 and, after a thread
// took a hard fault, that fault's address: a stale one, which can lie in a window. Three threads run the engine, each with its
// own window, and alternate a real guest fault with a spin that the budget ends; a fourth thread, that never runs the engine,
// faults in the first window and sends SIGSEGV to the others all the while. No spin may end as FAULT, and no run may report a
// fault address that is not the one it made. A kill that arrives with an si_addr inside the receiving thread's own window, past
// its first 64 KiB, is the one the engine would take for a fault if it took SIGSEGV (it may do so without a visible harm, when
// the kill lands in the handler of a real fault at the same address). Such a kill must reach the previous handler: the test
// runs until MIN_STALE of them did, or a time limit, and fails if the limit is hit first, because either no such kill came,
// which proves nothing, or the engine swallowed them.
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include "emu_m68k.h"
#include "emu_m68k_window.h"

#ifndef __APPLE__
int main(void)
{
	printf("SKIP: the stale fault address of a signal sent to a thread is Darwin's\n");
	return 77;
}
#else

#define THREADS 3
#define MIN_STALE 50
#define LIMIT_SECONDS 15
#define LOW 0x100000u
#define REGS 0x120000u
#define STUBS 0x121000u
#define CODE 0x130000u
#define BAD 0x200000u
#define STACK 0x150000u

static long page;
static uintptr_t windows[THREADS];
static pthread_t workers[THREADS];
static atomic_int stale_in_window, stale_kills, kills, done, failures, fault_signals, ready, stop;
static _Thread_local sigjmp_buf* t_jump;
static _Thread_local uintptr_t t_window;

// The handler that was there before the engine: a SIGSEGV that came from kill or pthread_kill, on a thread that is not in a
// fault of its own, is all it has to see. The outsider's own faults jump back.
static void previous_handler(int sig, siginfo_t* info, void* context)
{
	(void) context;
	if (sig == SIGSEGV && info->si_code == 2 && !t_jump)
	{
		atomic_fetch_add(&kills, 1);
		const uintptr_t at = (uintptr_t) info->si_addr;
		if (at)
			atomic_fetch_add(&stale_kills, 1);
		if (at >= t_window + 0x10000 && at < t_window + (1ull << 32))
			atomic_fetch_add(&stale_in_window, 1);
		return;
	}
	atomic_fetch_add(&fault_signals, 1);
	if (t_jump)
		siglongjmp(*t_jump, 1);
	char text[120];
	const int n = snprintf(text, sizeof(text), "FAIL: unexpected signal %d, code %d, address %p, in a thread outside the engine's rules\n", sig,
		info->si_code, info->si_addr);
	write(2, text, (size_t) n);
	_exit(98);
}

static void wr16(uintptr_t w, uint32_t a, uint16_t v) { v = __builtin_bswap16(v); memcpy((void*) (w + a), &v, 2); }
static void wr32(uintptr_t w, uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy((void*) (w + a), &v, 4); }

// supervisor mode, running from `pc`
static void regs_init(uintptr_t w, uint32_t pc)
{
	memset((void*) (w + REGS), 0, sizeof(struct m68k_regs));
	wr32(w, REGS + 60, STACK);
	wr32(w, REGS + 64, pc);
	wr16(w, REGS + 68, 0x2700);
	wr32(w, REGS + 76, STACK);
}

static void* worker(void* arg)
{
	const int t = (int) (intptr_t) arg;
	const uintptr_t w = windows[t];
	t_window = w;
	m68k_ctx* ctx = m68k_create_window(M68K_MODEL_68030, w, (1ull << 32) + (uint64_t) page, LOW, STUBS, 4);
	if (!ctx)
	{
		atomic_fetch_add(&failures, 1);
		return NULL;
	}
	atomic_fetch_add(&ready, 1);
	for (int n = 0; !atomic_load(&done); n++)
	{
		// MOVE.L (bad).L,D0 on a page that is PROT_NONE: the engine's own fault
		const uint32_t bad = BAD + 4 * (uint32_t) t + (uint32_t) (n % 64) * 4;
		wr16(w, CODE, 0x2039);
		wr16(w, CODE + 2, (uint16_t) (bad >> 16));
		wr16(w, CODE + 4, (uint16_t) bad);
		regs_init(w, CODE);
		uint32_t ev = m68k_run(ctx, REGS, 0);
		if (ev != M68K_EVENT(M68K_EVENT_FAULT, 4) || m68k_fault_address(ctx) != bad)
		{
			if (atomic_fetch_add(&failures, 1) < 5)
				fprintf(stderr, "FAIL: thread %d round %d: event %x at 0x%x, wanted a fault at 0x%x\n", t, n, ev, m68k_fault_address(ctx), bad);
		}
		// BRA.S *, which the budget ends
		wr16(w, CODE + 8, 0x60FE);
		regs_init(w, CODE + 8);
		ev = m68k_run(ctx, REGS, 5000);
		if (ev != M68K_EVENT(M68K_EVENT_POLL, 0))
		{
			if (atomic_fetch_add(&failures, 1) < 5)
				fprintf(stderr, "FAIL: thread %d round %d: a spin ended as event %x (address 0x%x)\n", t, n, ev, m68k_fault_address(ctx));
		}
	}
	m68k_destroy(ctx);
	return NULL;
}

static void* outsider(void* arg)
{
	(void) arg;
	sigjmp_buf jump;
	t_jump = &jump;
	while (!stop)
	{
		// a hard fault in window 0, whose address is then the last one that the host reports for signals sent to this thread
		if (sigsetjmp(jump, 1) == 0)
		{
			*(volatile uint32_t*) (windows[0] + BAD + 0x800) = 1;
			atomic_fetch_add(&failures, 1);
		}
		for (int t = 0; t < THREADS; t++)
			pthread_kill(workers[t], SIGSEGV);
	}
	return NULL;
}

int main(void)
{
	page = sysconf(_SC_PAGESIZE);
	struct sigaction act;
	memset(&act, 0, sizeof(act));
	act.sa_sigaction = previous_handler;
	act.sa_flags = SA_SIGINFO | SA_NODEFER;
	sigaction(SIGSEGV, &act, NULL);
	sigaction(SIGBUS, &act, NULL);
	for (int t = 0; t < THREADS; t++)
	{
		// a window whose base is not a multiple of 4 GiB, PROT_NONE but for the guest's code, registers and stack
		const size_t lead = (size_t) (t + 1) * 0x11 * (size_t) page;
		void* r = mmap(NULL, lead + (1ull << 32) + (size_t) page, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
		if (r == MAP_FAILED)
			return 1;
		const uintptr_t w = (uintptr_t) r + lead;
		windows[t] = w;
		if (mmap((void*) (w + LOW), 0x60000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == MAP_FAILED)
			return 1;
		for (int i = 0; i < 4; i++)
			wr16(w, STUBS + 2 * (uint32_t) i, 0x4AFC);
	}
	for (int t = 0; t < THREADS; t++)
		pthread_create(&workers[t], NULL, worker, (void*) (intptr_t) t);
	while (atomic_load(&ready) < THREADS && atomic_load(&failures) == 0)
		usleep(100);
	pthread_t other;
	pthread_create(&other, NULL, outsider, NULL);
	// until enough stale addresses came, a failure, or the time limit
	int waited_ms = 0;
	while (atomic_load(&stale_in_window) < MIN_STALE && atomic_load(&failures) == 0 && waited_ms < LIMIT_SECONDS * 1000)
	{
		usleep(1000);
		waited_ms++;
	}
	atomic_store(&done, 1);
	for (int t = 0; t < THREADS; t++)
		pthread_join(workers[t], NULL);
	stop = 1;
	pthread_join(other, NULL);
	printf("kills seen by the previous handler: %d, with a nonzero si_addr: %d, inside the receiver's window: %d; the outsider's own "
		"faults: %d; failures: %d\n", kills, stale_kills, stale_in_window, fault_signals, failures);
	if (failures)
	{
		printf("FAIL: %d checks failed\n", failures);
		return 1;
	}
	if (stale_in_window < MIN_STALE)
	{
		printf("FAIL: only %d kills with a stale address in the receiver's window reached the previous handler (wanted %d)\n",
			stale_in_window, MIN_STALE);
		return 1;
	}
	return 0;
}
#endif
