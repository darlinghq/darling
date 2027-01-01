// Copyright (C) 2026 Darling contributors
//
// A 32-bit PowerPC program that runs hand-encoded 68k code through the engine (libdarling-m68k.so, src/startup/mldr/emu/m68k)
// and the host-library bridge of mldr: it is linked with libdarling-m68k.dylib (src/native) and includes the engine's
// header as it is. The guest memory is the program's own, big-endian like the 68k's, so the code, the registers and the
// stub page are written with plain stores. Prints a line for each failed check and PASS at the end.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include "emu_m68k.h"

#define ILLEGAL 0x4AFC
#define JMPL 0x4EF9
#define NSTUBS 4u

static int failures;
static void check(int ok, const char* what)
{
	if (!ok)
	{
		printf("FAIL: %s\n", what);
		failures++;
	}
}

static uint32_t map(size_t size)
{
	void* p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	if (p == MAP_FAILED)
	{
		printf("FAIL: mmap\n");
		exit(1);
	}
	return (uint32_t) (uintptr_t) p;
}

// (the clock's Ticks and Time are at addresses that are not multiples of 4)
static void put16(uint32_t at, uint16_t v) { memcpy((void*) (uintptr_t) at, &v, 2); }
static void put32(uint32_t at, uint32_t v) { memcpy((void*) (uintptr_t) at, &v, 4); }
static uint32_t get32(uint32_t at) { uint32_t v; memcpy(&v, (void*) (uintptr_t) at, 4); return v; }

// the words of a program, at `at`
static void code(uint32_t at, const uint16_t* words, size_t n)
{
	for (size_t i = 0; i < n; i++)
		put16(at + 2 * (uint32_t) i, words[i]);
}
#define CODE(at, ...) do { const uint16_t w_[] = { __VA_ARGS__ }; code(at, w_, sizeof(w_) / 2); } while (0)

// registers: supervisor mode, running from `pc` with the stack at `sp`
static void regs_init(uint32_t regs, uint32_t pc, uint32_t sp)
{
	memset((void*) (uintptr_t) regs, 0, sizeof(struct m68k_regs));
	put32(regs + offsetof(struct m68k_regs, a) + 4 * 7, sp);
	put32(regs + offsetof(struct m68k_regs, pc), pc);
	put16(regs + offsetof(struct m68k_regs, sr), 0x2000);
	put32(regs + offsetof(struct m68k_regs, ssp), sp);
}
static uint32_t reg_d(uint32_t regs, int n) { return get32(regs + 4 * n); }
static uint32_t reg_pc(uint32_t regs) { return get32(regs + offsetof(struct m68k_regs, pc)); }

int main(void)
{
	uint32_t lowmem = map(M68K_LOWMEM_SIZE);
	uint32_t stubs = map(4096);
	uint32_t prog = map(4096);
	uint32_t regs = map(4096);
	uint32_t stack = map(4096) + 2048;
	uint32_t hole = map(4096);
	for (uint32_t i = 0; i < NSTUBS; i++)
		put16(stubs + 2 * i, ILLEGAL);
	check(lowmem >= M68K_LOWMEM_SIZE && stubs >= M68K_LOWMEM_SIZE && regs >= M68K_LOWMEM_SIZE, "the guest memory is above 0x10000");

	m68k_ctx* ctx = m68k_create(M68K_MODEL_68030, lowmem, stubs, NSTUBS);
	check(ctx != NULL, "m68k_create");
	if (ctx == NULL)
		return 1;

	// MOVEQ #42,D0; MOVEQ #7,D1; ADD.L D1,D0; JMP stub 1: a native routine's ILLEGAL, with the registers as they are
	CODE(prog, 0x702A, 0x7207, 0xD081, JMPL, (uint16_t) ((stubs + 2) >> 16), (uint16_t) (stubs + 2));
	regs_init(regs, prog, stack);
	uint32_t ev = m68k_run(ctx, regs, 0);
	check(ev == M68K_EVENT(M68K_EVENT_NATIVE, 1), "a run to the ILLEGAL of stub 1 is NATIVE 1");
	check(reg_d(regs, 0) == 49 && reg_d(regs, 1) == 7, "D0 and D1 hold what the code computed, big-endian, in the block");
	check(reg_pc(regs) == stubs + 4, "pc is after the ILLEGAL");

	// the same block again, from stub 0: the end of a nested run
	CODE(prog, JMPL, (uint16_t) (stubs >> 16), (uint16_t) stubs);
	put32(regs + offsetof(struct m68k_regs, pc), prog);
	check(m68k_run(ctx, regs, 0) == M68K_EVENT(M68K_EVENT_RETURN, 0), "a run to stub 0 is RETURN");

	// BRA.S to itself, with a budget of 10 instructions
	CODE(prog, 0x60FE);
	put32(regs + offsetof(struct m68k_regs, pc), prog);
	ev = m68k_run(ctx, regs, 10);
	check(ev == M68K_EVENT(M68K_EVENT_POLL, 0) && reg_pc(regs) == prog, "a budget of 10 ends an endless loop with POLL");

	// MOVE.L (abs).L,D0 from a page that is not mapped: a host fault inside the engine, which ends the run as FAULT
	// (unmapped only now, so that nothing the engine maps for itself takes its place)
	munmap((void*) (uintptr_t) hole, 4096);
	CODE(prog, 0x2039, (uint16_t) (hole >> 16), (uint16_t) hole);
	put32(regs + offsetof(struct m68k_regs, pc), prog);
	ev = m68k_run(ctx, regs, 0);
	check(ev == M68K_EVENT(M68K_EVENT_FAULT, 4), "a read of an unmapped address is FAULT, size 4");
	check(m68k_fault_address(ctx) == hole && reg_pc(regs) == prog, "the fault address, and pc at the instruction");

	// the clock: Ticks (0x16A) and Time (0x20C, seconds since 1904) in the block, as the PowerPC side reads them
	m68k_clock_sync(ctx);
	uint32_t ticks = get32(lowmem + M68K_LM_TICKS);
	uint32_t time = get32(lowmem + M68K_LM_TIME);
	check(time > 3500000000u, "Time is seconds since 1904");
	m68k_clock_sync(ctx);
	check(get32(lowmem + M68K_LM_TICKS) - ticks < 60u && get32(lowmem + M68K_LM_TIME) - time < 2u, "the clock goes on");

	m68k_destroy(ctx);
	if (failures)
	{
		printf("%d failures\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
