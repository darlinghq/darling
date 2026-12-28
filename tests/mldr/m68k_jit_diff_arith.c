// Copyright (C) 2026 Darling contributors
//
// ADD.L, SUB.L, CMP.L Dn,Dn and ADDQ.L, SUBQ.L #,Dn

#include "m68k_jit_diff.h"

static int arith_sweep(uint16_t op)
{
	const int line = op >> 12, mode = op >> 3 & 7;
	const int registers = (line == 0x9 || line == 0xB || line == 0xD) && (op >> 6 & 7) == 2;
	const int quick = line == 5 && (op >> 6 & 3) == 2;
	if (mode || !(registers || quick))
		return -1;
	wr16(CODE + 2, ILLEGAL);
	return 1;
}

enum { ADD, SUB, CMP, ADDQ, SUBQ, KINDS };

static int arith_random(uint16_t* words)
{
	static const uint16_t ops[KINDS] = { 0xD080, 0x9080, 0xB080, 0x5080, 0x5180 };
	const uint16_t reg = rnd() & 7, other = rnd() & 7;
	const int kind = rnd() % KINDS;
	words[0] = (uint16_t) (ops[kind] | (kind >= ADDQ ? other << 9 | reg : reg << 9 | other));
	return 1;
}

const struct family arith_family = { "arith", KINDS, arith_sweep, arith_random, NULL, NULL };
