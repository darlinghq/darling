// Copyright (C) 2026 Darling contributors
//
// Test that a bus error of the 68030's MMU cannot end the host process when it comes back from compiled code. The JIT runs at
// base 0 only (a context with a window has none), so this is the base-0 twin of m68k_engine_busfault.c, and it runs where a guest can
// be mapped at its own addresses: Linux. Compiled code ignores the MMU. A guest that turns the MMU on with a transparent translation of
// the supervisor's instruction fetches only, and then switches to user mode inside a compiled block (MOVE to SR goes on in the
// block) and faults on a load, is put back on the interpreter at the faulting pc: there the jump to pc has no translation and
// Moira throws moira::BusError. That is outside every try block of the engine's loop unless the chain of fault paths is inside the
// catch. The run must end with POLL and M68K_PENDING_HALTED, and the process must live. With DARLING_M68K_JIT=eager the test also
// demands that the JIT compiled a block: without that the case would pass on the interpreter alone. NOT RUN when written (no Linux
// run was allowed); see the commit message.
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "emu_m68k.h"
#include "emu_m68k_test.h"
#include "m68k_test_window.h"

#if defined(__APPLE__) || !defined(M68K_JIT)
int main(void)
{
	printf("SKIP: the JIT and a guest at its own addresses are Linux's, with the JIT built\n");
	return 77;
}
#else
#define GUEST_SIZE 0x200000u
static const uint32_t bases[] = { 0x10000000u };
static uint32_t base;
#define STUBS (base + 0x11000u)
#define REGS (base + 0x12000u)
#define CODE (base + 0x20000u)
#define CODE2 (base + 0x21000u)
#define CODE3 (base + 0x22000u)
#define TABLES (base + 0x40000u)
#define STACK (base + 0x80000u)
#define UNMAPPED 0x7F000000u
static int failures;
static void check(int ok, const char* what)
{
	if (!ok)
	{
		printf("FAIL: %s\n", what);
		failures++;
	}
}
static uint16_t rd16(uint32_t a) { uint16_t v; memcpy(&v, G(a), 2); return __builtin_bswap16(v); }
static void wr16(uint32_t a, uint16_t v) { v = __builtin_bswap16(v); memcpy(G(a), &v, 2); }
static uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, G(a), 4); return __builtin_bswap32(v); }
static void wr32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy(G(a), &v, 4); }
static void put(uint32_t at, const uint16_t* w, size_t n) { for (size_t i = 0; i < n; i++) wr16(at + 2 * (uint32_t) i, w[i]); }
#define PUT(at, ...) do { const uint16_t w_[] = { __VA_ARGS__ }; put(at, w_, sizeof(w_) / 2); } while (0)

// as in m68k_engine_busfault.c: TT0 maps the supervisor's program (function code 6) at 0 to 16 MiB and nothing else
#define TT0_VALUE 0x00FF8160u
#define TC_VALUE 0x80C0AA00u

static void compiled_fault_then_jump(void)
{
	m68k_ctx* ctx = m68k_create(M68K_MODEL_68030, base, STUBS, 16);
	check(ctx != NULL, "create");
	PUT(CODE, 0xF010, 0x0800, 0xF011, 0x4000, 0x4EF9, (uint16_t) (STUBS >> 16), (uint16_t) STUBS); // PMOVE (A0),TT0; PMOVE (A1),TC; JMP stub 0
	wr32(TABLES, TT0_VALUE);
	wr32(TABLES + 4, TC_VALUE);
	// MOVE #0,SR (to user mode, in the block), MOVE.L (A2),D0 (a load from memory that nobody mapped), JMP stub 0
	PUT(CODE2, 0x46FC, 0x0000, 0x2012, 0x4EF9, (uint16_t) (STUBS >> 16), (uint16_t) STUBS);
	memset(G(REGS), 0, sizeof(struct m68k_regs));
	wr32(REGS + offsetof(struct m68k_regs, pc), CODE);
	wr32(REGS + offsetof(struct m68k_regs, a) + 28, STACK);
	wr32(REGS + offsetof(struct m68k_regs, a) + 0, TABLES);
	wr32(REGS + offsetof(struct m68k_regs, a) + 4, TABLES + 4);
	wr32(REGS + offsetof(struct m68k_regs, a) + 8, UNMAPPED);
	wr16(REGS + offsetof(struct m68k_regs, sr), 0x2700);
	check(M68K_EVENT_KIND(m68k_run(ctx, REGS, 100)) == M68K_EVENT_RETURN, "the first run turns the MMU on and returns");
	wr32(REGS + offsetof(struct m68k_regs, pc), CODE2);
	wr16(REGS + offsetof(struct m68k_regs, sr), 0x2700);
	const uint32_t event = m68k_run(ctx, REGS, 100);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_POLL, "the run whose jump back from compiled code fails ends with POLL");
	check(rd16(REGS + offsetof(struct m68k_regs, pending)) & M68K_PENDING_HALTED, "and the CPU is halted");
	// The pc rows run only with eager compilation: with the JIT off Moira halts by itself with a pc of its own, which this row does not describe
	const char* mode = getenv("DARLING_M68K_JIT");
	if (mode && !strcmp(mode, "eager"))
	{
		check(rd32(REGS + offsetof(struct m68k_regs, pc)) == CODE2 + 4, "and the pc is the faulting instruction's, the one that was jumped to, not two bytes short");
		uint64_t blocks = 0, instructions = 0;
		check(m68k_jit_stats(ctx, &blocks, &instructions) && blocks > 0, "the JIT compiled a block (else this case proves nothing)");
	}
	m68k_destroy(ctx);
}

// the other way back from compiled code: a block that ends at a branch, with the next block's pc in user mode (no translation): the jump in
// RunCompiled() throws, inside the loop. MOVE #0,SR; BRA.S over one word; NOP; JMP stub 0
static void compiled_block_then_jump(void)
{
	m68k_ctx* ctx = m68k_create(M68K_MODEL_68030, base, STUBS, 16);
	check(ctx != NULL, "create (second case)");
	PUT(CODE, 0xF010, 0x0800, 0xF011, 0x4000, 0x4EF9, (uint16_t) (STUBS >> 16), (uint16_t) STUBS);
	wr32(TABLES, TT0_VALUE);
	wr32(TABLES + 4, TC_VALUE);
	PUT(CODE3, 0x46FC, 0x0000, 0x6002, 0x4E71, 0x4EF9, (uint16_t) (STUBS >> 16), (uint16_t) STUBS);
	memset(G(REGS), 0, sizeof(struct m68k_regs));
	wr32(REGS + offsetof(struct m68k_regs, pc), CODE);
	wr32(REGS + offsetof(struct m68k_regs, a) + 28, STACK);
	wr32(REGS + offsetof(struct m68k_regs, a) + 0, TABLES);
	wr32(REGS + offsetof(struct m68k_regs, a) + 4, TABLES + 4);
	wr16(REGS + offsetof(struct m68k_regs, sr), 0x2700);
	check(M68K_EVENT_KIND(m68k_run(ctx, REGS, 100)) == M68K_EVENT_RETURN, "the first run turns the MMU on and returns (second case)");
	wr32(REGS + offsetof(struct m68k_regs, pc), CODE3);
	wr16(REGS + offsetof(struct m68k_regs, sr), 0x2700);
	const uint32_t event = m68k_run(ctx, REGS, 100);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_POLL, "the run whose block ends in a branch to an untranslatable pc ends with POLL");
	check(rd16(REGS + offsetof(struct m68k_regs, pending)) & M68K_PENDING_HALTED, "and the CPU is halted (second case)");
	// eager only, as in the first case: with the JIT off the pc is Moira's own
	const char* mode = getenv("DARLING_M68K_JIT");
	if (mode && !strcmp(mode, "eager"))
	{
		check(rd32(REGS + offsetof(struct m68k_regs, pc)) == CODE3 + 8, "and the pc is the branch's target (second case)");
		uint64_t blocks = 0, instructions = 0;
		check(m68k_jit_stats(ctx, &blocks, &instructions) && blocks > 0, "the JIT compiled a block (second case; else this case proves nothing)");
	}
	m68k_destroy(ctx);
}

typedef void (*case_fn)(void);
static int run_case(const char* name, case_fn fn)
{
	fflush(stdout);
	const pid_t pid = fork();
	if (pid == 0)
	{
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
	return WEXITSTATUS(status) ? 1 : 0;
}

int main(void)
{
	alarm(60);
	if (!map_guest(bases, 1, GUEST_SIZE))
		return 1;
	base = bases[0];
	for (unsigned n = 0; n < 16; n++)
		wr16(STUBS + 2 * n, 0x4AFC);
	int bad = 0;
	bad += run_case("a fault in a compiled block, then the jump at its pc", compiled_fault_then_jump);
	bad += run_case("a compiled block that ends in a branch to an untranslatable pc", compiled_block_then_jump);
	if (bad)
		return 1;
	printf("PASS m68k_engine_busfault_jit\n");
	return 0;
}
#endif
