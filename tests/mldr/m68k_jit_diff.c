// Copyright (C) 2026 Darling contributors
//
// The 68k engine's JIT against its interpreter (libdarling-m68k.so, emu/m68k/emu_m68k_jit.h): two contexts over the same
// guest memory, one with DARLING_M68K_JIT=eager and one without. A case runs on one, the memory is put back, it runs on
// the other, and registers, memory, event, fault address and, through the budgets, the instruction count must agree.
//
//   m68k_jit_diff [-n COUNT] sweep|blocks [SEED [CASE]]
//
// sweep: every opcode, COUNT passes. blocks: COUNT random programs; CASE replays one of them.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/mman.h>
#include "emu_m68k.h"
#include "emu_m68k_test.h"

// below 16 MiB, so that 24-bit addresses reach it: the block of low memory, then a window for everything else
#define GUEST_SIZE 0x20000u
static const uint32_t bases[] = { 0x00C00000u, 0x00A00000u, 0x00800000u, 0x00D00000u };
static uint32_t base;
#define LOWMEM (base)
#define REGS (base + 0x10000u)
#define STUBS (base + 0x10100u)
#define CODE (base + 0x14000u)
#define DATA (base + 0x18000u)
#define STACK (base + 0x1F000u)
#define NSTUBS 16u
#define ILLEGAL 0x4AFC
#define NOP 0x4E71
#define JMPL 0x4EF9

static int failures;
static uint64_t seed = 1;
static long current_case;
static m68k_ctx* interp;
static m68k_ctx* jit;
static uint8_t pristine[GUEST_SIZE], before[GUEST_SIZE], expected[GUEST_SIZE];

static void check(int ok, const char* what)
{
	if (!ok)
	{
		printf("FAIL (seed %llu case %ld): %s\n", (unsigned long long) seed, current_case, what);
		if (++failures >= 10)
			exit(1);
	}
}

static uint64_t rng_state;
static uint32_t rnd(void)
{
	uint64_t z = (rng_state += 0x9E3779B97F4A7C15ull);
	z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
	z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
	return (uint32_t) (z ^ (z >> 31));
}
static void reseed(long c) { current_case = c; rng_state = (seed << 32) ^ (uint64_t) c; }

static uint8_t* at(uint32_t a) { return (uint8_t*) (uintptr_t) a; }
static void wr16(uint32_t a, uint16_t v) { v = __builtin_bswap16(v); memcpy(at(a), &v, 2); }
static void wr32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy(at(a), &v, 4); }
static uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, at(a), 4); return __builtin_bswap32(v); }
static void put(uint32_t a, const uint16_t* words, size_t n)
{
	for (size_t i = 0; i < n; i++)
		wr16(a + 2 * (uint32_t) i, words[i]);
}
#define PUT(a, ...) do { const uint16_t w_[] = { __VA_ARGS__ }; put(a, w_, sizeof(w_) / 2); } while (0)
#define HI(a) ((uint16_t) ((a) >> 16))
#define LO(a) ((uint16_t) (a))
#define END(a) PUT(a, JMPL, HI(STUBS), LO(STUBS))

#define R_D(n) (REGS + 4 * (n))
#define R_A(n) (REGS + 32 + 4 * (n))
#define R_PC (REGS + 64)
#define R_SR (REGS + 68)

static m68k_ctx* create(const char* mode, uint32_t model)
{
	if (mode)
		setenv("DARLING_M68K_JIT", mode, 1);
	else
		unsetenv("DARLING_M68K_JIT");
	m68k_ctx* ctx = m68k_create(model, LOWMEM, STUBS, NSTUBS);
	if (!ctx)
		exit(1);
	return ctx;
}

static void fresh(const char* mode, uint32_t bits)
{
	m68k_destroy(interp);
	m68k_destroy(jit);
	interp = create("0", M68K_MODEL_68030);
	jit = create(mode, M68K_MODEL_68030);
	m68k_set_address_bits(interp, bits);
	m68k_set_address_bits(jit, bits);
}

static uint64_t compiled_instructions(void)
{
	uint64_t blocks = 0, instructions = 0;
	m68k_jit_stats(jit, &blocks, &instructions);
	return instructions;
}

// The clock's bytes of the block of low memory, which depend on the time of the run
static void mask_clock(uint8_t* mem)
{
	memset(mem + M68K_LM_TICKS, 0, 4);
	memset(mem + M68K_LM_TIME, 0, 4);
	memset(mem + M68K_LM_PRIVATE, 0, M68K_LOWMEM_SIZE - M68K_LM_PRIVATE);
}

static uint32_t event;

// Runs the state in guest memory on both contexts and compares; the memory is left as the JIT's run left it
static void compare(uint32_t budget)
{
	memcpy(before, at(base), GUEST_SIZE);
	const uint32_t want = m68k_run(interp, REGS, budget);
	const uint32_t want_fault = M68K_EVENT_KIND(want) == M68K_EVENT_FAULT ? m68k_fault_address(interp) : 0;
	memcpy(expected, at(base), GUEST_SIZE);
	memcpy(at(base), before, GUEST_SIZE);
	event = m68k_run(jit, REGS, budget);
	const uint32_t fault = M68K_EVENT_KIND(event) == M68K_EVENT_FAULT ? m68k_fault_address(jit) : 0;
	static uint8_t got[GUEST_SIZE];
	memcpy(got, at(base), GUEST_SIZE);
	mask_clock(got);
	mask_clock(expected);
	if (event == want && fault == want_fault && !memcmp(got, expected, GUEST_SIZE))
		return;
	printf("budget %u: event %08x/%08x fault %08x/%08x (interpreter/JIT)\n", budget, want, event, want_fault, fault);
	int shown = 0;
	for (uint32_t i = 0; i < GUEST_SIZE && shown < 12; i += 2)
		if (memcmp(got + i, expected + i, 2))
		{
			printf("  at base+0x%05x: %02x%02x/%02x%02x\n", i, expected[i], expected[i + 1], got[i], got[i + 1]);
			shown++;
		}
	printf("  code:");
	for (uint32_t i = 0; i < 24; i += 2)
		printf(" %02x%02x", before[CODE - base + i], before[CODE - base + i + 1]);
	printf("\n");
	check(0, "the JIT and the interpreter differ");
}

static uint32_t value(void)
{
	static const uint32_t edges[] = { 0, 1, 2, 3, 0xFFFFFFFFu, 0x7FFFFFFFu, 0x80000000u, 0x80000001u, 0xFFFF, 0x10000,
		0x10001 };
	const uint32_t r = rnd();
	return r & 1 ? edges[(r >> 1) % (sizeof(edges) / sizeof(edges[0]))] : rnd();
}

// Random registers: the address registers and the stacks point into the window. `trace` allows the T bits of SR.
static void random_regs(uint32_t pc, int trace)
{
	memset(at(REGS), 0, sizeof(struct m68k_regs));
	for (int i = 0; i < 8; i++)
	{
		wr32(R_D(i), value());
		wr32(R_A(i), i < 7 ? DATA + (rnd() & 0x3FFE) : STACK - (rnd() & 0x1FE));
	}
	wr32(REGS + 72, STACK - 0x400);
	wr32(REGS + 76, rd32(R_A(7)));
	const uint32_t r = rnd();
	uint16_t sr = 0x2000 | (r & 0x071F);
	if (!(r >> 16 & 15))
		sr = r & (trace ? 0xE71F : 0x271F);
	wr16(R_SR, sr);
	wr32(R_PC, pc);
}

// A random extension word that is no address of the clock
static uint16_t word(void)
{
	const uint16_t w = (uint16_t) rnd();
	return (uint16_t) (w - 0x160) < 0xC0 || w >= 0xFF00 ? 0x1000 : w;
}

// The compiled set, written here from the plan and the programmer's reference manual: the length, or 0
static int compiled_length(uint16_t w)
{
	const int line = w >> 12, mode = w >> 3 & 7, opmode = w >> 6 & 7;
	if (line == 7)
		return w & 0x100 ? 0 : 2;                      // MOVEQ
	if (line == 2)
		return mode || opmode ? 0 : 2;                 // MOVE.L Dn,Dn
	if ((line == 0x9 || line == 0xB || line == 0xD) && opmode == 2)
		return mode ? 0 : 2;                           // SUB.L, CMP.L, ADD.L Dn,Dn
	if (line == 5 && (w >> 6 & 3) == 2)
		return mode ? 0 : 2;                           // ADDQ.L, SUBQ.L #,Dn
	if (line == 5 && (w & 0xF8) == 0xC8)
		return 4;                                      // DBcc
	if (line == 6)                                     // Bcc and BRA, without BSR and the long form
		return (w >> 8 & 15) == 1 || (w & 0xFF) == 0xFF ? 0 : w & 0xFF ? 2 : 4;
	return 0;
}

static void sweep(long passes)
{
	long ran = 0;
	for (long pass = 0; pass < passes; pass++)
		for (uint32_t op = 0; op < 0x10000; op++)
		{
			reseed(pass * 0x10000 + op);
			memcpy(at(base), pristine, GUEST_SIZE);
			random_regs(CODE, 0);
			const int length = compiled_length((uint16_t) op);
			int in_set = length != 0;
			wr16(CODE, (uint16_t) op);
			if (length == 4)
			{
				// a displacement within the window, odd now and then
				const uint16_t disp = (uint16_t) (((rnd() % 0x1000) - 0x800) & ~1u) | !(rnd() & 7);
				wr16(CODE + 2, disp);
				wr16(CODE + 4, ILLEGAL);
				in_set = !(disp & 1);
			}
			else if (length == 2)
			{
				wr16(CODE + 2, ILLEGAL);
				in_set = !((op & 0xF000) == 0x6000 && (op & 1));
			}
			else
				for (uint32_t i = 2; i < 24; i += 2)
					wr16(CODE + i, word());
			const uint64_t count = compiled_instructions();
			compare(1);
			if (in_set)
			{
				check(compiled_instructions() == count + 1, "an opcode of the compiled set did not run in compiled code");
				ran++;
			}
			// an F-line instruction may leave the MMU on, which no load of the registers ends
			if (op >> 12 == 0xF)
				fresh("eager", 32);
		}
	printf("sweep: %ld passes, %ld cases ran compiled\n", passes, ran);
}

enum { MOVEQ, MOVEL, ADD, SUB, CMP, ADDQ, SUBQ, BCC, DBCC, OTHER, KINDS };

// A program of 1 to 32 instructions, most of them compiled ones, with branches between them and an end at stub 0
static void program(void)
{
	const int n = 1 + rnd() % 32;
	int kind[33], length[33];
	uint32_t off[34];
	off[0] = 0;
	for (int i = 0; i < n; i++)
	{
		kind[i] = rnd() % KINDS;
		if (kind[i] == OTHER && rnd() % 2)
			kind[i] = rnd() % BCC;
		length[i] = kind[i] == DBCC || (kind[i] == BCC && !(rnd() % 4)) ? 4 : 2;
		off[i + 1] = off[i] + length[i];
	}
	for (int i = 0; i < n; i++)
	{
		const uint16_t reg = rnd() & 7, other = rnd() & 7, data = rnd() & 0xFF;
		uint16_t op = 0;
		switch (kind[i])
		{
			case MOVEQ: op = 0x7000 | reg << 9 | data; break;
			case MOVEL: op = 0x2000 | reg << 9 | other; break;
			case ADD: op = 0xD080 | reg << 9 | other; break;
			case SUB: op = 0x9080 | reg << 9 | other; break;
			case CMP: op = 0xB080 | reg << 9 | other; break;
			case ADDQ: op = 0x5080 | other << 9 | reg; break;
			case SUBQ: op = 0x5180 | other << 9 | reg; break;
			case OTHER: op = rnd() & 1 ? NOP : 0x4840 | reg; break;   // NOP, SWAP
			default:
			{
				// DBcc goes back more often than forward, Bcc forward
				const int back = rnd() % 4 < (kind[i] == DBCC ? 3u : 1u);
				int to = back ? (int) (rnd() % (i + 1)) : i + 1 + (int) (rnd() % (n - i));
				int32_t disp = (int32_t) off[to] - (int32_t) (off[i] + 2);
				if (kind[i] == DBCC)
					op = 0x50C8 | (rnd() & 15) << 8 | reg;
				else
				{
					const unsigned cc = rnd() % 15;
					op = 0x6000 | (cc ? cc + 1 : 0) << 8;
					if (length[i] == 2)
					{
						// 0 is the word form: a branch to itself instead
						if (!disp || disp < -126 || disp > 126)
							disp = -2;
						op |= disp & 0xFF;
					}
				}
				if (length[i] == 4)
					wr16(CODE + off[i] + 2, (uint16_t) disp);
			}
		}
		wr16(CODE + off[i], op);
	}
	END(CODE + off[n]);
}

static void start(uint32_t pc)
{
	reseed(current_case + 1);
	random_regs(pc, 0);
	wr16(R_SR, 0x2000);
}

// ADDQ.L #1,D1; BEQ.B out; ADDQ.L #2,D2; DBF D0,back; out: end
static void loop_at(uint32_t pc)
{
	PUT(pc, 0x5281, 0x6706, 0x5482, 0x51C8, 0xFFF8);
	END(pc + 10);
}

static void blocks(long first, long count)
{
	for (long c = first; c < first + count; c++)
	{
		reseed(c);
		memcpy(at(base), pristine, GUEST_SIZE);
		program();
		for (int state = 0; state < 3; state++)
		{
			random_regs(CODE, !(rnd() % 8));
			for (int i = 0; i < 8; i++)
				if (rnd() & 1)
					wr32(R_D(i), (rnd() & 0xFFFF0000u) | rnd() % 6);
			// the run goes on where the budget ended it, which enters blocks in their middle
			for (int step = 0; step < 4; step++)
			{
				compare(rnd() & 1 ? 1 + rnd() % 8 : 1 + rnd() % 300);
				if (M68K_EVENT_KIND(event) != M68K_EVENT_POLL)
					break;
			}
		}
	}
	// after all these blocks, the JIT's memory has been used up many times over and still takes new ones
	memcpy(at(base), pristine, GUEST_SIZE);
	loop_at(CODE);
	start(CODE);
	wr32(R_D(0), 3);
	const uint64_t count_before = compiled_instructions();
	compare(0);
	check(compiled_instructions() > count_before, "new blocks are still compiled");
	uint64_t compiled = 0, instructions = 0;
	m68k_jit_stats(jit, &compiled, &instructions);
	printf("blocks: cases %ld to %ld, %llu blocks, %llu instructions compiled\n", first, first + count - 1,
		(unsigned long long) compiled, (unsigned long long) instructions);
}

int main(int argc, char** argv)
{
	long count = 0;
	if (argc > 2 && !strcmp(argv[1], "-n"))
	{
		count = atol(argv[2]);
		argc -= 2;
		argv += 2;
	}
	const char* mode = argc > 1 ? argv[1] : "";
	if (strcmp(mode, "sweep") && strcmp(mode, "blocks"))
	{
		fprintf(stderr, "usage: m68k_jit_diff [-n COUNT] sweep|blocks [SEED [CASE]]\n");
		return 2;
	}
	if (argc > 2)
		seed = strtoull(argv[2], NULL, 0);
	setvbuf(stdout, NULL, _IOLBF, 0);
	printf("%s, seed %llu\n", mode, (unsigned long long) seed);
	for (size_t i = 0; i < sizeof(bases) / sizeof(bases[0]) && !base; i++)
		if (mmap(at(bases[i]), GUEST_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0)
			== at(bases[i]))
			base = bases[i];
	if (!base)
	{
		perror("mmap");
		return 1;
	}

	// random memory, every vector to stub 0, and the stubs
	reseed(-1);
	for (uint32_t i = 0; i < GUEST_SIZE; i += 4)
		wr32(base + i, rnd());
	for (uint32_t i = 0; i < 0x400; i += 4)
		wr32(LOWMEM + i, STUBS);
	for (uint32_t i = 0; i < NSTUBS; i++)
		wr16(STUBS + 2 * i, ILLEGAL);

	interp = create("0", M68K_MODEL_68030);
	jit = create("eager", M68K_MODEL_68030);
	uint64_t b, i;
	if (!m68k_jit_stats(jit, &b, &i))
	{
#ifdef M68K_JIT
		printf("FAIL: the engine is built with the JIT and made none\n");
		return 1;
#else
		printf("SKIP: the engine has no JIT\n");
		return 77;
#endif
	}
	memcpy(pristine, at(base), GUEST_SIZE);

	if (!strcmp(mode, "sweep"))
		sweep(count ? count : 3);
	else
		blocks(argc > 3 ? atol(argv[3]) : 0, argc > 3 ? 1 : count ? count : 100000);
	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
