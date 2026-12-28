// Copyright (C) 2026 Darling contributors
//
// BFTST, BFEXTU, BFEXTS, BFFFO, BFCHG, BFCLR, BFSET and BFINS on Dn and memory

#include "m68k_jit_diff.h"

// bits 8 to 10 of the opcode
enum { TST, EXTU, CHG, EXTS, CLR, FFO, SET, INS, KINDS };
#define OP(kind) ((uint16_t) (0xE8C0 | (kind) << 8))

static int changes(int kind) { return kind == CHG || kind == CLR || kind == SET || kind == INS; }

// the operands of the kind, as a set of the 12 modes: Dn, the control modes and, for one that only reads, the pc-relative
static unsigned modes(int kind) { return changes(kind) ? 0x1E5 : 0x7E5; }

// Do and Dw say that offset and width are in data registers
static uint16_t extension(int dn, int do_, int offset, int dw, int width)
{
	return (uint16_t) (dn << 12 | do_ << 11 | offset << 6 | dw << 5 | width);
}

// an offset for a data register that keeps memory operands near
static uint32_t near_offset(void) { return rnd() % 81 - 40; }

static int bitfield_sweep(uint16_t op)
{
	if ((op & 0xF8C0) != 0xE8C0)
		return -1;
	const int kind = op >> 8 & 7, mode = op >> 3 & 7, reg = op & 7;
	const int m = mode < 7 ? mode : 7 + reg;
	if (m > 11 || !(modes(kind) >> m & 1))
		return -1;
	const struct operand o = { mode, reg };
	uint16_t words[3];
	words[0] = (uint16_t) rnd();
	const int n = m ? ea_words(o, 4, 1, words + 1) : 0;
	int compiled = 1;
	if (m)
	{
		// the middle of a 4 KiB page: a field that is changed across two is left to the interpreter
		for (int i = 0; i < 8; i++)
		{
			wr32(R_D(i), near_offset());
			wr32(R_A(i), DATA + 0x900);
		}
		wr32(REGS + 76, DATA + 0x900);
		wr16(R_SR, 0x2000 | (rnd() & 0x1F));
		if (m == 7)
			words[1] = (uint16_t) (0x1800 + rnd() % 0x100);
		if (m == 8)
			words[2] = (uint16_t) (LO(DATA) + 0x900 + rnd() % 0x100);
		// now and then the full format, which is left to the interpreter
		if ((m == 6 || m == 10) && !(rnd() % 8))
		{
			words[1] |= 0x100;
			compiled = 0;
		}
	}
	put(CODE + 2, words, 1 + n);
	wr16(CODE + 4 + 2 * n, ILLEGAL);
	return compiled;
}

static int bitfield_random(uint16_t* words)
{
	const int kind = rnd() % KINDS;
	const struct operand o = random_operand(rnd() % 3 ? modes(kind) & ~1u : 1);
	const uint32_t r = rnd();
	// for a memory operand the offset is mostly in D4 to D7, which are mostly small
	int do_ = r & 1, offset = r >> 1 & 31, n = 0;
	if (do_)
	{
		offset = o.mode && r >> 6 & 7 ? 4 + (r >> 9 & 3) : r >> 9 & 7;
		// and now and then negative
		if (o.mode && !(r >> 11 & 3))
			words[n++] = (uint16_t) (0x7000 | offset << 9 | (uint8_t) near_offset());
	}
	words[n++] = (uint16_t) (OP(kind) | o.mode << 3 | o.reg);
	words[n++] = extension(r >> 13 & 7, do_, offset, r >> 16 & 1, r >> 17 & 31) | (uint16_t) (r & 0x8000);
	return n + (o.mode ? ea_words(o, 4, 0, words + n) : 0);
}

const struct family bitfield_family = { "bitfield", KINDS, bitfield_sweep, bitfield_random, NULL, NULL };
