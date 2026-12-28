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

const struct family shift_family = { "shift", 8, shift_sweep, shift_random, NULL, NULL };
