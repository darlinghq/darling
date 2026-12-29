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

// Every byte as the source, with `dst` in the destination, X and Z each set and clear: a loop of 256 passes that records
// the result, C, Z, N, V and X of one instruction
static void all_bytes(void)
{
	// ABCD, SBCD, ADDX.B and SUBX.B D0,D2; NBCD D2 and NEGX.B D2, whose operand is the source
	static const uint16_t ops[] = { 0xC500, 0x8500, 0xD500, 0x9500, 0x4802, 0x4002 };
	for (size_t k = 0; k < sizeof(ops) / sizeof(ops[0]); k++)
		for (uint32_t dst = 0; dst < (k < 4 ? 256u : 1u); dst++)
			for (int flags = 0; flags < 4; flags++)
			{
				memcpy(at(base), pristine, GUEST_SIZE);
				const uint16_t code[] = {
					0x2604, 0x5283,                          // MOVE.L D4,D3; ADDQ.L #1,D3: X
					(uint16_t) (0x7600 | (flags >> 1)),      // MOVEQ: Z
					(uint16_t) (k < 4 ? 0x2401 : 0x2400),    // MOVE.L D1 or D0,D2
					ops[k],
					0x55C3, 0x57C5, 0x5BC6, 0x59C7,          // SCS D3; SEQ D5; SMI D6; SVS D7
					0x12C2, 0x12C3, 0x12C5, 0x12C6, 0x12C7,  // MOVE.B D2, D3, D5, D6, D7,(A1)+
					0x7600, 0xD703, 0x12C3,                  // MOVEQ #0,D3; ADDX.B D3,D3; MOVE.B D3,(A1)+
					0x5280, 0x6600, (uint16_t) -38,          // ADDQ.L #1,D0; BNE.W
				};
				put(CODE, code, sizeof(code) / 2);
				END(CODE + sizeof(code));
				start(CODE);
				wr32(R_D(0), 0xFFFFFF00u);
				wr32(R_D(1), dst);
				wr32(R_D(4), flags & 1 ? 0xFFFFFFFFu : 0);
				wr32(R_A(1), DATA);
				const uint64_t count = compiled_instructions();
				compare(0);
				check(compiled_instructions() == count + 256 * 19, "all bytes in compiled code");
			}
}

// Words and longs at the limits of the flags, and PACK and UNPK with adjustments at theirs
static void wide_values(void)
{
	static const uint32_t edges[] = { 0, 1, 0x7F, 0x80, 0xFF, 0x100, 0x0F0F, 0x7FFF, 0x8000, 0xFFFF, 0x10000,
		0x7FFFFFFF, 0x80000000u, 0xFFFFFFFFu };
	// Dn forms of D0,D1: ADDX, SUBX .W and .L, NEGX .W and .L D0, PACK, UNPK, and ABCD, SBCD, NBCD, which clear a set V
	static const uint16_t ops[] = { 0xD340, 0xD380, 0x9340, 0x9380, 0x4040, 0x4080, 0x8340, 0x8380, 0xC300, 0x8300,
		0x4800 };
	static const uint16_t adjustments[] = { 0, 1, 0x3030, 0x8000, 0xFFF0, 0xFFFF };
	const size_t n = sizeof(edges) / sizeof(edges[0]);
	for (size_t k = 0; k < sizeof(ops) / sizeof(ops[0]); k++)
		for (size_t a = 0; a < n; a++)
			for (size_t b = 0; b < n; b++)
				for (int flags = 0; flags < 4; flags++)
				{
					memcpy(at(base), pristine, GUEST_SIZE);
					const int words = is_pack(ops[k]) ? 2 : 1;
					PUT(CODE, ops[k], adjustments[(a + b + flags) % 6]);
					END(CODE + 2 * words);
					start(CODE);
					wr16(R_SR, 0x200A | (flags & 1) << 4 | (flags >> 1) << 2);
					wr32(R_D(0), edges[a]);
					wr32(R_D(1), edges[b]);
					const uint64_t count = compiled_instructions();
					compare(0);
					check(compiled_instructions() == count + 1, "a wide operation in compiled code");
				}
}

// X and Z that the instructions before set must reach it, and its X the end, past a C that is not needed
static void flags_read(void)
{
	static const uint16_t ops[] = { 0xD300, 0x9300, 0xC300, 0x8300, 0x4001, 0x4801 };
	for (size_t k = 0; k < sizeof(ops) / sizeof(ops[0]); k++)
		for (uint32_t c = 0; c < 64; c++)
		{
			memcpy(at(base), pristine, GUEST_SIZE);
			// ADDQ.L #1,D7; MOVEQ #0 or #1,D2; the instruction; SEQ D6; MOVEQ #0,D5
			PUT(CODE, 0x5287, (uint16_t) (0x7400 | (c & 1)), ops[k], 0x57C6, 0x7A00);
			END(CODE + 10);
			start(CODE);
			wr16(R_SR, 0x2000 | (rnd() & 0x1F));
			wr32(R_D(0), c >> 1 & 3);
			wr32(R_D(1), c >> 3 & 3);
			wr32(R_D(7), c >> 5 ? 0xFFFFFFFFu : 1);
			compare(0);
		}
}

// Whether an operand of `size` bytes at `a` goes across two 4 KiB pages
static int across(uint32_t a, int size) { return (a & 0xFFF) > 0x1000u - size; }

// The instruction `op` between two others, whose destination operand is `size` bytes at `dst`
static void access_case(uint16_t op, uint32_t a0, uint32_t a1, uint32_t dst, int size)
{
	const uint16_t words[] = { op, 0x3031 /* the adjustment */ };
	const uint64_t compiled = run_access(words, is_pack(op) ? 2 : 1, a0, a1);
	check(compiled == (M68K_EVENT_KIND(event) == M68K_EVENT_FAULT ? 1 : across(dst, size) ? 2 : 3),
		"an operand across two pages, and only that, is left to the interpreter");
}

// -(Ax),-(Ay) with A0 and A1, apart and the same, and NEGX and NBCD through (A0), (A0)+ and -(A0)
static void all_forms(uint32_t a0, uint32_t a1)
{
	// with the bytes of the source and of the destination, and the steps of their registers
	static const struct { uint16_t op; int from, to; } pairs[] = {
		{ 0xD108, 1, 1 }, { 0xD148, 2, 2 }, { 0xD188, 4, 4 }, { 0x9108, 1, 1 }, { 0x9148, 2, 2 }, { 0x9188, 4, 4 },
		{ 0xC108, 1, 1 }, { 0x8108, 1, 1 }, { 0x8148, 2, 1 }, { 0x8188, 1, 2 },
	};
	for (size_t k = 0; k < sizeof(pairs) / sizeof(pairs[0]); k++)
	{
		access_case((uint16_t) (pairs[k].op | 1 << 9), a0, a1, a1 - pairs[k].to, pairs[k].to);
		access_case(pairs[k].op, a0, a1, a0 - pairs[k].from - pairs[k].to, pairs[k].to);
	}
	for (int mode = 2; mode <= 4; mode++)
		for (int sz = 0; sz < 4; sz++)
		{
			const int size = sz == 3 ? 1 : 1 << sz;
			const uint16_t op = (uint16_t) ((sz == 3 ? 0x4800 : 0x4000 | sz << 6) | mode << 3);
			access_case(op, a0, a1, mode == 4 ? a0 - size : a0, size);
		}
}

// A7 as one or both of the address registers: a byte moves it by 2, but by 1 for each byte that PACK reads
static void through_a7(uint32_t a7)
{
	static const uint16_t ops[] = {
		0xDF0F, 0xD308, 0xD10F, 0xD30F, 0xDF48, 0x9F0F, 0xCF0F, 0x8F0F, 0x830F, 0x8F08,   // ADDX SUBX ABCD SBCD
		0x8F4F, 0x834F, 0x8F48, 0x8F8F, 0x838F, 0x8F88,                                   // PACK UNPK
		0x4027, 0x401F, 0x4827, 0x481F, 0x4017, 0x40A7,                                   // NEGX NBCD
	};
	for (size_t k = 0; k < sizeof(ops) / sizeof(ops[0]); k++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		PUT(CODE, 0x5282, ops[k]);
		const uint32_t length = is_pack(ops[k]) ? 6 : 4;
		if (is_pack(ops[k]))
			wr16(CODE + 4, 0x3031);
		wr16(CODE + length, 0x5283);
		END(CODE + length + 2);
		start(CODE);
		wr16(R_SR, 0x2000 | (rnd() & 0x1F));
		wr32(R_A(0), DATA + 0x200);
		wr32(R_A(1), DATA + 0x300);
		wr32(R_A(7), a7);
		compare(0);
	}
}

// Every access, at every alignment around both ends of a page with nothing mapped on either side and across pages
static void access_faults(void)
{
	const uint32_t lone = base + 0xA0000u;
	if (!map_at(lone, page))
		return;
	extra = lone;
	uint32_t places[32];
	size_t n = 0;
	for (int d = -4; d <= 8; d++)
	{
		places[n++] = lone + d;
		places[n++] = lone + page + d;
	}
	places[n++] = DATA + 0x100;
	places[n++] = DATA + 0x1002;
	places[n++] = DATA + 0x4000 - 1;
	places[n++] = 0x3001;          // low memory, which compiled code reaches through the engine
	for (size_t i = 0; i < n; i++)
	{
		for (size_t j = 0; j < n; j++)
			all_forms(places[i], places[j]);
		through_a7(places[i]);
	}
	for (uint32_t a = 0xFFFE; a <= 0x10006; a++)
		all_forms(a, a);
	// reads that succeed and a write that faults
	extra = 0;
	if (mprotect(at(lone), page, PROT_READ))
		check(0, "cannot write-protect a page");
	all_forms(lone + 16, lone + 32);
	munmap(at(lone), page);
}

// A fault of the first, second, third and fourth instruction of a block in turn: each has to say where it is
static void fault_positions(void)
{
	static const uint16_t ops[] = { 0xD188, 0x8148, 0x8188, 0x4090 };   // ADDX.L, PACK, UNPK, NEGX.L
	for (size_t k = 0; k < sizeof(ops) / sizeof(ops[0]); k++)
		for (uint32_t before = 0; before < 4; before++)
		{
			memcpy(at(base), pristine, GUEST_SIZE);
			for (uint32_t i = 0; i < before; i++)
				wr16(CODE + 2 * i, 0x5282);
			const uint32_t pc = CODE + 2 * before;
			PUT(pc, ops[k], 0x3031);
			END(pc + (is_pack(ops[k]) ? 4 : 2));
			start(CODE);
			// nothing is mapped there
			wr32(R_A(0), base + 0xB0000u);
			compare(0);
			check(M68K_EVENT_KIND(event) == M68K_EVENT_FAULT, "the operand faulted");
		}
}

// A store that changes the block: MOVEQ #1,D2 at CODE + 6 is the destination
static void self_modifying(void)
{
	// NEGX.B, .W, .L and NBCD (A0); ADDX.W, SUBX.W, ABCD, SBCD, PACK and UNPK -(A0),-(A0)
	static const struct { uint16_t op; uint32_t a0; } cases[] = {
		{ 0x4010, 7 }, { 0x4050, 6 }, { 0x4090, 6 }, { 0x4810, 7 }, { 0xD148, 10 }, { 0x9148, 10 }, { 0xC108, 9 },
		{ 0x8108, 9 }, { 0x8148, 10 }, { 0x8188, 9 },
	};
	for (size_t k = 0; k < sizeof(cases) / sizeof(cases[0]); k++)
	{
		// SEQ D3 and SMI D4 take the flags that the store has to leave behind
		uint16_t words[6] = { cases[k].op, 0x57C3, 0x5BC4, 0x7401, 0x55C5 };
		size_t length = 5;
		// PACK and UNPK: the adjustment comes between
		if (is_pack(cases[k].op))
		{
			const uint16_t packed[6] = { cases[k].op, 0x0101, 0x57C3, 0x7401, 0x5285, 0x5286 };
			memcpy(words, packed, sizeof(words));
			length = 6;
		}
		store_into_code(CODE, words, length, CODE + cases[k].a0, 0);
	}
}

// A store that begins before the block and reaches into it, in a loop that stays in compiled code if it goes unseen:
// ADDX.L -(A0),-(A0) turns ADDQ.L #1,D2 into another instruction, UNPK -(A2),-(A0) into SUBQ.L #1,D2
static void store_from_below(void)
{
	const uint32_t code = CODE + 0x100;
	for (int unpk = 0; unpk < 2; unpk++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		wr16(code - 2, NOP);
		// ADDQ.L #1,D2; MOVEA.L A1,A0; ADD.L D2,D3 or nothing; the store; DBF D1
		if (unpk)
			PUT(code, 0x5282, 0x2049, 0x818A, 0x0053, 0x51C9, 0xFFF6);
		else
			PUT(code, 0x5282, 0x2049, 0xD682, 0xD188, 0x51C9, 0xFFF6);
		END(code + 12);
		start(code);
		wr32(R_D(1), 1);
		wr32(R_A(1), unpk ? code + 1 : code + 6);
		wr32(R_A(2), DATA + 2);
		wr16(DATA, 0);
		const uint64_t count = compiled_instructions();
		run_all(0);
		check(compiled_instructions() > count, "the loop ran compiled");
	}
}

// Blocks of the family's largest instructions, SUBX.W -(A0),-(A0) with the 24-bit address mask
static void largest(void)
{
	static const uint16_t op = 0x9148;
	fresh("eager", 24);
	large_blocks(&op, 1, 0);
	memcpy(at(base), pristine, GUEST_SIZE);
	for (uint32_t k = 0; k < 64; k++)
		wr16(CODE + 2 * k, op);
	END(CODE + 128);
	start(CODE);
	wr32(R_A(0), DATA + 0x900);
	const uint64_t count = compiled_instructions();
	compare(32);
	check(compiled_instructions() == count + 32, "32 of them make a block");
	fresh("eager", 32);
}

static void extended_directed(void)
{
	all_bytes();
	wide_values();
	flags_read();
	access_faults();
	fault_positions();
	self_modifying();
	store_from_below();
	largest();
}

const struct family extended_family = { "extended", KINDS, extended_sweep, extended_random, NULL, extended_directed };
