// Copyright (C) 2026 Darling contributors
//
// ADD, SUB, CMP, ADDA, SUBA, CMPA, ADDI, SUBI, CMPI, ADDQ, SUBQ, NEG and CMPM

#include "m68k_jit_diff.h"

#define M_DN 0x001
#define M_AN 0x002
#define M_DATA_ALTERABLE 0x1FD
#define M_MEMORY_ALTERABLE 0x1FC
#define M_PCREL 0x600
#define M_ALL 0xFFF

static int allowed(struct operand o, int modes)
{
	const int m = o.mode < 7 ? o.mode : 7 + o.reg;
	return m < 12 && (modes >> m & 1);
}

// The effective addresses of one of the set's instructions, in the order of their extension words, and the size of its
// data; returns their number, 0 for others
static int arith_form(uint16_t w, struct operand o[2], int* size)
{
	const int line = w >> 12, mode = w >> 3 & 7, reg = w & 7, opmode = w >> 6 & 7, sz = w >> 6 & 3;
	const struct operand ea = { mode, reg };
	o[0] = ea;
	*size = 1 << sz;
	if (line == 0x9 || line == 0xB || line == 0xD)
	{
		if (sz == 3)                                     // ADDA, SUBA, CMPA
		{
			*size = opmode == 3 ? 2 : 4;
			return allowed(ea, M_ALL);
		}
		if (opmode < 3)
			return allowed(ea, sz ? M_ALL : M_ALL & ~M_AN);
		if (line != 0xB)
			return allowed(ea, M_MEMORY_ALTERABLE);
		if (mode != 1)                                   // EOR
			return 0;
		o[0].mode = o[1].mode = 3;
		o[1].reg = w >> 9 & 7;
		return 2;
	}
	if (sz == 3)
		return 0;
	if (line == 5)                                           // ADDQ, SUBQ
		return allowed(ea, M_DATA_ALTERABLE | (sz ? M_AN : 0));
	if ((w & 0xFF00) == 0x4400)                              // NEG
		return allowed(ea, M_DATA_ALTERABLE);
	const int kind = w >> 8;                                 // SUBI, ADDI, CMPI
	if (kind != 0x04 && kind != 0x06 && kind != 0x0C)
		return 0;
	if (!allowed(ea, M_DATA_ALTERABLE | (kind == 0x0C ? M_PCREL : 0)))
		return 0;
	o[0].mode = 7;
	o[0].reg = 4;
	o[1] = ea;
	return 2;
}

static int arith_sweep(uint16_t op)
{
	struct operand o[2];
	int size;
	const int operands = arith_form(op, o, &size);
	if (!operands)
		return -1;
	// in the middle of a 4 KiB page: an operand across two is left to the interpreter
	for (int i = 0; i < 8; i++)
		wr32(R_A(i), DATA + 0x900);
	wr32(REGS + 76, DATA + 0x900);
	wr16(R_SR, 0x2000 | (rnd() & 0x1F));
	const int compiled = sweep_operands(o, operands, size);
	// the low byte of an absolute address, behind the immediate if there is one
	const struct operand last = o[operands - 1];
	if (last.mode == 7 && last.reg < 2)
	{
		const int before = operands == 2 ? (size == 4 ? 4 : 2) : 0;
		at(CODE + 2 + before + (last.reg ? 3 : 1))[0] &= ~3;
	}
	return compiled;
}

enum { ADD, SUB, CMP, ADDA, SUBA, CMPA, ADD_TO, SUB_TO, ADDI, SUBI, CMPI, ADDQ, SUBQ, NEG, CMPM, KINDS };

static int arith_random(uint16_t* words)
{
	static const uint16_t ops[KINDS] = { 0xD000, 0x9000, 0xB000, 0xD0C0, 0x90C0, 0xB0C0, 0xD100, 0x9100,
		0x0600, 0x0400, 0x0C00, 0x5000, 0x5100, 0x4400, 0xB108 };
	const int kind = rnd() % KINDS;
	const int sz = rnd() % 3, size = 1 << sz;
	const uint16_t high = (uint16_t) ((rnd() & 7) << 9);
	uint16_t op = (uint16_t) (ops[kind] | sz << 6);
	struct operand o;
	int n = 1;
	switch (kind)
	{
		case ADD: case SUB: case CMP:
			o = random_operand(sz ? M_ALL : M_ALL & ~M_AN);
			op |= (uint16_t) (high | o.mode << 3 | o.reg);
			n += ea_words(o, size, 1, words + n);
			break;
		case ADDA: case SUBA: case CMPA:
		{
			const int lng = rnd() & 1;
			// mostly a small immediate, or the pointers soon point nowhere
			if (rnd() % 4)
			{
				const int16_t small = (int16_t) (rnd() % 65 - 32);
				o.mode = 7;
				o.reg = 4;
				if (lng)
					words[n++] = small < 0 ? 0xFFFF : 0;
				words[n++] = (uint16_t) small;
			}
			else
			{
				o = random_operand(M_ALL);
				n += ea_words(o, lng ? 4 : 2, 1, words + n);
			}
			op = (uint16_t) (ops[kind] | lng << 8 | pointer_register() << 9 | o.mode << 3 | o.reg);
			break;
		}
		case ADD_TO: case SUB_TO: case NEG:
			o = random_operand(kind == NEG ? M_DATA_ALTERABLE : M_MEMORY_ALTERABLE);
			op |= (uint16_t) ((kind == NEG ? 0 : high) | o.mode << 3 | o.reg);
			n += ea_words(o, size, 0, words + n);
			break;
		case ADDI: case SUBI: case CMPI:
		{
			const struct operand imm = { 7, 4 };
			o = random_operand(M_DATA_ALTERABLE | (kind == CMPI ? M_PCREL : 0));
			op |= (uint16_t) (o.mode << 3 | o.reg);
			n += ea_words(imm, size, 0, words + n);
			n += ea_words(o, size, kind == CMPI, words + n);
			break;
		}
		case ADDQ: case SUBQ:
			o = random_operand(M_DATA_ALTERABLE | (sz ? M_AN : 0));
			op |= (uint16_t) (high | o.mode << 3 | o.reg);
			n += ea_words(o, size, 0, words + n);
			break;
		default:
			op |= (uint16_t) (pointer_register() << 9 | pointer_register());
	}
	words[0] = op;
	return n;
}

// The read-modify-writes on (A0), (A0)+ and -(A0) at `a0`, between two instructions
static void modify_access(uint32_t a0)
{
	// ADD D7, SUB D7, ADDQ, SUBQ, NEG, ADDI and SUBI, without size and mode
	static const uint16_t ops[] = { 0xDF00, 0x9F00, 0x5600, 0x5B00, 0x4400, 0x0600, 0x0400 };
	for (size_t k = 0; k < sizeof(ops) / sizeof(ops[0]); k++)
		for (int sz = 0; sz < 3; sz++)
			for (int mode = 2; mode <= 4; mode++)
			{
				const int size = 1 << sz;
				uint16_t words[3] = { (uint16_t) (ops[k] | sz << 6 | mode << 3) };
				int n = 1;
				if (ops[k] >> 8 == 0x06 || ops[k] >> 8 == 0x04)
				{
					if (sz == 2)
						words[n++] = 0x8000;
					words[n++] = 0x7F81;
				}
				const uint32_t ea = mode == 4 ? a0 - size : a0;
				const uint64_t compiled = run_access(words, n, a0, DATA);
				const int across = (ea & 0xFFF) > 0x1000u - size;
				check(compiled == (M68K_EVENT_KIND(event) == M68K_EVENT_FAULT ? 1 : across ? 2 : 3),
					"an operand across two pages, and only that, is left to the interpreter");
			}
}

// The instructions that only load, A0 and A1 pointing to their operands
static void load_access(uint32_t a0, uint32_t a1)
{
	for (int sz = 0; sz < 3; sz++)
	{
		const uint16_t s = (uint16_t) (sz << 6);
		for (int mode = 2; mode <= 4; mode++)
		{
			const uint16_t ea = (uint16_t) (mode << 3);
			// ADD, SUB, CMP <ea>,D1
			const uint16_t two[] = { (uint16_t) (0xD200 | s | ea), (uint16_t) (0x9200 | s | ea),
				(uint16_t) (0xB200 | s | ea) };
			for (size_t k = 0; k < 3; k++)
				one_access(&two[k], 1, a0, a1);
			const uint16_t cmpi[] = { (uint16_t) (0x0C00 | s | ea), 0x8000, 0x0001 };
			uint16_t shorter[] = { cmpi[0], 0x0081 };
			one_access(sz == 2 ? cmpi : shorter, sz == 2 ? 3 : 2, a0, a1);
			if (sz == 2)
				continue;
			// ADDA, SUBA, CMPA <ea>,A0 and ,A1, word and long
			for (int to = 0; to < 2; to++)
			{
				const uint16_t an = (uint16_t) (0x00C0 | to << 9 | sz << 8 | ea);
				const uint16_t three[] = { (uint16_t) (0xD000 | an), (uint16_t) (0x9000 | an), (uint16_t) (0xB000 | an) };
				for (size_t k = 0; k < 3; k++)
					one_access(&three[k], 1, a0, a1);
			}
		}
		// CMPM (A0)+,(A1)+ and (A0)+,(A0)+
		const uint16_t cmpm[] = { (uint16_t) (0xB308 | s), (uint16_t) (0xB108 | s) };
		for (size_t k = 0; k < 2; k++)
			one_access(&cmpm[k], 1, a0, a1);
	}
}

// A7 moves by 2 for a byte, and is the destination of its own source
static void arith_stack(void)
{
	static const uint16_t ops[] = { 0xBF0F /* CMPM.B (A7)+,(A7)+ */, 0xB10F /* CMPM.B (A7)+,(A0)+ */,
		0xBF08 /* CMPM.B (A0)+,(A7)+ */, 0xD01F /* ADD.B (A7)+,D0 */, 0xD127 /* ADD.B D0,-(A7) */,
		0x4427 /* NEG.B -(A7) */, 0x561F /* ADDQ.B #3,(A7)+ */, 0x0C1F /* CMPI.B #x,(A7)+ */,
		0xDEDF /* ADDA.W (A7)+,A7 */, 0x9FE7 /* SUBA.L -(A7),A7 */, 0xBEDF /* CMPA.W (A7)+,A7 */ };
	for (size_t k = 0; k < sizeof(ops) / sizeof(ops[0]); k++)
	{
		const uint16_t words[] = { ops[k], 0x0012 };
		one_access(words, ops[k] >> 8 == 0x0C ? 2 : 1, DATA, DATA + 0x40);
	}
}

// Every pair of operands at the limits of each size, with every flag clear and set, the instruction alone in its block,
// so that no later one writes the flags again. In the table: the opcode without its size, the words of an immediate,
// which then is the first operand, and whether (A0) is the first operand and not the second.
static void arith_limits(void)
{
	static const uint32_t values[] = { 0, 1, 0x7F, 0x80, 0xFF, 0x7FFF, 0x8000, 0xFFFF, 0x7FFFFFFFu, 0x80000000u,
		0xFFFFFFFFu, 0x12345678u };
	const size_t n = sizeof(values) / sizeof(values[0]);
	static const struct { uint16_t op; int immediate, loads; } forms[] = {
		// ADD, SUB, CMP D0,D1; NEG D1; ADDQ, SUBQ #8,D1; ADDA, SUBA, CMPA D0,A1
		{ 0xD200, 0, 0 }, { 0x9200, 0, 0 }, { 0xB200, 0, 0 }, { 0x4401, 0, 0 }, { 0x5001, 0, 0 }, { 0x5101, 0, 0 },
		{ 0xD2C0, 0, 0 }, { 0x92C0, 0, 0 }, { 0xB2C0, 0, 0 },
		// ADD, SUB D0,(A0); NEG (A0); ADDQ, SUBQ #8,(A0)
		{ 0xD110, 0, 0 }, { 0x9110, 0, 0 }, { 0x4410, 0, 0 }, { 0x5010, 0, 0 }, { 0x5110, 0, 0 },
		// ADD, SUB, CMP (A0),D1; CMPM (A0)+,(A1)+; ADDA, SUBA, CMPA (A0),A1
		{ 0xD210, 0, 1 }, { 0x9210, 0, 1 }, { 0xB210, 0, 1 }, { 0xB308, 0, 1 }, { 0xD2D0, 0, 1 }, { 0x92D0, 0, 1 },
		{ 0xB2D0, 0, 1 },
		// ADDI, SUBI, CMPI #,D1 and #,(A0)
		{ 0x0601, 1, 0 }, { 0x0401, 1, 0 }, { 0x0C01, 1, 0 }, { 0x0610, 1, 0 }, { 0x0410, 1, 0 }, { 0x0C10, 1, 0 },
	};
	for (size_t k = 0; k < sizeof(forms) / sizeof(forms[0]); k++)
		for (int sz = 0; sz < 3; sz++)
		{
			// the address forms have word and long, in bit 8
			const int address = (forms[k].op & 0xC0) == 0xC0;
			if (address && sz == 0)
				continue;
			const int size = 1 << sz;
			const uint16_t op = (uint16_t) (forms[k].op | (address ? (sz == 2) << 8 : sz << 6));
			for (size_t a = 0; a < n; a++)
			{
				const uint16_t long_words[] = { op, HI(values[a]), LO(values[a]) };
				const uint16_t short_words[] = { op, LO(values[a]) };
				const int length = !forms[k].immediate ? 1 : size == 4 ? 3 : 2;
				memcpy(at(base), pristine, GUEST_SIZE);
				put(CODE, length == 2 ? short_words : long_words, length);
				END(CODE + 2 * length);
				start(CODE);
				for (size_t b = 0; b < n; b++)
					for (int flags = 0; flags <= 0x1F; flags += 0x1F)
					{
						wr32(R_PC, CODE);
						wr16(R_SR, 0x2000 | flags);
						wr32(R_D(0), values[a]);
						wr32(R_D(1), values[b]);
						wr32(R_A(0), DATA + 0x100);
						// CMPM's second operand is in memory
						const int cmpm = (op & 0xF138) == 0xB108 && !address;
						wr32(R_A(1), cmpm ? DATA + 0x200 : values[b]);
						// the operand's bytes are the value's low ones
						wr32(DATA + 0x100, values[forms[k].loads ? a : b] << (32 - 8 * size));
						wr32(DATA + 0x200, values[b] << (32 - 8 * size));
						const uint64_t count = compiled_instructions();
						compare(0);
						check(compiled_instructions() == count + 1, "a flag case ran compiled");
					}
			}
		}
}

// Stores that change only the first word of the block, from below it, in a loop that comes back to that word
static void arith_store_low_end(void)
{
	const uint32_t pc = CODE + 0x100;
	// ADD.W D0,(A0) from one byte below, ADD.L D0,(A0) from three and from two: each makes MOVEQ #1,D1 a MOVEQ #1,D4
	const struct { uint16_t store; uint32_t below, d0; } cases[] = {
		{ 0xD150, 1, 6 }, { 0xD190, 3, 6 }, { 0xD190, 2, 0x600 },
	};
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		// MOVEQ #1,D1; the store; ADDQ.L #1,D3; DBF D2 back
		PUT(pc, 0x7201, cases[i].store, 0x5283, 0x51CA, 0xFFF8);
		END(pc + 10);
		start(pc);
		wr32(R_D(0), cases[i].d0);
		wr32(R_D(2), 1);
		wr32(R_D(4), 0);
		wr32(R_A(0), pc - cases[i].below);
		const uint64_t count = compiled_instructions();
		compare(0);
		check(rd32(R_D(4)) == 1 && compiled_instructions() > count, "the changed instruction ran");
	}
}

static void arith_directed(void)
{
	// a page with nothing mapped on either side
	const uint32_t lone = base + 0x90000u;
	if (!map_at(lone, page))
		return;
	extra = lone;
	uint32_t places[64];
	size_t nplaces = 0;
	for (int d = -4; d <= 4; d++)
	{
		places[nplaces++] = lone + d;
		places[nplaces++] = lone + page + d;
		places[nplaces++] = DATA + 0x1000 + d;
		places[nplaces++] = 0x3000 + d;          // low memory, which compiled code reaches through the engine
		places[nplaces++] = 0x10000 + d;
	}
	for (size_t i = 0; i < nplaces; i++)
	{
		modify_access(places[i]);
		load_access(places[i], DATA);
		load_access(DATA, places[i]);
	}
	// a read that succeeds and a write that faults
	extra = 0;
	if (mprotect(at(lone), page, PROT_READ))
		check(0, "cannot write-protect a page");
	modify_access(lone + 8);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_FAULT, "the write faulted");
	munmap(at(lone), page);

	arith_stack();
	arith_limits();
	arith_store_low_end();

	// left to the interpreter as the block's first instruction, and in a loop: ADDQ.W #1,(A0)+; DBF D0
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x5258, 0x51C8, 0xFFFC);
	END(CODE + 6);
	for (int first = 0; first < 2; first++)
	{
		start(CODE);
		wr32(R_D(0), 8);
		wr32(R_A(0), DATA + 0x1000 - (first ? 1 : 7));
		run_all(0);
		check(M68K_EVENT_KIND(event) == M68K_EVENT_RETURN, "the loop ended");
	}

	// each read-modify-write makes the block's MOVEQ #1,D2 something else, from a register, in the block and in low memory
	static const uint16_t stores[] = { 0x5250 /* ADDQ.W #1,(A0) */, 0xD150 /* ADD.W D0,(A0) */,
		0x9150 /* SUB.W D0,(A0) */, 0x4450 /* NEG.W (A0) */, 0x5220 /* ADDQ.B #1,-(A0) */, 0xD198 /* ADD.L D0,(A0)+ */ };
	for (size_t k = 0; k < sizeof(stores) / sizeof(stores[0]); k++)
		for (uint32_t lowmem = 0; lowmem < 2; lowmem++)
		{
			const uint16_t words[] = { stores[k], 0x5283, 0x5284, 0x7401, 0x5285 };
			const uint32_t target = (lowmem ? 0x3000 : CODE) + 6;
			store_into_code(lowmem ? LOWMEM + 0x3000 : CODE, words, 5, target + (stores[k] == 0x5220 ? 2 : 0), 1);
		}
	// ADDI.W #1,(A0), one word later for its immediate
	static const uint16_t addi[] = { 0x0650, 0x0001, 0x5283, 0x5284, 0x7401, 0x5285 };
	store_into_code(CODE, addi, 6, CODE + 8, 0);

	// ADDQ.W #1,(A0) makes an ADDQ.L #1,D7, which wrote all flags, an ADDQ.L #1,A0, which writes none; LEA (A1),A2 twice
	// between them
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x5250, 0x45D1, 0x45D1, 0x5287);
	END(CODE + 8);
	start(CODE);
	wr16(R_SR, 0x201F);
	wr32(R_A(0), CODE + 6);
	const uint64_t count = compiled_instructions();
	compare(0);
	check(compiled_instructions() > count, "the storing block ran compiled");

	// ADDQ.W #,(0x7F,A0,A1.W*2): with the large blocks' A0 and A1, an odd address below the stubs
	static const uint16_t largest[] = { 0x5070, 0x927F };
	large_blocks(largest, 2, 0x0E00);
}

const struct family arith_family = { "arith", KINDS, arith_sweep, arith_random, NULL, arith_directed };
