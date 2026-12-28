// Copyright (C) 2026 Darling contributors
//
// ADDX, SUBX, NEGX, ABCD, SBCD, NBCD, PACK and UNPK

#include "m68k_jit_diff.h"

static int is_pack(uint16_t op) { return (op & 0xF1F0) == 0x8140 || (op & 0xF1F0) == 0x8180; }

// ADDX, SUBX, ABCD, SBCD, PACK and UNPK, of Dx,Dy or -(Ax),-(Ay)
static int is_pair(uint16_t op)
{
	const int extended = ((op & 0xF130) == 0x9100 || (op & 0xF130) == 0xD100) && (op & 0xC0) != 0xC0;
	return extended || (op & 0xF1F0) == 0xC100 || (op & 0xF1F0) == 0x8100 || is_pack(op);
}

static int extended_sweep(uint16_t op)
{
	const int mode = op >> 3 & 7, negx = (op & 0xFF00) == 0x4000 && (op & 0xC0) != 0xC0, nbcd = (op & 0xFFC0) == 0x4800;
	const int unary = (negx || nbcd) && mode != 1 && (mode != 7 || (op & 7) < 2);
	if (!unary && !is_pair(op))
		return -1;
	// in the middle of a 4 KiB page: an operand across two is left to the interpreter
	for (int i = 0; i < 8; i++)
		wr32(R_A(i), DATA + 0x900);
	wr32(REGS + 76, DATA + 0x900);
	if (!unary)
	{
		if (is_pack(op))
			PUT(CODE + 2, word(), ILLEGAL);
		else
			wr16(CODE + 2, ILLEGAL);
		return 1;
	}
	const struct operand o = { mode, op & 7 };
	const int compiled = sweep_operands(&o, 1, nbcd ? 1 : 1 << (op >> 6 & 3));
	// the low byte of an absolute address
	if (mode == 7)
		at(CODE + (op & 7 ? 5 : 3))[0] &= ~3;
	return compiled;
}

enum { ADDX, SUBX, ABCD, SBCD, PACK, UNPK, NEGX, NBCD, KINDS };

static int extended_random(uint16_t* words)
{
	static const uint16_t pairs[NEGX] = { 0xD100, 0x9100, 0xC100, 0x8100, 0x8140, 0x8180 };
	const int kind = rnd() % KINDS, sz = rnd() % 3;
	if (kind >= NEGX)
	{
		const struct operand o = random_operand(0x1FD);
		words[0] = (uint16_t) ((kind == NEGX ? 0x4000 | sz << 6 : 0x4800) | o.mode << 3 | o.reg);
		return 1 + ea_words(o, kind == NEGX ? 1 << sz : 1, 0, words + 1);
	}
	const int memory = rnd() & 1;
	const int x = memory ? pointer_register() : (int) (rnd() & 7), y = memory ? pointer_register() : (int) (rnd() & 7);
	words[0] = (uint16_t) (pairs[kind] | y << 9 | memory << 3 | x | (kind <= SUBX ? sz << 6 : 0));
	if (kind != PACK && kind != UNPK)
		return 1;
	words[1] = word();
	return 2;
}

const struct family extended_family = { "extended", KINDS, extended_sweep, extended_random, NULL, NULL };
