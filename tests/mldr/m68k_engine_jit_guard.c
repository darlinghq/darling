// Copyright (C) 2026 Darling contributors
//
// Test that a fault in the JIT's reader of guest code does not leave the thread marked as running on its alternate signal stack
// (Darwin). The JIT runs at base 0 only, and on macOS only an x86_64 process can have the guest at its own addresses (linked with a
// small __PAGEZERO; arm64 cannot map below 4 GiB, so the JIT never runs there). The reader (m68k_guarded_copy) copies guest code as
// far as the decoder asks for it, so it can fault past the end of a page at bytes that the interpreter never fetches:
// three MOVEQs end at the page's end, the block's decoder asks for the fourth word and faults in the unmapped page, and with a budget of
// 1 only the first MOVEQ runs, so the interpreter's own fetches (two words ahead) stay in the mapped page and no later fault under the
// run's guard clears the thread's state again. The run ends with POLL; the thread must not be "on the alternate stack" afterwards.
// With DARLING_M68K_JIT=eager the block is compiled at its first visit; in the "off" variant the row is vacuous.
// NOT RUN: written while no x86_64 program may run (Rosetta hold) and no build was allowed; syntax checked only.
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include "emu_m68k.h"

#if !defined(__APPLE__) || !defined(__x86_64__) || !defined(M68K_JIT)
int main(void)
{
	printf("SKIP: Darwin x86_64 with the JIT built\n");
	return 77;
}
#else
#define LOW 0x00100000u
#define STUBS 0x00111000u
#define REGS 0x00112000u
#define PAGE 0x00200000u
#define PAGE_SIZE 0x1000u
static char alt_memory[64 * 1024];
static int failures;
static void check(int ok, const char* what)
{
	if (!ok)
	{
		printf("FAIL: %s\n", what);
		failures++;
	}
}
static void wr16(uint32_t a, uint16_t v) { v = __builtin_bswap16(v); memcpy((void*) (uintptr_t) a, &v, 2); }
static void wr32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy((void*) (uintptr_t) a, &v, 4); }
static void* map_at(uint32_t at, size_t size, int prot)
{
	return mmap((void*) (uintptr_t) at, size, prot, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
}
// a stack full of ones under the run, as in m68k_engine_guard.c: the word after the saved mask in a jump buffer that nobody cleared is whatever the stack held
static __attribute__((noinline)) void dirty_stack(void)
{
	volatile char junk[16 * 1024];
	memset((void*) junk, 0xFF, sizeof(junk));
}
int main(void)
{
	alarm(60);
	if (map_at(LOW, 0x13000, PROT_READ | PROT_WRITE) == MAP_FAILED || map_at(PAGE, PAGE_SIZE, PROT_READ | PROT_WRITE) == MAP_FAILED
		|| map_at(PAGE + PAGE_SIZE, PAGE_SIZE, PROT_NONE) == MAP_FAILED)
	{
		printf("SKIP: no guest at its own addresses (link with a small -pagezero_size)\n");
		return 77;
	}
	for (unsigned n = 0; n < 16; n++)
		wr16(STUBS + 2 * n, 0x4AFC);
	const uint32_t code = PAGE + PAGE_SIZE - 6;
	wr16(code, 0x7001);      // MOVEQ #1,D0
	wr16(code + 2, 0x7202);  // MOVEQ #2,D1
	wr16(code + 4, 0x7403);  // MOVEQ #3,D2, and then the unmapped page
	memset((void*) (uintptr_t) REGS, 0, sizeof(struct m68k_regs));
	wr32(REGS + offsetof(struct m68k_regs, pc), code);
	wr32(REGS + offsetof(struct m68k_regs, a) + 28, LOW + 0x8000);
	wr16(REGS + offsetof(struct m68k_regs, sr), 0x2700);
	stack_t ss = { .ss_sp = alt_memory, .ss_size = sizeof(alt_memory), .ss_flags = 0 };
	check(sigaltstack(&ss, NULL) == 0, "an alternate stack for the thread");
	m68k_ctx* ctx = m68k_create(M68K_MODEL_68020, LOW, STUBS, 16);
	check(ctx != NULL, "create");
	dirty_stack();
	const uint32_t event = m68k_run(ctx, REGS, 1);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_POLL, "a run of one instruction ends with POLL, the interpreter never fetched the unmapped page");
	stack_t now;
	sigaltstack(NULL, &now);
	check(!(now.ss_flags & SS_ONSTACK), "outside a handler the thread is not on its alternate stack after a fault in the JIT's reader");
	m68k_destroy(ctx);
	printf(failures ? "%d failed\n" : "PASS m68k_engine_jit_guard\n", failures);
	return failures ? 1 : 0;
}
#endif
