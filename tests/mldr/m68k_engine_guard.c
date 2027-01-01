// Copyright (C) 2026 Darling contributors
//
// Test that a guest memory access of the engine's that is outside a run's fault guard cannot end the host process, in a window
// (guest memory at a host address other than the guest's): the store of the register block after a run (the block read-only, or
// taken away by another thread during the run), the stores to the block of low memory when a context is created and in
// m68k_clock_sync. Each case runs in a child process: a case that kills it is a FAIL with the signal.
// macOS only (where the window is the only form).
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include "emu_m68k.h"
#include "emu_m68k_window.h"
#include "m68k_test_window.h"

#ifndef __APPLE__
int main(void)
{
	printf("SKIP: the window tests of the guard are macOS's\n");
	return 77;
}
#else
#define GUEST_SIZE 0x200000u
static const uint32_t bases[] = { 0x00C00000u };
static uint32_t base;
#define LOWMEM base
#define STUBS (base + 0x11000u)
#define CODE (base + 0x20000u)
#define FLAG (base + 0x30000u)
#define STACK (base + 0x80000u)
#define REGS (base + 0x60000u)
#define COUNTER (base + 0x31000u)
#define UNMAPPED 0x00F00000u
static int failures;
static long page;
static void check(int ok, const char* what)
{
	if (!ok)
	{
		printf("FAIL: %s\n", what);
		failures++;
	}
}
static void wr16(uint32_t a, uint16_t v) { v = __builtin_bswap16(v); memcpy(G(a), &v, 2); }
static void wr32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy(G(a), &v, 4); }

static m68k_ctx* make(uint32_t lowmem) { return m68k_create_window(M68K_MODEL_68020, window, window_size, lowmem, STUBS, 16); }
static void prepare(int loop)
{
	if (loop) // count in the guest's memory at COUNTER until the byte at FLAG is not 0: ADDQ.L #1,D0; MOVE.L D0,(A0); TST.B FLAG; BEQ
	{
		wr16(CODE, 0x5280); wr16(CODE + 2, 0x2080); wr16(CODE + 4, 0x4A39); wr32(CODE + 6, FLAG); wr16(CODE + 10, 0x67F4);
		wr16(CODE + 12, 0x4EF9); wr32(CODE + 14, STUBS);
	}
	else
	{
		wr16(CODE, 0x4EF9); wr32(CODE + 2, STUBS);
	}
	memset(G(REGS), 0, sizeof(struct m68k_regs));
	wr32(REGS + offsetof(struct m68k_regs, pc), CODE);
	wr32(REGS + offsetof(struct m68k_regs, a) + 28, STACK);
	wr16(REGS + offsetof(struct m68k_regs, sr), 0x2700);
	*(volatile uint8_t*) G(FLAG) = 0;
	wr32(COUNTER, 0);
	if (loop)
		wr32(REGS + offsetof(struct m68k_regs, a), COUNTER);
}

static void regs_read_only(void)
{
	m68k_ctx* ctx = make(LOWMEM);
	prepare(0);
	mprotect(G(REGS), (size_t) page, PROT_READ);
	const uint32_t event = m68k_run(ctx, REGS, 100);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_FAULT && (M68K_EVENT_ARG(event) & M68K_FAULT_WRITE), "a FAULT event for a write");
	const uint32_t at = m68k_fault_address(ctx);
	check(at >= REGS && at < REGS + sizeof(struct m68k_regs), "the fault is in the register block");
	mprotect(G(REGS), (size_t) page, PROT_READ | PROT_WRITE);
	check(M68K_EVENT_KIND(m68k_run(ctx, REGS, 100)) == M68K_EVENT_RETURN, "the block runs again when it is writable");
}

static void* take_away(void* arg)
{
	(void) arg;
	// the guest program says that it runs: its counter changes. Only then is the block taken away, at any load
	while (*(volatile uint32_t*) G(COUNTER) == 0)
		;
	mprotect(G(REGS), (size_t) page, PROT_NONE);
	*(volatile uint8_t*) G(FLAG) = 1;
	return NULL;
}
static void regs_taken_during_run(void)
{
	m68k_ctx* ctx = make(LOWMEM);
	prepare(1);
	pthread_t t;
	pthread_create(&t, NULL, take_away, NULL);
	const uint32_t event = m68k_run(ctx, REGS, 0); // no budget: the run ends when the thread has taken the block away and set FLAG
	pthread_join(t, NULL);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_FAULT && (M68K_EVENT_ARG(event) & M68K_FAULT_WRITE), "a FAULT event for a write");
}

// the faults at create are where the handlers must already be installed
static void create_lowmem_unmapped(void)
{
	check(make(UNMAPPED) == NULL, "create with an unmapped block of low memory is NULL");
	check(make(LOWMEM) != NULL, "and a create after it works");
}
static void create_lowmem_read_only(void)
{
	mprotect(G(LOWMEM), M68K_LOWMEM_SIZE, PROT_READ); // all of it: the zone is in its last page
	check(make(LOWMEM) == NULL, "create with a read-only block of low memory is NULL");
}

static void clock_sync_unmapped(void)
{
	m68k_ctx* ctx = make(LOWMEM);
	mprotect(G(LOWMEM), M68K_LOWMEM_SIZE, PROT_NONE);
	check(m68k_clock_sync_w(ctx) == 1, "clock_sync_w says 1 for an unmapped block");
	m68k_clock_sync(ctx); // the void form is guarded too
	m68k_set_time_zone(ctx, 3600); // touches no guest memory, so there is nothing to fault
	mprotect(G(LOWMEM), M68K_LOWMEM_SIZE, PROT_READ | PROT_WRITE);
	check(m68k_clock_sync_w(ctx) == 0, "and 0 when it is mapped again");
}

// the trace tables, and the names that their descriptors point to
static void trace_tables_unmapped(void)
{
	setenv("DARLING_M68K_TRACE", "traps", 1);
	m68k_ctx* ctx = make(LOWMEM);
	check(m68k_trace_enabled(ctx) != 0, "tracing is on");
	const uint32_t table = base + 0x70000u;
	memset(G(table), 0, 16);
	wr16(table, 0xA000); // a trap word, so that the entry is read and its name is looked up
	wr16(table + 8, 0xA001);
	wr32(table + 4, UNMAPPED); // the name of the first descriptor is not mapped
	check(m68k_trace_set_traps_w(ctx, table, 2) == 1, "a name that is not mapped: 1");
	check(m68k_trace_set_traps_w(ctx, UNMAPPED, 2) == 1, "a table that is not mapped: 1");
	check(m68k_trace_set_lowmem_map_w(ctx, UNMAPPED, M68K_LOWMEM_SIZE / 8) == 1, "a bitmap that is not mapped: 1");
	wr32(table + 4, 0);
	check(m68k_trace_set_traps_w(ctx, table, 2) == 0, "a good table: 0");
	check(m68k_trace_set_lowmem_map_w(ctx, table, M68K_LOWMEM_SIZE / 8) == 0, "a good bitmap: 0");
}

// A guest fault leaves the handler by a jump: that must not leave the thread "on its alternate signal stack" (sigsetjmp with a saved mask
// restores it). With the flag stuck, every later handler of the thread with SA_ONSTACK runs on the normal stack, and the host can no
// longer handle a stack overflow.
static char alt_memory[64 * 1024];
static volatile int handler_on_alt;
static void alt_handler(int sig)
{
	(void) sig;
	char here;
	handler_on_alt = &here >= alt_memory && &here < alt_memory + sizeof(alt_memory);
}
// fills the stack below the caller with ones, where the engine's frames of the next call will be: the guard's jump buffer is then not
// zero by chance (on Darwin siglongjmp reads a word of it that sigsetjmp never writes)
__attribute__((noinline)) static void dirty_stack(void)
{
	volatile char junk[32 * 1024];
	memset((void*) junk, 0xFF, sizeof(junk));
}
static void alt_stack_kept(void)
{
	stack_t ss = { .ss_sp = alt_memory, .ss_size = sizeof(alt_memory), .ss_flags = 0 };
	check(sigaltstack(&ss, NULL) == 0, "an alternate stack for the thread");
	m68k_ctx* ctx = make(LOWMEM);
	prepare(0);
	wr16(CODE, 0x2039); wr32(CODE + 2, UNMAPPED); wr16(CODE + 6, 0x4EF9); wr32(CODE + 8, STUBS); // MOVE.L (UNMAPPED).L,D0; JMP stub
	dirty_stack();
	check(M68K_EVENT_KIND(m68k_run(ctx, REGS, 100)) == M68K_EVENT_FAULT, "the guest read of unmapped memory is a FAULT");
	stack_t now;
	sigaltstack(NULL, &now);
	check(!(now.ss_flags & SS_ONSTACK), "outside a handler the thread is not on its alternate stack after a guest fault");
	// the same for a fault inside one of the engine's guarded calls (here the stores at create, the block of low memory not mapped)
	dirty_stack();
	check(make(UNMAPPED) == NULL, "create with an unmapped block of low memory is NULL");
	sigaltstack(NULL, &now);
	check(!(now.ss_flags & SS_ONSTACK), "outside a handler the thread is not on its alternate stack after a fault in a guarded call");
	struct sigaction sa;
	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = alt_handler;
	sa.sa_flags = SA_ONSTACK;
	sigemptyset(&sa.sa_mask);
	sigaction(SIGUSR1, &sa, NULL);
	raise(SIGUSR1);
	check(handler_on_alt, "a handler with SA_ONSTACK runs on the alternate stack after a guest fault");
	check(sigaltstack(&(stack_t){ .ss_sp = alt_memory, .ss_size = sizeof(alt_memory), .ss_flags = SS_DISABLE }, NULL) == 0, "the alternate stack can be taken away again");
}

typedef void (*case_fn)(void);
static int run_case(const char* name, case_fn fn)
{
	fflush(stdout);
	const pid_t pid = fork();
	if (pid == 0)
	{
		alarm(60);
		fn();
		fflush(stdout);
		_exit(failures ? 1 : 0);
	}
	int status = 0;
	waitpid(pid, &status, 0);
	if (WIFSIGNALED(status))
	{
		printf("FAIL: %s: the process was killed by signal %d\n", name, WTERMSIG(status));
		return 1;
	}
	if (WEXITSTATUS(status))
	{
		printf("FAIL: %s\n", name);
		return 1;
	}
	return 0;
}

int main(void)
{
	page = sysconf(_SC_PAGESIZE);
	if (!map_guest(bases, 1, GUEST_SIZE))
		return 1;
	base = bases[0];
	for (unsigned n = 0; n < 16; n++)
		wr16(STUBS + 2 * n, 0x4AFC);
	int bad = 0;
	bad += run_case("registers read-only", regs_read_only);
	bad += run_case("registers taken away during the run", regs_taken_during_run);
	bad += run_case("create with low memory unmapped", create_lowmem_unmapped);
	bad += run_case("create with low memory read-only", create_lowmem_read_only);
	bad += run_case("clock_sync and set_time_zone with low memory unmapped", clock_sync_unmapped);
	bad += run_case("trace tables and names unmapped", trace_tables_unmapped);
	bad += run_case("the alternate signal stack after a guest fault", alt_stack_kept);
	printf(bad ? "%d case(s) failed\n" : "PASS m68k_engine_guard\n", bad);
	return bad ? 1 : 0;
}
#endif
