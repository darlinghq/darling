// Copyright (C) 2026 Darling contributors
//
// BTST, BCHG, BCLR, BSET, Scc, TAS, EXT, EXTB, SWAP and EXG

#include "m68k_jit_diff.h"

// data alterable, and what BTST reads besides: pc-relative and, with a register bit number, immediate
#define DATA_ALTERABLE 0x1FDu
#define BTST_STATIC 0x7FDu
#define BTST_DYNAMIC 0xFFDu

static int in(unsigned set, int mode, int reg)
{
	const int m = mode < 7 ? mode : 7 + reg;
	return m < 12 && (set >> m & 1);
}

static int bits_sweep(uint16_t op)
{
	const int mode = op >> 3 & 7, reg = op & 7, type = op >> 6 & 3;
	const int exg = op & 0xF1F8;
	if ((op & 0xFFF8) == 0x4880 || (op & 0xFFF8) == 0x48C0 || (op & 0xFFF8) == 0x49C0 || (op & 0xFFF8) == 0x4840
		|| exg == 0xC140 || exg == 0xC148 || exg == 0xC188)
	{
		wr16(CODE + 2, ILLEGAL);
		return 1;
	}
	// the bit number's word, then the operand's
	struct operand o[2] = { { 7, 4 }, { mode, reg } };
	int first = 1;
	if ((op & 0xF100) == 0x0100 && in(type ? DATA_ALTERABLE : BTST_DYNAMIC, mode, reg))
		;
	else if ((op & 0xFF00) == 0x0800 && in(type ? DATA_ALTERABLE : BTST_STATIC, mode, reg))
		first = 0;
	else if (!(((op & 0xF0C0) == 0x50C0 || (op & 0xFFC0) == 0x4AC0) && in(DATA_ALTERABLE, mode, reg)))
		return -1;
	wr16(R_SR, 0x2000 | (rnd() & 0x1F));
	return sweep_operands(o + first, 2 - first, 1);
}

enum { BIT_DYNAMIC, BIT_STATIC, SCC, TAS, EXT, SWAP, EXG, KINDS };

static int bits_random(uint16_t* words)
{
	static const uint16_t extends[] = { 0x4880, 0x48C0, 0x49C0 };
	static const uint16_t exchanges[] = { 0xC140, 0xC148, 0xC188 };
	const uint16_t reg = rnd() & 7, other = rnd() & 7, type = rnd() & 3;
	const int kind = rnd() % KINDS;
	struct operand o;
	switch (kind)
	{
		case BIT_DYNAMIC:
			o = random_operand(type ? DATA_ALTERABLE : BTST_DYNAMIC);
			words[0] = (uint16_t) (0x0100 | reg << 9 | type << 6 | o.mode << 3 | o.reg);
			return 1 + ea_words(o, 1, 0, words + 1);
		case BIT_STATIC:
			o = random_operand(type ? DATA_ALTERABLE : BTST_STATIC);
			words[0] = (uint16_t) (0x0800 | type << 6 | o.mode << 3 | o.reg);
			words[1] = word();
			return 2 + ea_words(o, 1, 0, words + 2);
		case SCC:
		case TAS:
			o = random_operand(DATA_ALTERABLE);
			words[0] = (uint16_t) ((kind == TAS ? 0x4AC0 : 0x50C0 | (rnd() & 15) << 8) | o.mode << 3 | o.reg);
			return 1 + ea_words(o, 1, 0, words + 1);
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

// One instruction between ADDQ.L #1,D2 and `behind`, with D0, D1 and the CCR as given
static void case_before(const uint16_t* words, size_t n, uint16_t behind, uint32_t d0, uint32_t d1, uint16_t ccr)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x5282);                 // ADDQ.L #1,D2
	put(CODE + 2, words, n);
	PUT(CODE + 2 + 2 * (uint32_t) n, behind);
	END(CODE + 4 + 2 * (uint32_t) n);
	start(CODE);
	wr16(R_SR, 0x2000 | ccr);
	wr32(R_D(0), d0);
	wr32(R_D(1), d1);
	const uint64_t count = compiled_instructions();
	compare(0);
	check(compiled_instructions() == count + 3, "a register operation ran in compiled code");
}

static void registers_case(const uint16_t* words, size_t n, uint32_t d0, uint32_t d1, uint16_t ccr)
{
	case_before(words, n, 0x5283, d0, d1, ccr);   // ADDQ.L #1,D3
}

// ADD.L D2,D3 sets the flags and the end of the program shows them: an operation that claims to write one that it
// leaves alone loses it
static void kept_flags_directed(void)
{
	// BTST, BCHG, BCLR, BSET D1,D0; BTST #1,D0; TAS D0; ST D0; EXT.W, EXT.L, EXTB.L, SWAP D0; EXG D0,D1
	static const uint16_t ops[][2] = { { 0x0300 }, { 0x0340 }, { 0x0380 }, { 0x03C0 }, { 0x0800, 1 }, { 0x4AC0 },
		{ 0x50C0 }, { 0x4880 }, { 0x48C0 }, { 0x49C0 }, { 0x4840 }, { 0xC141 } };
	static const uint32_t values[] = { 0, 1, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFFu };
	for (size_t k = 0; k < sizeof(ops) / sizeof(ops[0]); k++)
		for (int a = 0; a < 5; a++)
			for (int b = 0; b < 5; b++)
			{
				const size_t n = ops[k][1] ? 2 : 1;
				memcpy(at(base), pristine, GUEST_SIZE);
				PUT(CODE, 0xD682);
				put(CODE + 2, ops[k], n);
				END(CODE + 2 + 2 * (uint32_t) n);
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
	// BTST #0,D0; TAS D0; EXT.W D0; SWAP D0: each followed by SEQ D1, SMI D3 and then CMP.L D4,D5
	static const uint16_t writers[] = { 0x0800, 0x4AC0, 0x4880, 0x48C0, 0x49C0, 0x4840 };
	static const uint32_t values[] = { 0, 1, 0x7F, 0x80, 0xFF, 0x100, 0x7FFF, 0x8000, 0xFF7F, 0x10000, 0x7FFFFFFF,
		0x80000000u, 0xFFFF0000u, 0xFFFFFF80u, 0xFFFFFFFFu, 0x00800080u };
	for (size_t w = 0; w < sizeof(writers) / sizeof(writers[0]); w++)
		for (size_t v = 0; v < sizeof(values) / sizeof(values[0]); v++)
		{
			const uint16_t alone[] = { writers[w], 0 };
			registers_case(alone, w ? 1 : 2, values[v], 0, (uint16_t) (rnd() & 0x1F));
			memcpy(at(base), pristine, GUEST_SIZE);
			uint32_t pc = CODE;
			put(pc, alone, w ? 1 : 2);
			pc += w ? 2 : 4;
			PUT(pc, 0x57C1, 0x5BC3, 0xBA84);
			END(pc + 6);
			start(CODE);
			wr32(R_D(0), values[v]);
			compare(0);
		}
}

// Bit numbers at and past the width of the operand
static void numbers_directed(void)
{
	static const uint32_t numbers[] = { 0, 1, 7, 8, 9, 15, 16, 31, 32, 33, 39, 63, 64, 0x100, 0x80000000u, 0xFFFFFFFFu };
	for (size_t n = 0; n < sizeof(numbers) / sizeof(numbers[0]); n++)
		for (int type = 0; type < 4; type++)
			for (int set = 0; set < 2; set++)
			{
				const uint32_t value = set ? 0xFFFFFFFFu : 0;
				// Bxxx D1,D0; Bxxx D0,D0; Bxxx #n,D0
				const uint16_t dynamic = (uint16_t) (0x0300 | type << 6);
				registers_case(&dynamic, 1, value, numbers[n], (uint16_t) (rnd() & 0x1F));
				const uint16_t same = (uint16_t) (0x0100 | type << 6);
				registers_case(&same, 1, numbers[n], 0, (uint16_t) (rnd() & 0x1F));
				const uint16_t fixed[] = { (uint16_t) (0x0800 | type << 6), (uint16_t) numbers[n] };
				registers_case(fixed, 2, value, 0, (uint16_t) (rnd() & 0x1F));
				// the same on the byte at (A0), where only 3 bits of the number count
				const uint16_t memory = (uint16_t) (0x0310 | type << 6);
				memcpy(at(base), pristine, GUEST_SIZE);
				PUT(CODE, memory);
				END(CODE + 2);
				start(CODE);
				wr32(R_A(0), DATA);
				wr32(R_D(1), numbers[n]);
				at(DATA)[0] = (uint8_t) value;
				compare(0);
				const uint16_t memory_fixed[] = { (uint16_t) (0x0810 | type << 6), (uint16_t) numbers[n] };
				one_access(memory_fixed, 2, DATA + 5, DATA);
			}
}

// Every memory form on the byte that (A0), (A0)+ or -(A0) reaches at `a`
static void memory_access(uint32_t a)
{
	static const uint16_t ops[] = { 0x0100, 0x0140, 0x0180, 0x01C0, 0x0800, 0x0840, 0x0880, 0x08C0, 0x4AC0, 0x50C0,
		0x51C0, 0x57C0 };
	for (size_t k = 0; k < sizeof(ops) / sizeof(ops[0]); k++)
		for (int mode = 2; mode <= 4; mode++)
		{
			const uint16_t words[] = { (uint16_t) (ops[k] | mode << 3), (uint16_t) rnd() };
			one_access(words, (ops[k] & 0xFF00) == 0x0800 ? 2 : 1, mode == 4 ? a + 1 : a, DATA);
		}
}

static void memory_directed(void)
{
	// a page with nothing mapped on either side
	const uint32_t lone = base + 0x90000u;
	if (!map_at(lone, page))
		return;
	extra = lone;
	for (int d = -1; d <= 0; d++)
	{
		memory_access(lone + d);
		memory_access(lone + page + d);
		memory_access(0x3000 + d);       // low memory, which compiled code reaches through the engine
		memory_access(0x10000 + d);
		memory_access(DATA + 0x1000 + d);
	}
	// a read that succeeds and a write that faults
	extra = 0;
	if (mprotect(at(lone), page, PROT_READ))
		check(0, "cannot write-protect a page");
	memory_access(lone + 8);
	munmap(at(lone), page);

	// the stack pointer steps by 2 although the operand is a byte: each form on (A7)+ and -(A7)
	for (int mode = 3; mode <= 4; mode++)
	{
		const uint16_t forms[] = { 0x0107, 0x0147, 0x4AC7, 0x50C7 };
		for (size_t k = 0; k < 4; k++)
		{
			const uint16_t op = (uint16_t) (forms[k] | mode << 3);
			one_access(&op, 1, DATA, DATA);
		}
	}

	// BTST D1,(d16,PC), BTST D1,(d8,PC,D0.W), BTST D1,#imm and BTST #n,(d16,PC)
	static const uint16_t forms[][3] = { { 0x033A, 0x0006, 0 }, { 0x033B, 0x0006, 0 }, { 0x033C, 0x00A5, 0 },
		{ 0x083A, 0x0003, 0x0006 } };
	for (size_t k = 0; k < 4; k++)
		for (uint32_t number = 0; number < 10; number++)
			// EXG behind, which writes no flags, so that the Z of BTST is what stays
			case_before(forms[k], k == 3 ? 3 : 2, 0xC543 /* EXG D2,D3 */, 2, number, (uint16_t) (rnd() & 0x1F));
}

// Each store into the block that it runs in, through (A0), (A0)+ and -(A0)
static void changed_code_directed(void)
{
	// BSET D0; BCHG D0; BCLR D0; TAS; ST
	static const uint16_t stores[] = { 0x01C0, 0x0140, 0x0180, 0x4AC0, 0x50C0 };
	// BSET D0 and TAS, which leave the byte 0x89 as it is
	static const uint16_t same[] = { 0x01C0, 0x4AC0 };
	for (int mode = 2; mode <= 4; mode++)
	{
		const uint32_t above = mode == 4;
		// the low byte of MOVEQ #1,D2 becomes another number
		for (size_t k = 0; k < sizeof(stores) / sizeof(stores[0]); k++)
		{
			const uint16_t words[] = { (uint16_t) (stores[k] | mode << 3), 0x5283, 0x5284, 0x7401, 0x5285 };
			store_into_code(CODE, words, 5, CODE + 7 + above, k == 2 ? 0 : 1);
		}
		// the low byte of ADDQ.L #1,A1: no instruction writes the flags after the store
		for (size_t k = 0; k < sizeof(same) / sizeof(same[0]); k++)
		{
			const uint16_t words[] = { (uint16_t) (same[k] | mode << 3), 0x5289, 0x5289 };
			store_into_code(CODE, words, 3, CODE + 3 + above, 0);
		}
	}
	// BSET #1,(A0)
	static const uint16_t fixed[] = { 0x08D0, 0x0001, 0x5283, 0x5284, 0x7401, 0x5285 };
	store_into_code(CODE, fixed, 6, CODE + 9, 0);
}

static void bits_directed(void)
{
	kept_flags_directed();
	flags_directed();
	numbers_directed();
	memory_directed();
	changed_code_directed();
	// the largest code: BCLR Dn,(d8,A0,A1.W*2)
	static const uint16_t largest[] = { 0x01B0, 0x927F };
	large_blocks(largest, 2, 0x0E00);
}

const struct family bits_family = { "bits", KINDS, bits_sweep, bits_random, NULL, bits_directed };
