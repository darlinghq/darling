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

// One instruction between two others, in the registers that start() and the caller have set. A compiled one that faults or
// is left to the interpreter changes the number of the compiled instructions; `expected` is that number.
static void one(uint16_t op, uint16_t ext, uint64_t expected)
{
	PUT(CODE, 0x5282, op, ext, 0x5283);   // ADDQ.L #1,D2; the instruction; ADDQ.L #1,D3
	END(CODE + 8);
	const uint64_t count = compiled_instructions();
	compare(0);
	check(compiled_instructions() == count + expected, "the bit field instruction ran as expected");
}

static uint32_t pattern(void)
{
	switch (rnd() % 5)
	{
		case 0: return 0;
		case 1: return 0xFFFFFFFFu;
		case 2: return 1u << (rnd() & 31);
		case 3: return ~(1u << (rnd() & 31));
		default: return rnd();
	}
}

static void setup(void)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	start(CODE);
	wr16(R_SR, 0x2000 | (rnd() & 0x1F));
}

// every offset and width on D0, as immediates and in D4 and D5, which have bits above those that count
static void registers(void)
{
	for (int kind = 0; kind < KINDS; kind++)
		for (int offset = 0; offset < 32; offset++)
			for (int width = 0; width < 32; width++)
				for (int in_registers = 0; in_registers < 2; in_registers++)
				{
					setup();
					wr32(R_D(0), pattern());
					wr32(R_D(1), pattern());
					wr32(R_D(4), (rnd() & ~31u) | offset);
					wr32(R_D(5), (rnd() & ~31u) | width);
					one(OP(kind), in_registers ? extension(1, 1, 4, 1, 5) : extension(1, 0, offset, 0, width), 3);
				}
	// the result, the offset, the width and the operand in the same registers
	for (int i = 0; i < 4000; i++)
	{
		setup();
		wr32(R_D(0), rnd() & 1 ? pattern() : rnd() % 64);
		wr32(R_D(1), rnd() & 1 ? pattern() : rnd() % 64);
		const uint32_t r = rnd();
		one((uint16_t) (OP(i % KINDS) | (r & 1)), extension(r >> 1 & 1, 1, r >> 2 & 1, 1, r >> 3 & 1), 3);
	}
}

// the data around DATA+0x900: random, or the same byte everywhere, so that fields are all zeros or all ones
static void fill(void)
{
	const uint32_t r = rnd();
	if (r & 3)
		memset(at(DATA + 0x8F0), r & 1 ? 0 : 0xFF, 0x20);
}

// (A0){offset:width} at DATA+0x900
static void memory(void)
{
	for (int kind = 0; kind < KINDS; kind++)
		for (int width = 0; width < 32; width++)
		{
			for (int offset = -40; offset <= 40; offset++)
			{
				setup();
				fill();
				wr32(R_A(0), DATA + 0x900);
				wr32(R_D(1), pattern());
				wr32(R_D(4), offset);
				wr32(R_D(5), (rnd() & ~31u) | width);
				one((uint16_t) (OP(kind) | 0x10), extension(1, 1, 4, rnd() & 1, 5), 3);
				setup();
				fill();
				wr32(R_A(0), DATA + 0x900);
				wr32(R_D(1), pattern());
				wr32(R_D(4), offset);
				wr32(R_D(5), (rnd() & ~31u) | width);
				one((uint16_t) (OP(kind) | 0x10), extension(1, 1, 4, 1, 5), 3);
			}
			for (int offset = 0; offset < 32; offset++)
			{
				setup();
				fill();
				wr32(R_A(0), DATA + 0x900);
				wr32(R_D(1), pattern());
				one((uint16_t) (OP(kind) | 0x10), extension(1, 0, offset, 0, width), 3);
			}
		}
	// any 32 bits of offset, with A0 making up for them; the result and width in the offset's register too
	for (int i = 0; i < 8000; i++)
	{
		setup();
		fill();
		const uint32_t r = rnd();
		const uint32_t offset = r & 1 ? rnd() : (r & 2 ? 0x80000000u : 0x7FFFFFFFu) - (r & 4 ? rnd() % 40 : 0);
		const uint32_t target = DATA + 0x900 + (r >> 3 & 7);
		wr32(R_D(4), offset);
		wr32(R_A(0), target - (uint32_t) ((int32_t) offset >> 3));
		const int dn = r >> 6 & 1 ? 4 : 1, width = r >> 7 & 1 ? 4 : 5;
		one((uint16_t) (OP(i % KINDS) | 0x10), extension(dn, 1, 4, r >> 8 & 1, width), 3);
	}
	// (d8,A0,A1.L*2) with A1 small
	for (int i = 0; i < 2000; i++)
	{
		setup();
		wr32(R_A(0), DATA + 0x900);
		wr32(R_A(1), rnd() % 32);
		PUT(CODE, 0x5282, (uint16_t) (OP(i % KINDS) | 0x30), extension(rnd() & 7, 0, rnd() & 31, 0, rnd() & 31),
			(uint16_t) (0x9A00 | (rnd() & 0x1F)), 0x5283);
		END(CODE + 10);
		const uint64_t count = compiled_instructions();
		compare(0);
		check(compiled_instructions() == count + 3, "an indexed bit field ran in compiled code");
	}
}

// Every kind on (A0){offset:width} at a0, with the offset and width given as immediates; `crosses` says that the bytes
// a0 to a0+4 are not in one page
static void around(uint32_t a0)
{
	static const int fields[][2] = { { 0, 1 }, { 0, 0 }, { 1, 0 }, { 7, 26 }, { 7, 25 }, { 3, 30 }, { 17, 16 } };
	for (int kind = 0; kind < KINDS; kind++)
		for (size_t f = 0; f < sizeof(fields) / sizeof(fields[0]); f++)
		{
			const int offset = fields[f][0], width = fields[f][1];
			const uint32_t ea = a0 + offset / 8;
			const int crosses = changes(kind) && (ea & 0xFFF) > 0x1000 - 5;
			setup();
			if (extra)
				memset(at(extra), 0x5A, page);
			wr32(R_A(0), a0);
			PUT(CODE, 0x5282, (uint16_t) (OP(kind) | 0x10), extension(1, 0, offset, 0, width), 0x5283);
			END(CODE + 8);
			const uint64_t count = compiled_instructions();
			compare(0);
			const uint64_t compiled = compiled_instructions() - count;
			check(compiled == (M68K_EVENT_KIND(event) == M68K_EVENT_FAULT ? 1 : crosses ? 2 : 3),
				"a changed field across two pages, and only that, is left to the interpreter");
		}
}

static void accesses(void)
{
	// a page with nothing mapped on either side
	const uint32_t lone = base + 0xA0000u;
	if (!map_at(lone, page))
		return;
	extra = lone;
	for (int d = -10; d <= 6; d++)
	{
		around(lone + d);
		around(lone + page + d);
		around(DATA + 0x1000 + d);
		around(0x3000 + d);          // low memory, which compiled code reaches through the engine
		around(0x10000 + d);
	}
	// reads that succeed and writes that fault, and a fifth byte that cannot be read
	extra = 0;
	if (mprotect(at(lone), page, PROT_READ))
		check(0, "cannot write-protect a page");
	around(lone + 8);
	around(lone + page - 4);
	munmap(at(lone), page);

	// 24-bit addresses: the top byte of A0 is not part of the address
	fresh("eager", 24);
	for (int d = -6; d <= 6; d++)
	{
		around(0xAB000000u | (DATA + 0x900 + d));
		around(0x55000000u | (0x3000 + d));
	}
	fresh("eager", 32);
}

// MOVEQ #1,D2; the instruction; MOVEQ #0,D6; MOVEQ #0,D7; ADDQ.L #1,D3; DBF D5,back. The two MOVEQs keep the store off the
// words that the interpreter has fetched already. Not at CODE, since a changed field must not cross a page.
static void store_loop(uint16_t op, uint16_t ext, int32_t a0, uint32_t d0)
{
	const uint32_t pc = CODE + 0x100;
	for (uint32_t budget = 0; budget < 7; budget++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		PUT(pc, 0x7401, op, ext, 0x7C00, 0x7E00, 0x5283, 0x51CD, 0xFFF2);
		END(pc + 16);
		start(pc);
		wr32(R_D(0), d0);
		wr32(R_D(5), 3);
		wr32(R_A(0), pc + a0);
		const uint64_t count = compiled_instructions();
		run_all(budget);
		// more than the block's first pass up to the store
		check(budget || compiled_instructions() >= count + 8, "the storing block ran compiled");
	}
}

// A field that ends right before the block changes nothing of it: the block goes on, and no second one is made
static void directed_before_block(void)
{
	const uint32_t pc = CODE + 0x100;
	fresh("eager", 32);
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(pc, OP(CHG) | 0x10, extension(0, 0, 0, 0, 0), 0x5283);   // BFCHG (A0){0:32}; ADDQ.L #1,D3
	END(pc + 6);
	start(pc);
	wr32(R_A(0), pc - 4);
	uint64_t blocks = 0, instructions = 0;
	run_all(0);
	m68k_jit_stats(jit, &blocks, &instructions);
	check(blocks == 1, "a field right before the block left it compiled");
}

static void changed_code(void)
{
	// the fifth byte alone hits the block: BFINS D0,(A0){7:32} makes MOVEQ #1,D2 a MOVEQ #1,D3
	store_loop(OP(INS) | 0x10, extension(0, 0, 7, 0, 0), -4, 0x3B);
	// the long only in the 4 source bytes behind the last instruction: offset 7 makes it a field of five bytes there
	store_loop(OP(CHG) | 0x10, extension(0, 0, 7, 0, 0), 16, 0);
	// the long reaches only the block's first byte: BFINS D0,(A0){0:32} puts back the three bytes before the block and
	// makes MOVEQ #1,D2 a MOVEQ #1,D3
	const uint8_t* const before = pristine + (CODE + 0x100 - 3 - base);
	store_loop(OP(INS) | 0x10, extension(0, 0, 0, 0, 0), -3,
		(uint32_t) before[0] << 24 | (uint32_t) before[1] << 16 | (uint32_t) before[2] << 8 | 0x76);
	// the long does: these change the MOVEQ's value, from the block's first byte or from before it
	store_loop(OP(CHG) | 0x10, extension(0, 0, 14, 0, 2), 0, 0);
	store_loop(OP(SET) | 0x10, extension(0, 0, 30, 0, 2), -2, 0);
	store_loop(OP(CLR) | 0x10, extension(0, 0, 15, 0, 1), 0, 0);
	// and a later instruction: ADDQ.L #1,D3 becomes ADDQ.L #8,D3
	store_loop(OP(CHG) | 0x10, extension(0, 0, 14, 0, 1), 9, 0);
	// BFINS D0,(A0){0:16} makes MOVEQ #1,D2 a MOVEA.L D0,A2, which leaves the flags of the BFINS to be seen; the two
	// MOVEA.L D0,A3 before it set none either
	static const uint16_t words[] = { OP(INS) | 0x10, 16, 0x2640, 0x2640, 0x7401 };
	store_into_code(CODE + 0x100, words, 5, CODE + 0x108, 0x2440);
}

// BFINS D1,(A0){7:D5} and (d8,A0,A1.W){7:D5}: the largest code of the family
static void large(void)
{
	static const uint16_t plain[] = { OP(INS) | 0x10, 0x11E5 }, indexed[] = { OP(INS) | 0x30, 0x11E5, 0x9000 };
	large_blocks(plain, 2, 0);
	large_blocks(indexed, 3, 0);
}

static void bitfield_directed(void)
{
	registers();
	memory();
	accesses();
	changed_code();
	directed_before_block();
	large();
}

const struct family bitfield_family = { "bitfield", KINDS, bitfield_sweep, bitfield_random, NULL, bitfield_directed };
