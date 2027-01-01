// Copyright (C) 2026 Darling contributors
//
// ASL, ASR, LSL, LSR, ROXL, ROXR, ROL, ROR of a data register and, by one, of a word in memory

#include "m68k_jit_diff.h"

// bits 9 and 10 of a memory form, bits 3 and 4 of a register form
enum { AS, LS, ROX, RO };

static int shift_sweep(uint16_t op)
{
	if (op >> 12 != 0xE)
		return -1;
	if ((op >> 6 & 3) != 3)
	{
		wr16(CODE + 2, ILLEGAL);
		return 1;
	}
	const int mode = op >> 3 & 7;
	if (op & 0x800 || mode < 2 || (mode == 7 && (op & 7) > 1))
		return -1;
	// in the middle of a 4 KiB page: an operand across two is left to the interpreter
	for (int i = 0; i < 8; i++)
		wr32(R_A(i), DATA + 0x900);
	wr32(REGS + 76, DATA + 0x900);
	wr16(R_SR, 0x2000 | (rnd() & 0x1F));
	const struct operand o = { mode, op & 7 };
	const int compiled = sweep_operands(&o, 1, 2);
	// the low byte of an absolute address
	if (mode == 7)
		at(CODE + (op & 7 ? 5 : 3))[0] &= ~3;
	return compiled;
}

static uint16_t memory_form(int type, int left, struct operand o)
{
	return (uint16_t) (0xE0C0 | type << 9 | left << 8 | o.mode << 3 | o.reg);
}

static uint16_t register_form(int type, int left, int sz, int by_register, int count, int reg)
{
	return (uint16_t) (0xE000 | count << 9 | left << 8 | sz << 6 | by_register << 5 | type << 3 | reg);
}

static int shift_random(uint16_t* words)
{
	const int type = rnd() & 3, left = rnd() & 1;
	if (!(rnd() % 4))
	{
		const struct operand o = random_operand(0x1FC);
		words[0] = memory_form(type, left, o);
		return 1 + ea_words(o, 2, 0, words + 1);
	}
	words[0] = register_form(type, left, rnd() % 3, rnd() & 1, rnd() & 7, rnd() & 7);
	return 1;
}

static const uint32_t values[] = {
	0, 1, 2, 3, 0x7F, 0x80, 0xFF, 0x100, 0x7FFF, 0x8000, 0xC000, 0x4000, 0xFFFF, 0x10000, 0x40000000, 0x7FFFFFFF,
	0x80000000u, 0x80000001u, 0xC0000000u, 0xFFFFFFFEu, 0xFFFFFFFFu, 0x55555555, 0xAAAAAAAAu, 0x12345678,
};
#define NVALUES (sizeof(values) / sizeof(values[0]))

// The instructions of `words` between START and END, with X and the other flags as given, all of them compiled
static void one_case(const uint16_t* words, size_t n, uint32_t d0, uint32_t d1, uint16_t ccr)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	put(CODE, words, n);
	END(CODE + 2 * (uint32_t) n);
	start(CODE);
	wr16(R_SR, 0x2000 | ccr);
	wr32(R_D(0), d0);
	wr32(R_D(1), d1);
	wr32(R_D(2), 0xFFFFFFFFu);
	wr32(R_D(3), 1);
	const uint64_t count = compiled_instructions();
	compare(0);
	check(compiled_instructions() == count + n, "a shift ran in compiled code");
}

// Every count for every type, direction and size with X set and cleared, and with the count register shifted
static void directed_counts(void)
{
	for (int type = 0; type < 4; type++)
		for (int left = 0; left < 2; left++)
			for (int sz = 0; sz < 3; sz++)
				for (uint32_t x = 0; x < 2; x++)
				{
					// the flags besides X are the opposite of it, so that each of them is seen to be written
					const uint16_t ccr = x ? 0x10 : 0x0F;
					for (uint32_t k = 0; k < 64; k++)
					{
						const uint16_t by_d0 = register_form(type, left, sz, 1, 0, 1);
						for (size_t v = 0; v < NVALUES; v++)
							one_case(&by_d0, 1, (rnd() & ~63u) | k, values[v], ccr);
						const uint16_t itself = register_form(type, left, sz, 1, 1, 1);
						one_case(&itself, 1, 0, (rnd() & ~63u) | k, ccr);
						one_case(&itself, 1, 0, 0xFFFFFFC0u | k, ccr ^ 0x1F);
					}
					for (int k = 0; k < 8; k++)
						for (size_t v = 0; v < NVALUES; v++)
						{
							const uint16_t by_immediate = register_form(type, left, sz, 0, k, 1);
							one_case(&by_immediate, 1, 0, values[v], ccr);
						}
				}
}

// The X of an ADD.L stays through a shift by 0, is what ROXL takes, and is replaced by a shift
static void directed_extend(void)
{
	for (int type = 0; type < 4; type++)
		for (int left = 0; left < 2; left++)
			for (uint32_t k = 0; k < 3; k++)
				for (uint32_t x = 0; x < 2; x++)
				{
					// ADD.L D2,D3; shift.L D0,D1 or #,D1; and the same before an ADD.L, which overwrites all flags
					const uint16_t words[] = { 0xD682, register_form(type, left, 2, k < 2, 0, 1), 0xD682 };
					for (int n = 2; n <= 3; n++)
						one_case(words, n, k, 0x80000001u, x ? 0x10 : 0);
				}
}

// Every memory form through (A0), (A0)+ and -(A0) on words at the limits, with X set and cleared. No instruction after it
// writes a flag, so each flag that it leaves is compared.
static void directed_memory_values(void)
{
	for (int type = 0; type < 4; type++)
		for (int left = 0; left < 2; left++)
			for (int mode = 2; mode <= 4; mode++)
				for (size_t v = 0; v < NVALUES; v++)
					for (uint32_t x = 0; x < 2; x++)
					{
						memcpy(at(base), pristine, GUEST_SIZE);
						const struct operand o = { mode, 0 };
						PUT(CODE, memory_form(type, left, o));
						END(CODE + 2);
						start(CODE);
						wr16(R_SR, 0x2000 | (x ? 0x10 : 0x0F));
						wr32(R_A(0), mode == 4 ? DATA + 2 : DATA);
						wr16(DATA, (uint16_t) values[v]);
						const uint64_t count = compiled_instructions();
						compare(0);
						check(compiled_instructions() == count + 1, "a memory shift ran in compiled code");
					}
}

// Every memory form on (A0), (A0)+, -(A0) and (A7)+ at `a0`, between two instructions
static void shift_access(uint32_t a0)
{
	for (int type = 0; type < 4; type++)
		for (int mode = 2; mode <= 4; mode++)
			for (int a7 = 0; a7 < 2; a7++)
			{
				// for A7, MOVEA.L A0,A7 before it
				const struct operand o = { mode, a7 ? 7 : 0 };
				const uint16_t words[] = { 0x2E48, memory_form(type, rnd() & 1, o) };
				const uint32_t ea = mode == 4 ? a0 - 2 : a0;
				const uint64_t compiled = run_access(words + !a7, 1 + a7, a0, DATA);
				const int across = (ea & 0xFFF) > 0x1000u - 2;
				check(compiled == (uint64_t) a7 + (M68K_EVENT_KIND(event) == M68K_EVENT_FAULT ? 1 : across ? 2 : 3),
					"an operand across two pages, and only that, is left to the interpreter");
			}
}

// ROXL.W and ROXR.W -(A0), the largest host code, weigh 2
static void directed_large(void)
{
	const uint16_t largest = 0xE4E0;
	large_blocks(&largest, 1, 0x0100);

	// 64 of them are two blocks
	fresh("eager", 32);
	memcpy(at(base), pristine, GUEST_SIZE);
	for (uint32_t k = 0; k < 64; k++)
		wr16(CODE + 2 * k, largest);
	END(CODE + 128);
	start(CODE);
	wr32(R_A(0), DATA + 0x900);
	compare(0);
	uint64_t blocks = 0, instructions = 0;
	m68k_jit_stats(jit, &blocks, &instructions);
	check(blocks == 2 && instructions == 64, "a block of shifts is limited by its weight");
}

static void shift_directed(void)
{
	directed_counts();
	directed_extend();
	directed_memory_values();
	directed_large();

	// a page with nothing mapped on either side
	const uint32_t lone = base + 0x90000u;
	if (!map_at(lone, page))
		return;
	extra = lone;
	for (int d = -4; d <= 4; d++)
	{
		shift_access(lone + d);
		shift_access(lone + page + d);
		shift_access(DATA + 0x1000 + d);
		shift_access(0x3000 + d);          // low memory, which compiled code reaches through the engine
		shift_access(0x10000 + d);
	}
	// a read that succeeds and a write that faults
	extra = 0;
	if (mprotect(at(lone), page, PROT_READ))
		check(0, "cannot write-protect a page");
	shift_access(lone + 8);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_FAULT, "the write faulted");
	munmap(at(lone), page);

	// LSL (A0) turns MOVE.W D2,D1 into BCC.S, which takes the C of the shift after the block was left
	static const uint16_t leaves[] = { 0xE3D0, 0x2640, 0x2640, 0x3202, 0x5284, 0x5284, 0x5285 };
	store_into_code(CODE, leaves, 7, CODE + 6, 0);

	// the word that LSR, LSL or ROR (A0) makes of the block's MOVEQ #1,D2, and ROXL of it with X set
	static const uint16_t stores[] = { 0xE2D0, 0xE3D0, 0xE6D0, 0xE5D0 };
	for (size_t i = 0; i < sizeof(stores) / sizeof(stores[0]); i++)
		for (uint32_t in_lowmem = 0; in_lowmem < 2; in_lowmem++)
		{
			const uint16_t words[] = { stores[i], 0x5283, 0x5284, 0x7401, 0x5285 };
			const uint32_t pc = in_lowmem ? LOWMEM + 0x3000 : CODE;
			store_into_code(pc, words, 5, (in_lowmem ? 0x3000 : CODE) + 6, 0);
		}
}

const struct family shift_family = { "shift", 8, shift_sweep, shift_random, NULL, shift_directed };
