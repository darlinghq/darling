// Copyright (C) 2026 Darling contributors
//
// MOVE, MOVEA, MOVEQ, LEA, PEA, CLR and TST

#include "m68k_jit_diff.h"

// MOVE, MOVEA, LEA, PEA, CLR and TST: the number of effective addresses, the source first, and their size; 0 for others
static int move_form(uint16_t w, struct operand o[2], int* size)
{
	const int line = w >> 12, mode = w >> 3 & 7, reg = w & 7, opmode = w >> 6 & 7, other = w >> 9 & 7;
	o[0].mode = mode;
	o[0].reg = reg;
	o[1].mode = opmode;
	o[1].reg = other;
	const int control = mode == 2 || mode == 5 || mode == 6 || (mode == 7 && reg < 4);
	if (line >= 1 && line <= 3)
	{
		*size = line == 1 ? 1 : line == 3 ? 2 : 4;
		if (ea_bytes(o[0], *size) < 0 || (*size == 1 && (mode == 1 || opmode == 1)) || (opmode == 7 && other > 1))
			return 0;
		return 2;
	}
	*size = 4;
	if (line != 4)
		return 0;
	if (opmode == 7 || (w & 0xFFC0) == 0x4840)          // LEA, PEA
		return control;
	if ((w >> 6 & 3) == 3)
		return 0;
	*size = 1 << (w >> 6 & 3);
	if ((w & 0xFF00) == 0x4200)                         // CLR
		return mode != 1 && (mode != 7 || reg < 2);
	if ((w & 0xFF00) == 0x4A00)                         // TST
		return ea_bytes(o[0], *size) >= 0 && !(mode == 1 && *size == 1);
	return 0;
}

static int move_sweep(uint16_t op)
{
	if (op >> 12 == 7 && !(op & 0x100))                   // MOVEQ
	{
		wr16(CODE + 2, ILLEGAL);
		return 1;
	}
	struct operand o[2];
	int size;
	const int operands = move_form(op, o, &size);
	return operands ? sweep_operands(o, operands, size) : -1;
}

enum { MOVEQ, MOVE, MOVEA, LEA, PEA, CLR, TST, KINDS };

// MOVE and its relatives with memory operands; returns the number of words
static int memory_instruction(int kind, uint16_t* out)
{
	// bits are modes: Dn, An, (An), (An)+, -(An), (d16,An), (d8,An,Xn), abs.W, abs.L, (d16,PC), (d8,PC,Xn), immediate
	const int sz = rnd() % 3, size = 1 << sz;
	const uint16_t move_line = (uint16_t) ((sz == 0 ? 1 : sz == 1 ? 3 : 2) << 12);
	struct operand src = { 0, 0 }, dst = { 0, 0 };
	int operands = 1, n = 1;
	uint16_t op = 0;
	switch (kind)
	{
		case MOVE:
			src = random_operand(size == 1 ? 0xFFD : 0xFFF);
			dst = random_operand(0x1FD);
			operands = 2;
			op = move_line;
			break;
		case MOVEA:
			// mostly from registers and immediates, or the pointers soon point nowhere
			src = random_operand(rnd() % 8 ? 0x802 : 0xFFF);
			dst.mode = 1;
			dst.reg = pointer_register();
			operands = 2;
			op = rnd() & 1 ? 0x2000 : 0x3000;
			break;
		case LEA:
			// not pc-relative: a store through a pointer into the code could hit the two words that follow it
			src = random_operand(0x1E4);
			op = (uint16_t) (0x41C0 | pointer_register() << 9);
			break;
		case PEA:
			src = random_operand(0x1E4);
			op = 0x4840;
			break;
		case CLR:
			src = random_operand(0x1FD);
			op = (uint16_t) (0x4200 | sz << 6);
			break;
		default:
			src = random_operand(size == 1 ? 0xFFD : 0xFFF);
			op = (uint16_t) (0x4A00 | sz << 6);
	}
	op |= (uint16_t) (src.mode << 3 | src.reg);
	const int ea_size = kind == MOVEA ? (op >> 12 == 3 ? 2 : 4) : size;
	const int loads = kind != CLR && kind != LEA && kind != PEA;
	n += ea_words(src, ea_size, kind != CLR && loads, out + n);
	if (operands == 2)
	{
		op |= (uint16_t) (dst.reg << 9 | dst.mode << 6);
		n += ea_words(dst, ea_size, 0, out + n);
	}
	// an immediate that becomes a pointer is one into the window
	if (kind == MOVEA && src.mode == 7 && src.reg == 4 && ea_size == 4)
	{
		out[1] = HI(DATA);
		out[2] = (uint16_t) (LO(DATA) + (rnd() & 0x3FFF));
	}
	out[0] = op;
	return n;
}

static int move_random(uint16_t* words)
{
	const int kind = rnd() % KINDS;
	if (kind != MOVEQ)
		return memory_instruction(kind, words);
	words[0] = (uint16_t) (0x7000 | (rnd() & 7) << 9 | (rnd() & 0xFF));
	return 1;
}

// MOVE of 1, 2 or 4 bytes from effective address (sm, sr) to (dm, dr)
static uint16_t move_op(int size, int dm, int dr, int sm, int sr)
{
	return (uint16_t) ((size == 1 ? 1 : size == 2 ? 3 : 2) << 12 | dr << 9 | dm << 6 | sm << 3 | sr);
}

// Accesses that wrap around the address space, with its last page mapped and without it
static void directed_wrap(uint32_t bits)
{
	const uint32_t last = (bits == 24 ? 0x1000000u : 0u) - page;
	for (int mapped = 0; mapped < 2; mapped++)
	{
		if (mapped && !map_at(last, page))
			return;
		extra = mapped ? last : 0;
		for (int size = 1; size <= 4; size *= 2)
		{
			const uint16_t ops[] = { move_op(size, 0, 0, 2, 0), move_op(size, 2, 0, 0, 1), move_op(size, 3, 1, 3, 0) };
			for (size_t k = 0; k < 3; k++)
				for (int d = -4; d <= 3; d++)
				{
					const uint32_t a = last + page + d;
					one_access(&ops[k], 1, k == 2 && d & 1 ? DATA : a, a);
				}
		}
		extra = 0;
		if (mapped)
			munmap(at(last), page);
	}
}

static void directed_24bit(void)
{
	fresh("eager", 24);
	memcpy(at(base), pristine, GUEST_SIZE);
	loop_at(CODE);
	start(0xAB000000u | CODE);
	wr32(R_D(0), 20);
	// not -1, which the loop would leave at
	wr32(R_D(1), 0);
	uint64_t count = compiled_instructions();
	compare(0);
	// 21 passes of 4 instructions
	check(compiled_instructions() == count + 84, "24-bit code is compiled, its branches too");

	// the data's addresses lose their top byte too
	memcpy(at(base), pristine, GUEST_SIZE);
	const uint16_t copy = move_op(4, 3, 1, 3, 0);
	one_access(&copy, 1, 0xAB000000u | DATA, 0xCD000000u | (DATA + 0x100));
	directed_wrap(24);

	// code at the top of the 24-bit address space goes on at address 0, not at what the host has above it
	const uint32_t top = 0x1000000u - page;
	if (mmap(at(top), 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != at(top))
	{
		check(0, "cannot map the pages around 16 MiB");
		return;
	}
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(0xFFFFF8, 0x5281, 0x5281, 0x5281, 0x5281);   // ADDQ.L #1,D1
	wr16(0x1000000, 0x5282);         // ADDQ.L #1,D2
	END(0x1000002);
	wr16(LOWMEM, 0x5283);            // ADDQ.L #1,D3
	END(LOWMEM + 2);
	// with 32 bits and then 24 on the same contexts: the blocks of one width are not those of the other
	for (uint32_t bits = 32; bits >= 24; bits -= 8)
	{
		m68k_set_address_bits(interp, bits);
		m68k_set_address_bits(jit, bits);
		start(0xFFFFF8);
		count = compiled_instructions();
		compare(0);
		check(M68K_EVENT_KIND(event) == M68K_EVENT_RETURN && compiled_instructions() > count, "code up to the top");
	}
	munmap(at(top), 2 * page);
	fresh("eager", 32);
}

// The interpreter runs the words that it has fetched already, even when a store has changed them since
static void directed_stale(void)
{
	for (uint32_t off = 2; off <= 4; off += 2)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		PUT(CODE, 0xD170, 0x0150, 0x7401, 0x7601);   // ADD.W D0,(A0) in the full format, which stays interpreted
		END(CODE + 8);
		start(CODE);
		wr32(R_D(0), 1);
		wr32(R_A(0), CODE + off + 2);
		compare(0);
	}
}

// Every access of instructions with one and two of them, at every alignment around both ends of a page with nothing
// mapped on either side, and across a page boundary inside the window
static void directed_access_faults(void)
{
	const uint32_t lone = base + 0x80000u;
	if (!map_at(lone, page))
		return;
	extra = lone;
	uint32_t places[32];
	size_t nplaces = 0;
	for (int d = -4; d <= 4; d++)
	{
		places[nplaces++] = lone + d;
		places[nplaces++] = lone + page + d;
	}
	places[nplaces++] = DATA + 0x100;
	places[nplaces++] = DATA + 0x4000 - 3;
	places[nplaces++] = DATA + 0x4000 - 1;

	// MOVE between two places
	static const int modes[][2] = { { 2, 2 }, { 3, 3 }, { 4, 4 }, { 3, 4 }, { 4, 3 } };
	for (size_t m = 0; m < sizeof(modes) / sizeof(modes[0]); m++)
		for (int size = 1; size <= 4; size *= 2)
			for (size_t i = 0; i < nplaces; i++)
				for (size_t j = 0; j < nplaces; j++)
				{
					const uint16_t op = move_op(size, modes[m][1], 1, modes[m][0], 0);
					one_access(&op, 1, places[i], places[j]);
				}
	// the same register on both sides, and one access
	for (int size = 1; size <= 4; size *= 2)
	{
		const uint16_t sz = (uint16_t) ((size == 1 ? 0 : size == 2 ? 1 : 2) << 6);
		const uint16_t ops[] = {
			move_op(size, 3, 0, 3, 0), move_op(size, 4, 0, 4, 0), move_op(size, 3, 0, 4, 0), move_op(size, 4, 0, 3, 0),
			move_op(size, 2, 0, 3, 0), move_op(size, 3, 0, 2, 0),
			move_op(size, 0, 1, 3, 0), move_op(size, 0, 1, 4, 0), move_op(size, 3, 0, 0, 1), move_op(size, 4, 0, 0, 1),
			(uint16_t) (0x4200 | sz | 0x18), (uint16_t) (0x4200 | sz | 0x20),   // CLR (A0)+, -(A0)
			(uint16_t) (0x4A00 | sz | 0x18), (uint16_t) (0x4A00 | sz | 0x20),   // TST (A0)+, -(A0)
		};
		for (size_t k = 0; k < sizeof(ops) / sizeof(ops[0]); k++)
			for (size_t i = 0; i < nplaces; i++)
				one_access(&ops[k], 1, places[i], DATA);
		if (size == 1)
			continue;
		const uint16_t movea[] = { move_op(size, 1, 0, 3, 0), move_op(size, 1, 0, 4, 0), move_op(size, 3, 0, 1, 0),
			move_op(size, 4, 0, 1, 0) };
		for (size_t k = 0; k < sizeof(movea) / sizeof(movea[0]); k++)
			for (size_t i = 0; i < nplaces; i++)
				one_access(&movea[k], 1, places[i], DATA);
	}
	// the destination's index is the register that the source advances: (A0)+ or -(A0) to (d8,A1,A0.L) and (d8,A1,A0.W)
	for (size_t i = 0; i < nplaces; i++)
		for (int k = 0; k < 4; k++)
		{
			const uint16_t words[] = { move_op(4, 6, 1, k & 1 ? 4 : 3, 0), (uint16_t) (k & 2 ? 0x8804 : 0x8004) };
			const uint32_t a0 = places[i];
			one_access(words, 2, a0, DATA + 0x2000 - (k & 2 ? a0 : (uint32_t) (int16_t) a0));
		}
	// PEA, the store of which goes through A7
	for (size_t i = 0; i < nplaces; i++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		PUT(CODE, 0x5282, 0x486F, 0x0010, 0x5283);   // ADDQ.L #1,D2; PEA (16,A7); ADDQ.L #1,D3
		END(CODE + 8);
		start(CODE);
		wr32(R_A(7), places[i]);
		compare(0);
	}
	// A7 moves by 2 for a byte
	const uint16_t bytes[] = { 0x1F00 /* MOVE.B D0,-(A7) */, 0x101F /* MOVE.B (A7)+,D0 */, 0x4227 /* CLR.B -(A7) */,
		0x4A1F /* TST.B (A7)+ */, 0x1F1F /* MOVE.B (A7)+,-(A7) */, 0x1EDF /* MOVE.B (A7)+,(A7)+ */ };
	for (size_t k = 0; k < sizeof(bytes) / sizeof(bytes[0]); k++)
		one_access(&bytes[k], 1, DATA, DATA);
	extra = 0;
	munmap(at(lone), page);
}

// Low memory, the address masks, and the forms that the compiled set ends at
static void directed_addresses(void)
{
	// (xxx).W and pointers into low memory, and across its end
	if (!map_at(0x10000, page))
		return;
	extra = 0x10000;
	for (uint32_t a = 0xFFFA; a <= 0x10001; a++)
	{
		const uint16_t ops[] = { move_op(4, 2, 1, 2, 0), move_op(2, 2, 1, 2, 0) };
		one_access(&ops[0], 1, a, 0x2000);
		one_access(&ops[0], 1, 0x2000, a);
		one_access(&ops[1], 1, a, a - 0x1000);
	}
	const uint16_t absw[] = { 0x21F8, 0x1000, 0x2001 };   // MOVE.L ($1000).W,($2001).W
	one_access(absw, 3, DATA, DATA);
	extra = 0;
	munmap(at(0x10000), page);

	// the clock, which stands still in this test: what is written to Ticks is read back
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x21C1, 0x016A, 0x2038, 0x016A);   // MOVE.L D1,($16A).W; MOVE.L ($16A).W,D0
	END(CODE + 8);
	start(CODE);
	wr32(R_D(1), 0x01020000);
	uint64_t count = compiled_instructions();
	m68k_run(jit, REGS, 0);
	check(compiled_instructions() == count + 2 && rd32(R_D(0)) == 0x01020000, "Ticks through compiled code");

	// a full-format extension word ends the block
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x2030, 0x0110);   // MOVE.L (A0,D0.W),D0 in the full format
	END(CODE + 4);
	start(CODE);
	wr32(R_D(0), 0);
	count = compiled_instructions();
	compare(0);
	check(compiled_instructions() == count, "the full format is not compiled");

	// blocks of the longest and of the most code
	for (int form = 0; form < 2; form++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		for (uint32_t i = 0; i < 64; i++)
			if (form)
				PUT(CODE + 6 * i, 0x13B0, 0x0800, 0x1810);   // MOVE.B (0,A0,D0.L),(16,A1,D1.L)
			else
				wr16(CODE + 2 * i, 0x22D8);                  // MOVE.L (A0)+,(A1)+
		const uint32_t length = form ? 6 * 40 : 2 * 64;
		END(CODE + length);
		start(CODE);
		wr32(R_D(0), 3);
		wr32(R_D(1), 5);
		wr32(R_A(0), DATA);
		wr32(R_A(1), DATA + 0x1000);
		count = compiled_instructions();
		compare(0);
		check(compiled_instructions() == count + (form ? 40 : 64), "a large block is compiled whole");
	}
}

// Self-modifying code: the running block, the slow path to it, and another block
static void directed_self_modifying(void)
{
	// the store, two instructions that it must leave alone, and MOVEQ #1,D2 that becomes a NOP or MOVEQ #5,D2: after the
	// NOP the flags are the store's, which the MOVEQ would have overwritten
	static const uint16_t stores[] = {
		0x30C0 /* MOVE.W D0,(A0)+ */, 0x3080 /* MOVE.W D0,(A0) */, 0x3100 /* MOVE.W D0,-(A0) */,
		0x2080 /* MOVE.L D0,(A0) */,
	};
	for (size_t i = 0; i < sizeof(stores) / sizeof(stores[0]); i++)
		for (uint32_t in_lowmem = 0; in_lowmem < 2; in_lowmem++)
		{
			// MOVEA.L A0,An around it: no flags
			const uint16_t words[] = { stores[i], 0x2448, 0x2648, 0x7401, 0x2848 };
			// the block in the window is also where low memory is, so a low address reaches it through the slow path
			const uint32_t pc = in_lowmem ? LOWMEM + 0x3000 : CODE;
			const uint32_t target = (in_lowmem ? 0x3000 : CODE) + 6;
			const int lng = stores[i] == 0x2080;
			store_into_code(pc, words, 5, target + (stores[i] == 0x3100 ? 2 : 0), lng ? 0x4E712848u : 0x4E71);
			store_into_code(pc, words, 5, target + (stores[i] == 0x3100 ? 2 : 0), lng ? 0x74052848u : 0x7405);
		}
	// a store whose 24-bit address has a top byte
	const uint16_t top[] = { 0x3080 /* MOVE.W D0,(A0) */, 0x5283, 0x5284, 0x7401, 0x5285 };
	fresh("eager", 24);
	store_into_code(CODE, top, 5, 0xAB000000u | (CODE + 6), 0x7405);
	fresh("eager", 32);

	// a byte that changes the immediate, CLR, and pushes: PEA and MOVE.L to -(A7), with A7 in the code
	const uint16_t byte[] = { 0x1080 /* MOVE.B D0,(A0) */, 0x5283, 0x5284, 0x7401, 0x5285 };
	store_into_code(CODE, byte, 5, CODE + 7, 9);
	const uint16_t clr[] = { 0x4250 /* CLR.W (A0) */, 0x5283, 0x5284, 0x7401, 0x5285 };
	store_into_code(CODE, clr, 5, CODE + 6, 0);
	const uint16_t pea[] = { 0x4851 /* PEA (A1) */, 0x5283, 0x5284, 0x7401, 0x7601, 0x7801, 0x5285 };
	store_into_code(CODE, pea, 7, 0, 0);
	const uint16_t push[] = { 0x2F00 /* MOVE.L D0,-(A7) */, 0x5283, 0x5284, 0x7401, 0x7601, 0x7801, 0x5285 };
	store_into_code(CODE, push, 7, 0, 0x74054E71u);
	// a loop that stores into its own body: ADDQ.L #1,D2; MOVE.W D0,(A0); ADDQ.L #1,D3; ADDQ.L #1,D4; DBF D1
	const uint16_t loop[] = { 0x323C, 0x0005, 0x5282, 0x3080, 0x5283, 0x5284, 0x5285, 0x51C9, 0xFFF4 };
	store_into_code(CODE, loop, 9, CODE + 10, 0x7A07);
	// a store to the block's first instruction, which the loop comes back to
	store_into_code(CODE, loop, 9, CODE + 4, 0x7407);

	// a block that was compiled, changed by the block that then jumps to it
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE + 0x100, 0x7401, 0x6000, 0x000A);   // MOVEQ #1,D2; BRA.W end
	END(CODE + 0x10E);
	PUT(CODE, 0x3080, 0x6000, 0x00FC);           // MOVE.W D0,(A0); BRA.W CODE+0x100
	for (uint32_t i = 1; i <= 3; i++)
	{
		start(CODE);
		wr32(R_D(0), 0x7400 + i);
		wr32(R_A(0), CODE + 0x100);
		const uint64_t count = compiled_instructions();
		compare(0);
		check(compiled_instructions() == count + 4, "the changed block was compiled again");
	}
}

// A store across the end of low memory, or of the address space, into the block that runs: it goes on as changed
static void directed_store_across(uint32_t bits)
{
	const uint32_t last = (bits == 24 ? 0x1000000u : 0u) - page;
	// with the store, D0, and the register that the changed first instruction then writes, with its sum
	const struct { uint32_t pc, a0, extra; uint16_t store; uint32_t d0; int reg; uint32_t value; } cases[] = {
		// into the block at 0x10000 from below, and into the one at the start of low memory's host address
		{ 0x10000, 0xFFFE, 0x10000, 0x2080, 0x7205, 3, 16 }, { LOWMEM, last + page - 2, last, 0x2080, 0x7205, 3, 16 },
		// MOVE.W D0,(A0), whose second byte makes MOVEQ #1,D1 a MOVEQ #1,D6
		{ 0x10000, 0xFFFF, 0x10000, 0x3080, 0x007C, 6, 1 },
	};
	fresh("eager", bits);
	for (size_t i = 0; i < 3; i++)
	{
		if (!map_at(cases[i].extra, page))
			return;
		extra = cases[i].extra;
		memcpy(at(base), pristine, GUEST_SIZE);
		memset(at(extra), 0, page);
		// MOVEQ #1,D1; ADD.L D1,D3; MOVE D0,(A0); ADDQ.L #1,D4; ADDQ.L #1,D5; DBF D2 back: D0 changes the first
		PUT(cases[i].pc, 0x7201, 0xD681, cases[i].store, 0x5284, 0x5285, 0x51CA, 0xFFF4);
		END(cases[i].pc + 14);
		start(cases[i].pc);
		wr32(R_D(0), cases[i].d0);
		wr32(R_D(2), 3);
		wr32(R_D(3), 0);
		wr32(R_D(6), 0);
		wr32(R_A(0), cases[i].a0);
		const uint64_t count = compiled_instructions();
		compare(0);
		check(rd32(R_D(cases[i].reg)) == cases[i].value && compiled_instructions() > count, "the changed instruction ran");
		extra = 0;
		munmap(at(cases[i].extra), page);
	}
	fresh("eager", 32);
}

// Stores that change only the first byte of the block, from below it; the loop comes back to that byte
static void directed_store_low_end(void)
{
	const uint32_t pc = CODE + 0x100;
	// MOVE.W D0,(A0) from one byte below, MOVE.L D0,(A0) from three and from two
	const struct { uint16_t store; uint32_t below, d0; } cases[] = {
		{ 0x3080, 1, 0x4E714E78 }, { 0x2080, 3, 0x4E714E78 }, { 0x2080, 2, 0x4E717801 },
	};
	for (size_t i = 0; i < 3; i++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		// MOVEQ #1,D1, which the store makes MOVEQ #1,D4; MOVE D0,(A0); ADDQ.L #1,D3; DBF D2 back
		PUT(pc, 0x7201, cases[i].store, 0x5283, 0x51CA, 0xFFF8);
		END(pc + 10);
		start(pc);
		wr32(R_D(0), cases[i].d0);
		wr32(R_D(2), 3);
		wr32(R_D(4), 0);
		wr32(R_A(0), pc - cases[i].below);
		const uint64_t count = compiled_instructions();
		compare(0);
		check(rd32(R_D(4)) == 1 && compiled_instructions() > count, "the changed instruction ran");
	}
}

// With 24 address bits, a pc and pointers with a top byte keep it in what an instruction computes from them
static void directed_top_byte(void)
{
	fresh("eager", 24);
	const uint32_t pc = 0xAB000000u | CODE;
	memcpy(at(base), pristine, GUEST_SIZE);
	// LEA (8,PC),A0; PEA (8,PC); LEA (A1),A2; PEA (A1); LEA (4,PC,D0.W),A3
	PUT(CODE, 0x41FA, 0x0008, 0x487A, 0x0008, 0x45D1, 0x4851, 0x47FB, 0x0004);
	END(CODE + 16);
	start(pc);
	wr32(R_D(0), 0);
	wr32(R_A(1), 0xCD000000u | DATA);
	uint64_t count = compiled_instructions();
	compare(0);
	check(compiled_instructions() == count + 5 && rd32(R_A(0)) == pc + 10 && rd32(R_A(2)) == (0xCD000000u | DATA),
		"addresses keep their top byte");

	// a store into the block that runs at such a pc: MOVE.W D0,(A0) makes MOVEQ #1,D2 a MOVEQ #5,D2
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x3080, 0x5283, 0x5284, 0x7401, 0x5285);
	END(CODE + 10);
	start(pc);
	wr32(R_D(0), 0x7405);
	wr32(R_A(0), CODE + 6);
	count = compiled_instructions();
	compare(0);
	check(rd32(R_D(2)) == 5 && compiled_instructions() > count, "the changed instruction ran");
	fresh("eager", 32);
}

static void move_directed(void)
{
	directed_24bit();
	directed_stale();
	directed_access_faults();
	directed_wrap(32);
	directed_addresses();
	directed_self_modifying();
	directed_store_across(32);
	directed_store_across(24);
	directed_store_low_end();
	directed_top_byte();
}

const struct family move_family = { "move", KINDS, move_sweep, move_random, NULL, move_directed };
