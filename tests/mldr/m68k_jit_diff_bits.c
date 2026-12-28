// Copyright (C) 2026 Darling contributors
//
// Scc Dn, EXT, EXTB, SWAP and EXG

#include "m68k_jit_diff.h"

static int bits_sweep(uint16_t op)
{
	const int exg = op & 0xF1F8;
	if ((op & 0xF0F8) != 0x50C0 && (op & 0xFFF8) != 0x4880 && (op & 0xFFF8) != 0x48C0 && (op & 0xFFF8) != 0x49C0
		&& (op & 0xFFF8) != 0x4840 && exg != 0xC140 && exg != 0xC148 && exg != 0xC188)
		return -1;
	wr16(CODE + 2, ILLEGAL);
	return 1;
}

enum { SCC, EXT, SWAP, EXG, KINDS };

static int bits_random(uint16_t* words)
{
	static const uint16_t extends[] = { 0x4880, 0x48C0, 0x49C0 };
	static const uint16_t exchanges[] = { 0xC140, 0xC148, 0xC188 };
	const uint16_t reg = rnd() & 7, other = rnd() & 7;
	switch (rnd() % KINDS)
	{
		case SCC:
			words[0] = (uint16_t) (0x50C0 | (rnd() & 15) << 8 | reg);
			return 1;
		case EXT:
			words[0] = (uint16_t) (extends[rnd() % 3] | reg);
			return 1;
		case SWAP:
			words[0] = (uint16_t) (0x4840 | reg);
			return 1;
		default:
			words[0] = (uint16_t) (exchanges[rnd() % 3] | reg << 9 | other);
			return 1;
	}
}

// One instruction between two others, with D0, D1 and the CCR as given
static void registers_case(const uint16_t* words, size_t n, uint32_t d0, uint32_t d1, uint16_t ccr)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x5282);                 // ADDQ.L #1,D2
	put(CODE + 2, words, n);
	PUT(CODE + 2 + 2 * (uint32_t) n, 0x5283);   // ADDQ.L #1,D3
	END(CODE + 4 + 2 * (uint32_t) n);
	start(CODE);
	wr16(R_SR, 0x2000 | ccr);
	wr32(R_D(0), d0);
	wr32(R_D(1), d1);
	const uint64_t count = compiled_instructions();
	compare(0);
	check(compiled_instructions() == count + 3, "a register operation ran in compiled code");
}

// ADD.L D2,D3 sets the flags and the end of the program shows them: an operation that claims to write one that it
// leaves alone loses it
static void kept_flags_directed(void)
{
	// ST D0; EXT.W, EXT.L, EXTB.L, SWAP D0; EXG D0,D1
	static const uint16_t ops[] = { 0x50C0, 0x4880, 0x48C0, 0x49C0, 0x4840, 0xC141 };
	static const uint32_t values[] = { 0, 1, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFFu };
	for (size_t k = 0; k < sizeof(ops) / sizeof(ops[0]); k++)
		for (int a = 0; a < 5; a++)
			for (int b = 0; b < 5; b++)
			{
				memcpy(at(base), pristine, GUEST_SIZE);
				PUT(CODE, 0xD682);
				wr16(CODE + 2, ops[k]);
				END(CODE + 4);
				start(CODE);
				wr32(R_D(2), values[a]);
				wr32(R_D(3), values[b]);
				const uint64_t count = compiled_instructions();
				compare(0);
				check(compiled_instructions() == count + 2, "a register operation ran in compiled code");
			}
}

// The flags that Scc reads and those that the others write, read by the instruction after it and written again
static void flags_directed(void)
{
	for (int cc = 0; cc < 16; cc++)
		for (int k = 0; k < 32; k++)
		{
			const uint16_t scc = (uint16_t) (0x50C1 | cc << 8);
			registers_case(&scc, 1, rnd(), rnd(), (uint16_t) k);
			memcpy(at(base), pristine, GUEST_SIZE);
			// ADD.L D2,D3; Scc D1; CMP.L D4,D5
			PUT(CODE, 0xD682, scc, 0xBA84);
			END(CODE + 6);
			start(CODE);
			const uint64_t count = compiled_instructions();
			compare(0);
			check(compiled_instructions() == count + 3, "Scc ran in compiled code");
		}
	// EXT.W D0, EXT.L D0, EXTB.L D0 and SWAP D0: each followed by SEQ D1, SMI D3 and then CMP.L D4,D5
	static const uint16_t writers[] = { 0x4880, 0x48C0, 0x49C0, 0x4840 };
	static const uint32_t values[] = { 0, 1, 0x7F, 0x80, 0xFF, 0x100, 0x7FFF, 0x8000, 0xFF7F, 0x10000, 0x7FFFFFFF,
		0x80000000u, 0xFFFF0000u, 0xFFFFFF80u, 0xFFFFFFFFu, 0x00800080u };
	for (size_t w = 0; w < sizeof(writers) / sizeof(writers[0]); w++)
		for (size_t v = 0; v < sizeof(values) / sizeof(values[0]); v++)
		{
			registers_case(&writers[w], 1, values[v], 0, (uint16_t) (rnd() & 0x1F));
			memcpy(at(base), pristine, GUEST_SIZE);
			PUT(CODE, writers[w], 0x57C1, 0x5BC3, 0xBA84);
			END(CODE + 8);
			start(CODE);
			wr32(R_D(0), values[v]);
			compare(0);
		}
}

static void bits_directed(void)
{
	kept_flags_directed();
	flags_directed();
}

const struct family bits_family = { "bits", KINDS, bits_sweep, bits_random, NULL, bits_directed };
