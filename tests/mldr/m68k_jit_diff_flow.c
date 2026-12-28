// Copyright (C) 2026 Darling contributors
//
// RTS

#include "m68k_jit_diff.h"

#define RTS 0x4E75

static void stack_at(uint32_t a)
{
	wr32(R_A(7), a);
	wr32(REGS + 76, a);
}

static int flow_sweep(uint16_t op)
{
	if (op != RTS)
		return -1;
	wr16(R_SR, 0x2000 | (rnd() & 0x1F));
	stack_at(STACK - 0x100);
	wr32(STACK - 0x100, CODE + 0x100);
	return 1;
}

// PEA (target).L; RTS
static int flow_random(uint16_t* words)
{
	words[0] = 0x4879;
	words[3] = RTS;
	return 4;
}

static void flow_place(uint16_t* words, int i, int n, const uint32_t* off)
{
	const int to = !(rnd() % 4) ? (int) (rnd() % (i + 1)) : i + 1 + (int) (rnd() % (n - i));
	words[1] = HI(CODE + off[to]);
	words[2] = LO(CODE + off[to]);
}

// ADDQ.L #1,D2; RTS to targets that are compiled or not: the return is left to the interpreter for an odd one, and faults
// for one whose two words cannot be read, the first or the second
static void flow_directed(void)
{
	// a page with nothing mapped before it
	const uint32_t lone = base + 0x90000u;
	const uint32_t targets[] = { CODE + 0x100, 0x2000, CODE + 0x101, base + 0xA0000u, EDGE + page - 2, lone - 2 };
	const uint64_t done[] = { 2, 2, 1, 1, 1, 1 };
	if (!map_at(lone, page))
		return;
	for (size_t t = 0; t < 6; t++)
		for (uint32_t budget = 0; budget < 4; budget++)
		{
			memcpy(at(base), pristine, GUEST_SIZE);
			PUT(CODE, 0x5282, RTS);
			END(CODE + 0x100);
			END(LOWMEM + 0x2000);
			start(CODE);
			stack_at(DATA + 0x100);
			wr32(DATA + 0x100, targets[t]);
			const uint64_t count = compiled_instructions();
			compare(budget);
			check(budget == 1 || compiled_instructions() == count + done[t], "RTS in compiled code");
		}
	munmap(at(lone), page);
}

const struct family flow_family = { "flow", 1, flow_sweep, flow_random, flow_place, flow_directed };
