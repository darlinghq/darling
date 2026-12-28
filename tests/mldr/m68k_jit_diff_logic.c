// Copyright (C) 2026 Darling contributors
//
// AND, OR, EOR, NOT, ANDI, ORI, EORI, the last three also to CCR, and MOVE to and from CCR

#include "m68k_jit_diff.h"

static int logic_sweep(uint16_t op)
{
	const int line = op >> 12, group = op & 0xFF00, mode = op >> 3 & 7, reg = op & 7, sz = op >> 6 & 3;
	const int data = mode != 1 && (mode < 7 || reg < 5);
	const int alterable = mode != 1 && (mode < 7 || reg < 2);
	const struct operand ea = { mode, reg }, immediate = { 7, 4 };
	struct operand o[2] = { ea };
	int count = 1, size = 1 << sz, modifies = 0;
	if (op == 0x003C || op == 0x023C || op == 0x0A3C)
	{
		PUT(CODE + 2, word(), ILLEGAL);
		return 1;
	}
	if ((group == 0x0000 || group == 0x0200 || group == 0x0A00) && sz != 3 && alterable)
	{
		o[0] = immediate;
		o[1] = ea;
		count = 2;
		modifies = mode != 0;
	}
	else if ((line == 8 || line == 0xB || line == 0xC) && sz != 3)
	{
		if (!(op & 0x100) && (line == 0xB || !data))
			return -1;
		if ((op & 0x100) && (!alterable || (line != 0xB && mode == 0)))
			return -1;
		modifies = (op & 0x100) && mode != 0;
	}
	else if (group == 0x4600 && sz != 3 && alterable)
		modifies = mode != 0;
	else if (((op & 0xFFC0) == 0x44C0 && data) || ((op & 0xFFC0) == 0x42C0 && alterable))
		size = 2;
	else
		return -1;
	if (mode >= 2)
	{
		// in the middle of a 4 KiB page: an operand that is modified across two is left to the interpreter
		for (int i = 0; i < 8; i++)
			wr32(R_A(i), DATA + 0x900);
		wr32(REGS + 76, DATA + 0x900);
		wr16(R_SR, 0x2000 | (rnd() & 0x1F));
	}
	const int compiled = sweep_operands(o, count, size);
	// the low byte of an absolute address
	if (modifies && mode == 7)
		at(CODE + 2 + (count == 2 ? (size == 4 ? 4 : 2) : 0) + (reg ? 3 : 1))[0] &= ~3;
	return compiled;
}

enum { TO_DN, TO_EA, IMMEDIATE, NOT, CCR_IMMEDIATE, TO_CCR, FROM_CCR, KINDS };

static int logic_random(uint16_t* words)
{
	static const uint16_t lines[] = { 0x8000, 0xC000, 0xB000 };
	static const uint16_t immediates[] = { 0x0000, 0x0200, 0x0A00 };
	const int kind = rnd() % KINDS, sz = rnd() % 3, size = 1 << sz;
	const uint16_t dn = (uint16_t) ((rnd() & 7) << 9);
	const struct operand immediate = { 7, 4 };
	struct operand o;
	int n = 1;
	uint16_t op;
	switch (kind)
	{
		case TO_DN:
			o = random_operand(0xFFD);
			op = (uint16_t) (lines[rnd() % 2] | dn | sz << 6);
			break;
		case TO_EA:
		{
			const uint16_t line = lines[rnd() % 3];
			o = random_operand(line == 0xB000 ? 0x1FD : 0x1FC);
			op = (uint16_t) (line | dn | 0x100 | sz << 6);
			break;
		}
		case IMMEDIATE:
			o = random_operand(0x1FD);
			op = (uint16_t) (immediates[rnd() % 3] | sz << 6);
			n += ea_words(immediate, size, 0, words + n);
			break;
		case NOT:
			o = random_operand(0x1FD);
			op = (uint16_t) (0x4600 | sz << 6);
			break;
		case CCR_IMMEDIATE:
			words[0] = (uint16_t) (immediates[rnd() % 3] | 0x3C);
			words[1] = word();
			return 2;
		case TO_CCR:
			o = random_operand(0xFFD);
			op = 0x44C0;
			break;
		default:
			o = random_operand(0x1FD);
			op = 0x42C0;
	}
	words[0] = (uint16_t) (op | o.mode << 3 | o.reg);
	// an address register as the index only where nothing is stored
	return n + ea_words(o, kind >= TO_CCR ? 2 : size, kind == TO_DN || kind == TO_CCR, words + n);
}

// The instructions and a jump out of them, which every flag reaches, with D0, D1, the long at (A0) and the CCR as given
static void flags_case(const uint16_t* words, size_t n, uint32_t d0, uint32_t d1, uint32_t m, uint16_t ccr)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	put(CODE, words, n);
	END(CODE + 2 * (uint32_t) n);
	start(CODE);
	wr16(R_SR, 0x2000 | ccr);
	wr32(R_D(0), d0);
	wr32(R_D(1), d1);
	wr32(R_A(0), DATA + 0x100);
	wr32(DATA + 0x100, m);
	const uint64_t count = compiled_instructions();
	compare(0);
	check(compiled_instructions() > count, "a logic instruction ran in compiled code");
}

static void directed_flags(void)
{
	static const uint32_t values[] = { 0, 1, 0x7F, 0x80, 0xFF, 0x100, 0x7FFF, 0x8000, 0xFFFF, 0x10000, 0x7FFFFFFF,
		0x80000000u, 0xFFFFFF00u, 0xFFFF0000u, 0xFFFFFFFFu };
	const size_t nvalues = sizeof(values) / sizeof(values[0]);
	// AND.x D0,D1; OR.x D0,D1; EOR.x D0,D1; NOT.x D1; AND.x D0,(A0); OR.x D0,(A0); EOR.x D0,(A0); NOT.x (A0); and,
	// with (A0) as the source, AND.x (A0),D1; OR.x (A0),D1
	static const uint16_t registers[] = { 0xC200, 0x8200, 0xB101, 0x4601, 0xC110, 0x8110, 0xB110, 0x4610, 0xC210, 0x8210 };
	// ANDI.x, ORI.x, EORI.x #d0,D1 and #d0,(A0)
	static const uint16_t immediates[] = { 0x0201, 0x0001, 0x0A01, 0x0210, 0x0010, 0x0A10 };
	for (size_t a = 0; a < nvalues; a++)
		for (size_t b = 0; b < nvalues; b++)
		{
			const uint16_t ccr = (a + b) & 1 ? 0x1F : 0;
			for (int sz = 0; sz < 3; sz++)
			{
				// a memory operand of the size is the high part of its long
				const int shift = sz == 0 ? 24 : sz == 1 ? 16 : 0;
				for (size_t k = 0; k < sizeof(registers) / sizeof(registers[0]); k++)
				{
					const uint16_t op = (uint16_t) (registers[k] | sz << 6);
					flags_case(&op, 1, values[a], values[b], values[k < 8 ? b : a] << shift, ccr);
				}
				for (size_t k = 0; k < sizeof(immediates) / sizeof(immediates[0]); k++)
				{
					uint16_t words[3] = { (uint16_t) (immediates[k] | sz << 6), HI(values[a]), LO(values[a]) };
					if (sz < 2)
						words[1] = LO(values[a]);
					flags_case(words, sz < 2 ? 2 : 3, 0, values[b], values[b] << shift, ccr);
				}
			}
		}
}

static void directed_ccr(void)
{
	for (uint16_t ccr = 0; ccr < 32; ccr++)
		for (uint32_t v = 0; v < 32; v++)
		{
			// the other bits of the immediate and of the source count for nothing
			const uint16_t high = (uint16_t) (rnd() & 0xFFE0);
			static const uint16_t ops[] = { 0x003C, 0x023C, 0x0A3C };
			for (size_t k = 0; k < 3; k++)
			{
				const uint16_t words[] = { ops[k], (uint16_t) (high | v) };
				flags_case(words, 2, 0, 0, 0, ccr);
			}
			const uint16_t to = 0x44C0;           // MOVE D0,CCR
			flags_case(&to, 1, (uint32_t) rnd() << 5 | v, 0, 0, ccr);
			const uint16_t from_memory = 0x44D0;  // MOVE (A0),CCR
			flags_case(&from_memory, 1, 0, 0, (uint32_t) (high | v) << 16, ccr);
		}
	for (uint16_t ccr = 0; ccr < 32; ccr++)
	{
		const uint16_t from = 0x42C1;                 // MOVE CCR,D1
		flags_case(&from, 1, 0, 0xFFFFFFFFu, 0, ccr);
	}
}

// Flags of an earlier instruction that are read, or that stay
static void directed_liveness(void)
{
	static const uint16_t programs[][3] = {
		{ 0x5281, 0xC480, NOP },        // ADDQ.L #1,D1; AND.L D0,D2 keeps the X of the addition
		{ 0x5281, 0x42C2, 0x5283 },     // ADDQ.L #1,D1; MOVE CCR,D2; ADDQ.L #1,D3
		{ 0xC200, 0x42C2, 0x5283 },     // AND.B D0,D1; MOVE CCR,D2; ADDQ.L #1,D3
		{ 0x5281, 0x003C, 0x0000 },     // ADDQ.L #1,D1; ORI #0,CCR
		{ 0x5281, 0x023C, 0x001F },     // ADDQ.L #1,D1; ANDI #$1F,CCR
		{ 0x5281, 0x0A3C, 0x0000 },     // ADDQ.L #1,D1; EORI #0,CCR
	};
	for (size_t i = 0; i < sizeof(programs) / sizeof(programs[0]); i++)
		for (uint32_t k = 0; k < 4; k++)
		{
			static const uint32_t d1[] = { 0, 0x7FFFFFFF, 0xFFFFFFFFu, 0x80000000u };
			flags_case(programs[i], 3, 0x80, d1[k], 0, k & 1 ? 0x1F : 0);
		}
}

// The instruction on (A0), (A0)+ and -(A0) at `a0`; `modifies` when it reads the operand and writes it back
static void memory_access(uint16_t op, const uint16_t* immediate, size_t n, int size, int modifies, uint32_t a0)
{
	for (int mode = 2; mode <= 4; mode++)
	{
		uint16_t words[3] = { (uint16_t) (op | mode << 3) };
		memcpy(words + 1, immediate, 2 * n);
		const uint32_t ea = mode == 4 ? a0 - size : a0;
		const uint64_t compiled = run_access(words, 1 + n, a0, DATA);
		const int across = modifies && (ea & 0xFFF) > 0x1000u - size;
		check(compiled == (M68K_EVENT_KIND(event) == M68K_EVENT_FAULT ? 1 : across ? 2 : 3),
			"an operand modified across two pages, and only that, is left to the interpreter");
	}
}

static void memory_accesses(uint32_t a0)
{
	static const uint16_t imm[] = { 0x8001, 0x0F0F };
	for (int sz = 0; sz < 3; sz++)
	{
		const int size = 1 << sz;
		const uint16_t s = (uint16_t) (sz << 6);
		const size_t n = size == 4 ? 2 : 1;
		memory_access(0xC200 | s, imm, 0, size, 0, a0);       // AND <ea>,D1
		memory_access(0x8200 | s, imm, 0, size, 0, a0);       // OR <ea>,D1
		memory_access(0xC100 | s, imm, 0, size, 1, a0);       // AND D0,<ea>
		memory_access(0x8100 | s, imm, 0, size, 1, a0);       // OR D0,<ea>
		memory_access(0xB100 | s, imm, 0, size, 1, a0);       // EOR D0,<ea>
		memory_access(0x0200 | s, imm, n, size, 1, a0);       // ANDI
		memory_access(0x0000 | s, imm, n, size, 1, a0);       // ORI
		memory_access(0x0A00 | s, imm, n, size, 1, a0);       // EORI
		memory_access(0x4600 | s, imm, 0, size, 1, a0);       // NOT
	}
	memory_access(0x44C0, imm, 0, 2, 0, a0);                  // MOVE <ea>,CCR
	memory_access(0x42C0, imm, 0, 2, 0, a0);                  // MOVE CCR,<ea>
}

static void directed_faults(void)
{
	// a page with nothing mapped on either side
	const uint32_t lone = base + 0xA0000u;
	if (!map_at(lone, page))
		return;
	extra = lone;
	for (int d = -4; d <= 4; d++)
	{
		memory_accesses(lone + d);
		memory_accesses(lone + page + d);
		memory_accesses(DATA + 0x1000 + d);
		memory_accesses(0x3000 + d);          // low memory, which compiled code reaches through the engine
		memory_accesses(0x10000 + d);
	}
	// a read that succeeds and a write that faults
	extra = 0;
	if (mprotect(at(lone), page, PROT_READ))
		check(0, "cannot write-protect a page");
	memory_accesses(lone + 8);
	munmap(at(lone), page);
}

// Each store of the family changes a later instruction of its own block. What runs there instead writes no flags, so that
// those of the storing instruction are seen; only after MOVE CCR, which sets none, it is an ORI.B.
static void directed_self_modifying(void)
{
	static const struct
	{
		uint16_t words[3];
		uint16_t n;
		// where the store goes, from the changed instruction on, and A0 from there
		uint16_t byte, a0;
		uint32_t d0;
		// MOVEA.L A0,A2 and A0,A4, unless the store makes them that
		uint16_t first;
	} stores[] = {
		{ { 0x8150 }, 1, 0, 0, 0x0200, 0x2448 },                    // OR.W D0,(A0)
		{ { 0x8158 }, 1, 0, 0, 0x0200, 0x2448 },                    // OR.W D0,(A0)+
		{ { 0x8160 }, 1, 0, 2, 0x0200, 0x2448 },                    // OR.W D0,-(A0)
		{ { 0xB110 }, 1, 0, 0, 2, 0x2448 },                         // EOR.B D0,(A0)
		{ { 0xC190 }, 1, 0, 0, 0xFBFFFFFFu, 0x2448 },               // AND.L D0,(A0)
		{ { 0x0A50, 0x0200 }, 2, 0, 0, 0, 0x2448 },                 // EORI.W #$200,(A0)
		{ { 0x0010, 0x0002 }, 2, 0, 0, 0, 0x2448 },                 // ORI.B #2,(A0)
		{ { 0x4610 }, 1, 1, 0, 0, 0x24B7 },                         // NOT.B (A0): from MOVE.L (d8,A7,D2.L),(A2)
		// ANDI #0,CCR; MOVE CCR,(A0), which makes it ORI.B #imm,D0
		{ { 0x023C, 0x0000, 0x42D0 }, 3, 0, 0, 0, 0x2448 },
	};
	for (size_t i = 0; i < sizeof(stores) / sizeof(stores[0]); i++)
		for (uint32_t in_lowmem = 0; in_lowmem < 2; in_lowmem++)
		{
			// the store, MOVEA.L A0,A4 and A0,A5, the instruction that changes, and MOVEA.L A0,A4
			uint16_t words[7];
			const uint32_t n = stores[i].n;
			memcpy(words, stores[i].words, 2 * n);
			words[n] = 0x2848;
			words[n + 1] = 0x2A48;
			words[n + 2] = stores[i].first;
			words[n + 3] = 0x2848;
			const uint32_t pc = in_lowmem ? LOWMEM + 0x3000 : CODE;
			const uint32_t target = (in_lowmem ? 0x3000 : CODE) + 2 * n + 4 + stores[i].byte;
			store_into_code(pc, words, n + 4, target + stores[i].a0, stores[i].d0);
		}
}

// A fault behind an instruction that must not run again: the instruction that faults is the one that is replayed
static void directed_replay(void)
{
	// AND.W (A1),D2; MOVE (A1),CCR; MOVE CCR,(A1)
	static const uint16_t faulting[] = { 0xC451, 0x44D1, 0x42D1 };
	for (size_t i = 0; i < sizeof(faulting) / sizeof(faulting[0]); i++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		PUT(CODE, 0x2218, faulting[i]);   // MOVE.L (A0)+,D1 first
		END(CODE + 4);
		start(CODE);
		wr32(R_A(0), DATA);
		wr32(R_A(1), base + 0xA0000u);    // nothing is mapped there
		const uint64_t count = compiled_instructions();
		// the budget ends a replay that would start at the block's first instruction again and again
		compare(8);
		check(M68K_EVENT_KIND(event) == M68K_EVENT_FAULT && compiled_instructions() == count + 1, "the fault's replay");
	}
}

// Above low memory, from its first address to beyond 2 GiB, compiled code accesses memory itself, also for the store
// to what an instruction has loaded: the block goes on behind it, and no second one is made
static void directed_above_lowmem(void)
{
	static const uint16_t eor[] = { 0xB190 };     // EOR.L D0,(A0)
	static const uint32_t places[] = { 0x10000, 0x80000000u };
	for (size_t i = 0; i < sizeof(places) / sizeof(places[0]); i++)
	{
		if (!map_at(places[i], page))
			return;
		extra = places[i];
		fresh("eager", 32);
		uint64_t blocks = 0, instructions = 0;
		one_access(eor, 1, places[i], 0);
		m68k_jit_stats(jit, &blocks, &instructions);
		check(blocks == 1, "the access above low memory stayed in its block");
		extra = 0;
		munmap(at(places[i]), page);
	}
}

static void logic_directed(void)
{
	directed_flags();
	directed_liveness();
	directed_ccr();
	directed_faults();
	directed_self_modifying();
	directed_replay();
	directed_above_lowmem();
	// OR.W D0,(d8,A0,A0.W) with 24 address bits, the largest code of the family
	static const uint16_t largest[] = { 0x8170, 0x8010 };
	fresh("eager", 24);
	large_blocks(largest, 2, 0x0E00);
	fresh("eager", 32);
}

const struct family logic_family = { "logic", KINDS, logic_sweep, logic_random, NULL, logic_directed };
