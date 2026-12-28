// Copyright (C) 2026 Darling contributors
//
// MOVE, MOVEA, MOVEQ, LEA, PEA, CLR and TST

#include "m68k_jit_diff.h"

// MOVE of 1, 2 or 4 bytes from effective address (sm, sr) to (dm, dr)
uint16_t move_op(int size, int dm, int dr, int sm, int sr)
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
		PUT(CODE, 0xD150, 0x7401, 0x7601);   // ADD.W D0,(A0) over either of MOVEQ #1,D2; MOVEQ #1,D3
		END(CODE + 6);
		start(CODE);
		wr32(R_D(0), 1);
		wr32(R_A(0), CODE + off);
		compare(0);
	}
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

	// the clock: what is written to Ticks is read back, but for the ticks that pass
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x21C1, 0x016A, 0x2038, 0x016A);   // MOVE.L D1,($16A).W; MOVE.L ($16A).W,D0
	END(CODE + 8);
	start(CODE);
	wr32(R_D(1), 0x01020000);
	uint64_t count = compiled_instructions();
	m68k_run(jit, REGS, 0);
	check(compiled_instructions() == count + 2 && rd32(R_D(0)) - 0x01020000 < 60, "Ticks through compiled code");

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

void move_directed(void)
{
	directed_24bit();
	directed_stale();
	directed_wrap(32);
	directed_addresses();
}
