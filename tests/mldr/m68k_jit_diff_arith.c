// Copyright (C) 2026 Darling contributors
//
// ADD.L, SUB.L, CMP.L Dn,Dn, ADDQ.L, SUBQ.L #,Dn and ADDQ, SUBQ to memory

#include "m68k_jit_diff.h"

static int arith_sweep(uint16_t op)
{
	const int line = op >> 12, mode = op >> 3 & 7;
	const int registers = (line == 0x9 || line == 0xB || line == 0xD) && (op >> 6 & 7) == 2;
	const int quick = line == 5 && (op >> 6 & 3) == 2;
	if (line == 5 && (op >> 6 & 3) != 3 && mode >= 2 && (mode < 7 || (op & 7) < 2))
	{
		// in the middle of a 4 KiB page: an operand across two is left to the interpreter
		for (int i = 0; i < 8; i++)
			wr32(R_A(i), DATA + 0x900);
		wr32(REGS + 76, DATA + 0x900);
		wr16(R_SR, 0x2000 | (rnd() & 0x1F));
		const struct operand o = { mode, op & 7 };
		const int compiled = sweep_operands(&o, 1, 1 << (op >> 6 & 3));
		// the low byte of an absolute address
		if (mode == 7)
			at(CODE + (op & 7 ? 5 : 3))[0] &= ~3;
		return compiled;
	}
	if (mode || !(registers || quick))
		return -1;
	wr16(CODE + 2, ILLEGAL);
	return 1;
}

enum { ADD, SUB, CMP, ADDQ, SUBQ, ADDQM, SUBQM, KINDS };

static int arith_random(uint16_t* words)
{
	static const uint16_t ops[ADDQM] = { 0xD080, 0x9080, 0xB080, 0x5080, 0x5180 };
	const uint16_t reg = rnd() & 7, other = rnd() & 7;
	const int kind = rnd() % KINDS;
	if (kind >= ADDQM)
	{
		const int sz = rnd() % 3;
		const struct operand o = random_operand(0x1FC);
		words[0] = (uint16_t) ((kind == SUBQM ? 0x5100 : 0x5000) | other << 9 | sz << 6 | o.mode << 3 | o.reg);
		return 1 + ea_words(o, 1 << sz, 0, words + 1);
	}
	words[0] = (uint16_t) (ops[kind] | (kind >= ADDQ ? other << 9 | reg : reg << 9 | other));
	return 1;
}

// ADDQ.W or SUBQ.L and their relatives on (A0), (A0)+ and -(A0) at `a0`, between two instructions
static void quick_access(uint32_t a0)
{
	for (int sz = 0; sz < 3; sz++)
		for (int mode = 2; mode <= 4; mode++)
			for (int sub = 0; sub < 2; sub++)
			{
				const int size = 1 << sz;
				const uint16_t op = (uint16_t) (0x5000 | (rnd() & 7) << 9 | sub << 8 | sz << 6 | mode << 3);
				const uint32_t ea = mode == 4 ? a0 - size : a0;
				const uint64_t compiled = run_access(&op, 1, a0, DATA);
				const int across = (ea & 0xFFF) > 0x1000u - size;
				check(compiled == (M68K_EVENT_KIND(event) == M68K_EVENT_FAULT ? 1 : across ? 2 : 3),
					"an operand across two pages, and only that, is left to the interpreter");
			}
}

static void arith_directed(void)
{
	// a page with nothing mapped on either side
	const uint32_t lone = base + 0x90000u;
	if (!map_at(lone, page))
		return;
	extra = lone;
	for (int d = -4; d <= 4; d++)
	{
		quick_access(lone + d);
		quick_access(lone + page + d);
		quick_access(DATA + 0x1000 + d);
		quick_access(0x3000 + d);          // low memory, which compiled code reaches through the engine
		quick_access(0x10000 + d);
	}
	// a read that succeeds and a write that faults
	extra = 0;
	if (mprotect(at(lone), page, PROT_READ))
		check(0, "cannot write-protect a page");
	quick_access(lone + 8);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_FAULT, "the write faulted");
	munmap(at(lone), page);

	// left to the interpreter as the block's first instruction, and in a loop: ADDQ.W #1,(A0)+; DBF D0
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x5258, 0x51C8, 0xFFFC);
	END(CODE + 6);
	for (int first = 0; first < 2; first++)
	{
		start(CODE);
		wr32(R_D(0), 8);
		wr32(R_A(0), DATA + 0x1000 - (first ? 1 : 7));
		run_all(0);
		check(M68K_EVENT_KIND(event) == M68K_EVENT_RETURN, "the loop ended");
	}

	// ADDQ.W #1,(A0) makes the block's MOVEQ #1,D2 a MOVEQ #2,D2
	static const uint16_t words[] = { 0x5250, 0x5283, 0x5284, 0x7401, 0x5285 };
	store_into_code(CODE, words, 5, CODE + 6, 0);

	// ADDQ.W #1,(A0) makes an ADDQ.L #1,D7, which wrote all flags, an ADDQ.L #1,A0, which writes none; LEA (A1),A2 twice
	// between them
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x5250, 0x45D1, 0x45D1, 0x5287);
	END(CODE + 8);
	start(CODE);
	wr16(R_SR, 0x201F);
	wr32(R_A(0), CODE + 6);
	uint64_t count = compiled_instructions();
	compare(0);
	check(compiled_instructions() > count, "the storing block ran compiled");

	static const uint16_t largest = 0x5090;   // ADDQ.L #,(A0)
	large_blocks(&largest, 1, 0x0E00);
}

const struct family arith_family = { "arith", KINDS, arith_sweep, arith_random, NULL, arith_directed };
