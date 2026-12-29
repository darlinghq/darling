// Copyright (C) 2026 Darling contributors
//
// MOVE <ea>,SR

#include "m68k_jit_diff.h"

#define TO_SR 0x46C0
#define BAD (base + 0xA0000u)

static int sr_sweep(uint16_t op)
{
	const struct operand o = { (op >> 3) & 7, op & 7 };
	if ((op & 0xFFC0) != TO_SR || o.mode == 1 || (o.mode == 7 && o.reg > 4))
		return -1;
	// now and then user mode, where the interpreter raises the privilege violation
	const int super = rnd() % 8 != 0;
	wr16(R_SR, (super ? 0x2000 : 0) | (rnd() & 0x171F));
	const int compiled = sweep_operands(&o, 1, 2);
	if (o.mode == 0)
		wr32(R_D(o.reg), rnd());
	return super && compiled;
}

// Mostly supervisor mode without trace, so that the program goes on in compiled code
static int sr_random(uint16_t* words)
{
	const struct operand o = rnd() % 2 ? (struct operand) { 7, 4 } : random_operand(0xFFD);
	words[0] = (uint16_t) (TO_SR | o.mode << 3 | o.reg);
	const int n = ea_words(o, 2, 0, words + 1);
	if (o.mode == 7 && o.reg == 4)
		words[1] = (uint16_t) (rnd() % 8 ? 0x2000 | (rnd() & 0x171F) : rnd());
	return 1 + n;
}

// How a case reaches its source: the opcode's mode and register, the extension words, the address register that it goes
// through and where that has to point, and where the source word then is
struct source
{
	uint16_t ea;
	int n;
	uint16_t ext[2];
	int reg;
	uint32_t pointer;
	uint32_t address;
};

#define NSOURCES 13

// filled at run time, as the addresses depend on the window
static void sources(struct source* s)
{
	const uint32_t v = DATA + 0x100, stack = STACK - 0x100;
	const struct source all[NSOURCES] = {
		{ 0x03, 0, { 0 }, -1, 0, 0 },                              // D3
		{ 0x10, 0, { 0 }, 0, v, v },                               // (A0)
		{ 0x18, 0, { 0 }, 0, v, v },                               // (A0)+
		{ 0x20, 0, { 0 }, 0, v + 2, v },                           // -(A0)
		{ 0x28, 1, { 0x0010 }, 0, v - 16, v },                     // (16,A0)
		{ 0x30, 1, { 0x4004 }, 0, v - 4, v },                      // (4,A0,D4.W)
		{ 0x38, 1, { 0x1000 }, -1, 0, LOWMEM + 0x1000 },           // abs.w
		{ 0x39, 2, { HI(v), LO(v) }, -1, 0, v },                   // abs.l
		{ 0x3A, 1, { 0x100 - 4 }, -1, 0, CODE + 0x100 },           // (d16,PC)
		{ 0x3B, 1, { 0x403C }, -1, 0, CODE + 0x40 },               // (d8,PC,D4.W)
		{ 0x3C, 1, { 0 }, -1, 0, 0 },                              // #
		{ 0x1F, 0, { 0 }, 7, stack, stack },                       // (A7)+
		{ 0x27, 0, { 0 }, 7, stack + 2, stack },                   // -(A7)
	};
	memcpy(s, all, sizeof(all));
}

// Lays out ADDQ.L #1,D2; MOVE <source>,SR; MOVEA.L A7,A2; SEQ D5; MOVEA.L A2,A3; PEA (A2); end, where the SR to be is
// `value` and the one before it `sr`. None of what follows the MOVE writes a flag.
static void lay(const struct source* s, uint16_t sr, uint16_t value)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x5282, (uint16_t) (TO_SR | s->ea));
	put(CODE + 4, s->ext, s->n);
	const uint32_t next = CODE + 4 + 2 * s->n;
	PUT(next, 0x244F, 0x57C5, 0x264A, 0x4852);
	END(next + 8);
	start(CODE);
	wr16(R_SR, sr);
	wr32(R_D(2), 0xFFFFFFFFu);
	wr32(R_D(3), value);
	wr32(R_D(4), 0);
	if (s->ea == 0x3C)
		wr16(CODE + 4, value);
	if (s->address)
		wr16(s->address, value);
	if (s->reg >= 0)
		wr32(R_A(s->reg), s->pointer);
}

// Every source, every kind of change of SR, from each of the three stacks, with budgets that end inside the program
static void sr_changes(void)
{
	static const uint16_t before[] = { 0x2015, 0x3008, 0x001F };
	static const uint16_t values[] = { 0x2000, 0x271F, 0x0000, 0x001F, 0x1000, 0x3000, 0x3704, 0x4000, 0x6004, 0x8000,
		0xA01F, 0xFFFF, 0x08E0 };
	struct source s[NSOURCES];
	sources(s);
	for (size_t m = 0; m < NSOURCES; m++)
		for (size_t v = 0; v < sizeof(values) / sizeof(values[0]); v++)
			for (size_t b = 0; b < 3; b++)
				for (uint32_t budget = 0; budget < 4; budget++)
				{
					lay(&s[m], before[b], values[v]);
					const uint64_t count = compiled_instructions();
					run_all(budget);
					// in user mode the block ends before the instruction, with a T bit after it
					if (!budget)
						check(compiled_instructions() == count + (!(before[b] & 0x2000) ? 1 : values[v] & 0xC000 ? 2 : 6),
							"MOVE to SR in compiled code");
				}
}

// A source that cannot be read: the address register and the SR stay, and user mode does not get as far
static void sr_faults(void)
{
	static const uint16_t before[] = { 0x2015, 0x3008, 0x001F };
	static const struct { uint16_t ea, ext[2]; int n, reg; } cases[] = {
		{ 0x10, { 0 }, 0, 0 }, { 0x18, { 0 }, 0, 0 }, { 0x20, { 0 }, 0, 0 }, { 0x28, { 0x0010 }, 1, 0 },
		{ 0x39, { 0, 0 }, 2, -1 }, { 0x1F, { 0 }, 0, 7 }, { 0x27, { 0 }, 0, 7 },
	};
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
		for (size_t b = 0; b < 3; b++)
		{
			struct source s = { cases[i].ea, cases[i].n, { cases[i].ext[0], cases[i].ext[1] }, cases[i].reg, BAD, 0 };
			if (s.ea == 0x39)
				s.ext[0] = HI(BAD), s.ext[1] = LO(BAD);
			lay(&s, before[b], 0);
			const uint64_t count = compiled_instructions();
			compare(0);
			check(compiled_instructions() == count + 1, "the instruction before MOVE to SR in compiled code");
			check(M68K_EVENT_KIND(event) == (before[b] & 0x2000 ? M68K_EVENT_FAULT : M68K_EVENT_RETURN), "the source faulted");
		}
}

// The flags from before the instruction are what a privilege violation stacks, whatever is written after it; and a
// second MOVE to SR in a block that the first took out of supervisor mode
static void sr_user(void)
{
	static const uint16_t after[][2] = { { 0x46C3, 0x5284 }, { 0x46FC, 0x2000 } };
	for (int first = 0; first < 2; first++)
		for (size_t a = 0; a < 2; a++)
			for (uint32_t budget = 0; budget < 4; budget++)
			{
				memcpy(at(base), pristine, GUEST_SIZE);
				// ADDQ.L #1,D2; (MOVE #0,SR); MOVE D3,SR; ADDQ.L #1,D4 or MOVE #0x2000,SR
				PUT(CODE, 0x5282, 0x46FC, 0, after[a][0], after[a][1]);
				if (first)
					PUT(CODE + 2, NOP, NOP);
				END(CODE + 10);
				start(CODE);
				wr16(R_SR, first ? 0x0000 : 0x2000);
				wr32(R_D(2), 0xFFFFFFFFu);
				run_all(budget);
			}
}

// MOVE (d8,A0,A1.W),SR, the largest code, from a word that leaves supervisor mode on and trace off
static void sr_large(void)
{
	const uint32_t a = DATA + 0x900;  // A0 and A1 in large_blocks
	const uint32_t middle = a + (uint32_t) (int16_t) a;
	for (int d = -128; d < 128; d += 2)
	{
		const uint8_t* const p = pristine + (middle + (uint32_t) d - base);
		if ((p[0] & 0xE0) == 0x20)
		{
			const uint16_t words[] = { TO_SR | 0x30, (uint16_t) (0x9000 | (d & 0xFF)) };
			large_blocks(words, 2, 0);
			return;
		}
	}
	check(0, "no source word for the large blocks");
}

static void sr_directed(void)
{
	sr_large();
	sr_changes();
	sr_faults();
	sr_user();
}

const struct family sr_family = { "sr", 3, sr_sweep, sr_random, NULL, sr_directed };
