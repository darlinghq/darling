// Copyright (C) 2026 Darling contributors
//
// BRA, Bcc and DBcc with 8 and 16-bit displacements

#include "m68k_jit_diff.h"

static int branch_sweep(uint16_t op)
{
	const int dbcc = (op & 0xF0F8) == 0x50C8;
	// without BSR and the long form
	if (!dbcc && (op >> 12 != 6 || (op >> 8 & 15) == 1 || (op & 0xFF) == 0xFF))
		return -1;
	if (!dbcc && (op & 0xFF))
	{
		wr16(CODE + 2, ILLEGAL);
		return !(op & 1);
	}
	// a displacement within the window, odd now and then
	const uint16_t disp = (uint16_t) (((rnd() % 0x1000) - 0x800) & ~1u) | !(rnd() & 7);
	wr16(CODE + 2, disp);
	wr16(CODE + 4, ILLEGAL);
	return !(disp & 1);
}

static int is_dbcc(uint16_t op)
{
	return (op & 0xF0F8) == 0x50C8;
}

enum { BCC, DBCC, KINDS };

static int branch_random(uint16_t* words)
{
	if (rnd() % KINDS == DBCC)
	{
		words[0] = (uint16_t) (0x50C8 | (rnd() & 15) << 8 | (rnd() & 7));
		return 2;
	}
	const unsigned cc = rnd() % 15;
	words[0] = (uint16_t) (0x6000 | (cc ? cc + 1 : 0) << 8);
	return rnd() % 4 ? 1 : 2;
}

static void branch_place(uint16_t* words, int i, int n, const uint32_t* off)
{
	// DBcc goes back more often than forward, Bcc forward
	const int back = rnd() % 4 < (is_dbcc(words[0]) ? 3u : 1u);
	const int to = back ? (int) (rnd() % (i + 1)) : i + 1 + (int) (rnd() % (n - i));
	int32_t disp = (int32_t) off[to] - (int32_t) (off[i] + 2);
	if (off[i + 1] - off[i] == 4)
		words[1] = (uint16_t) disp;
	else
	{
		// 0 is the word form: a branch to itself instead
		if (!disp || disp < -126 || disp > 126)
			disp = -2;
		words[0] |= disp & 0xFF;
	}
}

static void directed_budget(void)
{
	static const uint32_t budgets[] = { 0, 1, 2, 3, 4, 5, 7, 8, 9, 100, 401 };
	for (size_t i = 0; i < sizeof(budgets) / sizeof(budgets[0]); i++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		loop_at(CODE);
		start(CODE);
		wr32(R_D(0), 100);
		const uint64_t count = compiled_instructions();
		run_all(budgets[i]);
		check(M68K_EVENT_KIND(event) == M68K_EVENT_RETURN, "the loop ended");
		check(budgets[i] == 1 || budgets[i] == 2 || budgets[i] == 3 || compiled_instructions() > count,
			"the DBcc loop ran in compiled code");
	}
}

static void directed_odd(void)
{
	static const uint16_t programs[][2] = { { 0x6003, NOP }, { 0x6000, 0x0005 }, { 0x6605, NOP }, { 0x51C8, 0x0005 } };
	for (size_t i = 0; i < 4; i++)
		for (uint32_t budget = 1; budget < 4; budget++)
		{
			memcpy(at(base), pristine, GUEST_SIZE);
			put(CODE, programs[i], 2);
			for (uint32_t off = 4; off < 32; off += 2)
				wr16(CODE + off, NOP);
			start(CODE);
			wr32(R_D(0), 1);
			const uint64_t count = compiled_instructions();
			compare(budget);
			check(compiled_instructions() == count || budget > 1, "a branch to an odd address is not compiled");
		}
	// the interpreter goes on at an odd address, where the bytes make MOVEQ #1,D0: nothing is compiled there
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x6003, NOP, 0x0070, 0x014A, 0xFC00);   // BRA.B CODE+5
	start(CODE);
	compare(3);
}

static void branch_directed(void)
{
	directed_budget();
	directed_odd();
}

const struct family branch_family = { "branch", KINDS, branch_sweep, branch_random, branch_place, branch_directed };
