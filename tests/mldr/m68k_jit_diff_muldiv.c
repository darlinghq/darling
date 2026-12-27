// Copyright (C) 2026 Darling contributors
//
// MULU, MULS, DIVU and DIVS with word and long operands

#include "m68k_jit_diff.h"

// the extension word of the long forms
#define SIGNED 0x800
#define WIDE 0x400
#define EXT(dl, dh, flags) ((uint16_t) ((dl) << 12 | (flags) | (dh)))
// all effective addresses but An
#define DATA_MODES 0xFFD

static const uint32_t limits[] = { 0, 1, 2, 3, 0x7F, 0x80, 0x7FFF, 0x8000, 0x8001, 0xFFFF, 0x10000, 0x10001,
	0x40000000, 0x7FFFFFFF, 0x80000000, 0x80000001, 0xFFFF0000, 0xFFFF7FFF, 0xFFFF8000, 0xFFFFFFFE, 0xFFFFFFFF };
#define NLIMITS (sizeof(limits) / sizeof(limits[0]))

static uint32_t limit(void)
{
	return rnd() % 4 ? limits[rnd() % NLIMITS] : rnd();
}

static int muldiv_sweep(uint16_t op)
{
	const int line = op >> 12, mode = op >> 3 & 7, reg = op & 7;
	const int word_form = (line == 0x8 || line == 0xC) && (op & 0xC0) == 0xC0;
	if ((!word_form && (op & 0xFF80) != 0x4C00) || mode == 1 || (mode == 7 && reg > 4))
		return -1;
	const int divide = word_form ? line == 0x8 : op >> 6 & 1;
	const uint16_t ext = (uint16_t) rnd();
	const int dh = ext & 7, wide = !word_form && ext & WIDE;
	const struct operand o = { mode, reg };
	const int compiled = sweep_operands(&o, 1, word_form ? 2 : 4);
	if (!word_form)
	{
		memmove(at(CODE + 4), at(CODE + 2), 12);
		wr16(CODE + 2, ext);
	}
	if (!divide)
		return compiled;
	// a small dividend and a divisor that is not zero, so that the quotient fits
	for (int i = 0; i < 8; i++)
		wr32(R_D(i), 1 + rnd() % 63);
	if (wide)
		wr32(R_D(dh), 0);
	return compiled && !(wide && !mode && reg == dh);
}

enum { MULUW, MULSW, DIVUW, DIVSW, MULL32, MULL64, DIVL32, DIVL64, KINDS };

// MOVE.L #value,Dn
static int load(uint16_t* out, int n, uint32_t value)
{
	out[0] = (uint16_t) (0x203C | n << 9);
	out[1] = HI(value);
	out[2] = LO(value);
	return 3;
}

// A division by an immediate whose quotient is at an end of its range, or just outside it
static int boundary(uint16_t* words)
{
	const int lng = rnd() & 1, sign = rnd() & 1, wide = lng && rnd() & 1;
	const int dl = rnd() & 7, dh = (dl + 1) & 7;
	const uint64_t top = 1ull << (lng ? 32 : 16);
	const int64_t ends[] = { (int64_t) (sign ? top / 2 : top) - 1, -(int64_t) (sign ? top / 2 : 0) };
	const int end = sign && rnd() & 1;
	const int64_t q = ends[end] + (rnd() & 1 ? (end ? -1 : 1) : 0);
	int64_t d = 1 + rnd() % 100;
	if (sign && rnd() & 1)
		d = -d;
	const int64_t rest = (int64_t) (rnd() % (uint32_t) (d < 0 ? -d : d));
	const uint64_t dividend = (uint64_t) (q * d + (q * d < 0 ? -rest : rest));
	int n = load(words, dl, (uint32_t) dividend);
	const int64_t high = (int32_t) (dividend >> 32);
	if (wide && high >= -128 && high < 128)
		words[n++] = (uint16_t) (0x7000 | dh << 9 | (high & 0xFF));
	if (!lng)
	{
		words[n++] = (uint16_t) (0x80FC | dl << 9 | sign << 8);
		words[n++] = (uint16_t) d;
		return n;
	}
	words[n++] = 0x4C7C;
	words[n++] = EXT(dl, wide ? dh : (int) (rnd() & 7), (sign ? SIGNED : 0) | (wide ? WIDE : 0));
	words[n++] = HI((uint32_t) d);
	words[n++] = LO((uint32_t) d);
	return n;
}

static int muldiv_random(uint16_t* words)
{
	if (!(rnd() % 6))
		return boundary(words);
	const int kind = rnd() % KINDS;
	const int word_form = kind < MULL32;
	const int divide = kind == DIVUW || kind == DIVSW || kind >= DIVL32;
	const int size = word_form ? 2 : 4;
	const struct operand o = random_operand(DATA_MODES);
	const int dl = rnd() & 7, dh = rnd() % 4 ? (int) (rnd() & 7) : dl;
	int n = 0;
	// a register operand, a factor or the dividend at a limit
	if (!(rnd() % 3))
		n = load(words, !o.mode && rnd() & 1 ? o.reg : rnd() & 3 ? dl : dh, limit());
	uint16_t* const op = words + n;
	int length = 1;
	if (word_form)
		op[0] = (uint16_t) ((divide ? 0x80C0 : 0xC0C0) | dl << 9 | (kind == MULSW || kind == DIVSW) << 8);
	else
	{
		op[0] = divide ? 0x4C40 : 0x4C00;
		// with the reserved bits as they come
		op[1] = EXT(dl, dh, (rnd() & 1 ? SIGNED : 0) | (kind == MULL64 || kind == DIVL64 ? WIDE : 0) | (rnd() & 0x83F8));
		length = 2;
	}
	op[0] |= (uint16_t) (o.mode << 3 | o.reg);
	const int ext = ea_words(o, size, 1, op + length);
	if (o.mode == 7 && o.reg == 4)
	{
		const uint32_t v = limit();
		op[length] = word_form ? LO(v) : HI(v);
		op[length + 1] = LO(v);
	}
	return n + length + ext;
}

const struct family muldiv_family = { "muldiv", KINDS, muldiv_sweep, muldiv_random, NULL, NULL };
