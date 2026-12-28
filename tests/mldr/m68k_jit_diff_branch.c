// Copyright (C) 2026 Darling contributors
//
// BRA, Bcc and DBcc with 8 and 16-bit displacements

#include "m68k_jit_diff.h"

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

void branch_directed(void)
{
	directed_budget();
	directed_odd();
}
