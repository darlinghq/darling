// Copyright (C) 2026 Darling contributors
//
// The JIT going from one block into the next: fixed cases, and random programs of several blocks

#include "m68k_jit_diff.h"

// blocks of the random programs and of most fixed cases are this far apart
#define APART 0x40
#define SECOND (CODE + APART)
#define THIRD (CODE + 2 * APART)

// BRA.W, Bcc.W, DBcc or BSR.W at pc to `to`; returns the address behind it
static uint32_t branch(uint32_t pc, uint16_t op, uint32_t to)
{
	wr16(pc, op);
	wr16(pc + 2, (uint16_t) (to - (pc + 2)));
	return pc + 4;
}

// Runs `pc` to its end on both, twice, so that the blocks are compiled and then entered from each other
static void linked(uint32_t pc)
{
	const uint64_t before = m68k_jit_links(jit);
	for (int run = 0; run < 2; run++)
	{
		start(pc);
		wr32(R_D(0), 3);
		compare(0);
	}
	check(m68k_jit_links(jit) > before, "a block was entered from the block before it");
}

// Three blocks in a ring, with every budget
static void directed_budgets(void)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x5281, 0x5281);              // ADDQ.L #1,D1, twice
	branch(CODE + 4, 0x6000, SECOND);
	PUT(SECOND, 0x5282, 0x5282, 0x5282);    // ADDQ.L #1,D2
	branch(SECOND + 6, 0x6000, THIRD);
	PUT(THIRD, 0x5283);                     // ADDQ.L #1,D3
	END(branch(THIRD + 2, 0x51C8, CODE));   // DBF D0
	linked(CODE);
	for (uint32_t budget = 1; budget < 40; budget++)
	{
		start(CODE);
		wr32(R_D(0), 3);
		compare(budget);
	}
}

// The second block is changed by the host, and by a store of the first one
static void directed_changed_successor(void)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x5281);
	branch(CODE + 2, 0x6000, SECOND);
	PUT(SECOND, 0x5282);
	END(SECOND + 2);
	linked(CODE);
	wr16(SECOND, 0x5482);                   // ADDQ.L #2,D2
	start(CODE);
	compare(0);

	PUT(CODE, 0x33C4, HI(SECOND), LO(SECOND));   // MOVE.W D4,(SECOND).L
	branch(CODE + 6, 0x6000, SECOND);
	for (uint32_t run = 0; run < 6; run++)
	{
		start(CODE);
		wr32(R_D(4), run < 3 ? 0x5482 : 0x5082 | run << 9);
		compare(0);
	}
}

// The second block's page goes away behind its first instructions: the block before it has run once. With the threshold of
// "1" the dropped block is not compiled again at once, so that the fault behind it is the interpreter's alone.
static void directed_dropped_successor(const char* mode)
{
	const uint32_t end = EDGE + page, next = end - 6;
	// past the visits that a block needs under either mode
	const int gone = 40;
	fresh(mode, 32);
	if (!map_at(end, page))
		return;
	for (int run = 0; run <= gone; run++)
	{
		if (run == gone)
			munmap(at(end), page);
		memcpy(at(base), pristine, GUEST_SIZE);
		PUT(CODE, 0x5281, JMPL, HI(next), LO(next));
		PUT(next, 0x5281, 0x5281, 0x5281);
		if (run < gone)
			END(end);
		start(CODE);
		wr32(R_D(1), 0);
		const uint64_t links = m68k_jit_links(jit);
		compare(0);
		// without the page, the fetch behind the second ADDQ of the block faults and leaves it undone
		check(rd32(R_D(1)) == (run < gone ? 4u : 2u), "each ADDQ ran once");
		check(run != gone - 1 || m68k_jit_links(jit) > links, "the block across the pages was entered from the one before");
	}
	fresh("eager", 32);
}

// The same where the program leaves the page again and goes on: the budget has lost what ran before the dropped block
static void directed_dropped_budget(void)
{
	const uint32_t end = EDGE + page, next = end - 8;
	for (uint32_t budget = 4; budget < 12; budget++)
	{
		// a new context, so that both blocks are compiled up to their ends
		fresh("eager", 32);
		if (!map_at(end, page))
			return;
		for (int run = 0; run < 3; run++)
		{
			if (run == 2)
				munmap(at(end), page);
			memcpy(at(base), pristine, GUEST_SIZE);
			PUT(CODE, 0x5281, JMPL, HI(next), LO(next));
			// ADDQ.L #1,D1; JMP to the third block, whose words end at the page's end
			PUT(next, 0x5281, JMPL, HI(THIRD), LO(THIRD));
			for (uint32_t i = 0; i < 16; i += 2)
				wr16(THIRD + i, 0x5281);
			END(THIRD + 16);
			start(CODE);
			compare(run < 2 ? 0 : budget);
		}
	}
	fresh("eager", 32);
}

// MOVE to SR turns trace on: the block behind it, which is compiled, is the interpreter's
static void directed_traced_successor(void)
{
	static const uint16_t values[] = { 0x2000, 0x6000, 0xA000 };
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x46C4, 0x5281);              // MOVE D4,SR; ADDQ.L #1,D1
	branch(CODE + 4, 0x6000, SECOND);
	PUT(SECOND, 0x5282);
	END(SECOND + 2);
	// the block behind the MOVE is compiled on its own before
	linked(CODE + 2);
	for (size_t i = 0; i < 3; i++)
	{
		start(CODE);
		wr32(R_D(4), values[i]);
		compare(0);
	}
}

// Blocks dropped by a change of the address bits are not entered, though their code is still there
static void directed_flushed_successor(void)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x5281);
	branch(CODE + 2, 0x6000, SECOND);
	PUT(SECOND, 0x5282);
	END(SECOND + 2);
	linked(CODE);
	for (uint32_t bits = 24; bits <= 32; bits += 8)
	{
		m68k_set_address_bits(interp, bits);
		m68k_set_address_bits(jit, bits);
	}
	wr16(SECOND, 0x5482);
	start(CODE);
	compare(0);
}

// With 24 address bits, a successor whose address has a high byte: its block is its own, not the one of the address
// without it, and its source is read under the mask
static void directed_24bit_successor(void)
{
	const uint32_t high = 0x55000000u | SECOND;
	fresh("eager", 24);
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x5281, 0x4ED0);              // ADDQ.L #1,D1; JMP (A0)
	PUT(SECOND, 0x5282);
	END(SECOND + 2);
	start(SECOND);
	compare(0);
	const uint64_t links = m68k_jit_links(jit);
	for (int run = 0; run < 2; run++)
	{
		start(CODE);
		wr32(R_A(0), high);
		compare(0);
		check(m68k_jit_links(jit) == links + run, "only the block of the address with the high byte is entered");
	}
	fresh("eager", 32);
}

// A slot of the table that another address has taken, and that is not translated for it yet, holds the old code
static void directed_rekeyed_successor(void)
{
	// the same place in a table of up to 16384 blocks
	const uint32_t other = SECOND - 0x8000;
	fresh("1", 32);
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x5281, 0x4ED0);              // ADDQ.L #1,D1; JMP (A0)
	PUT(SECOND, 0x5282);
	END(SECOND + 2);
	PUT(other, 0x5483);                     // ADDQ.L #2,D3
	END(other + 2);
	// past the visits that a block needs
	for (int run = 0; run < 40; run++)
	{
		start(CODE);
		wr32(R_A(0), SECOND);
		compare(0);
	}
	start(other);
	compare(0);
	start(CODE);
	wr32(R_A(0), other);
	compare(0);
	fresh("eager", 32);
}

// The second block leaves its first instruction to the interpreter, and then faults in it
static void directed_successor_not_run(void)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x5281);
	branch(CODE + 2, 0x6000, SECOND);
	PUT(SECOND, 0x4ED0);                    // JMP (A0)
	END(THIRD);
	for (int run = 0; run < 3; run++)
	{
		start(CODE);
		wr32(R_A(0), run < 2 ? THIRD : THIRD + 1);
		compare(0);
	}
}

static void directed_fault_in_successor(void)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x5281);
	branch(CODE + 2, 0x6000, SECOND);
	PUT(SECOND, 0x5282, 0x2610);            // ADDQ.L #1,D2; MOVE.L (A0),D3
	END(SECOND + 4);
	const uint64_t links = m68k_jit_links(jit);
	for (int run = 0; run < 3; run++)
	{
		start(CODE);
		wr32(R_A(0), run < 2 ? DATA : base + 0xA0000u);
		compare(0);
	}
	check(M68K_EVENT_KIND(event) == M68K_EVENT_FAULT && m68k_jit_links(jit) >= links + 2, "a fault in an entered block");
}

// Blocks a multiple of 8 KB apart, and more blocks than 8 KB hold, are each compiled once and stay
static void directed_far_apart(void)
{
	const uint32_t region = base + 0x100000u, size = 0x10000u;
	if (!map_at(region, size))
		return;
	memcpy(at(base), pristine, GUEST_SIZE);
	for (uint32_t i = 0; i < size; i += 2)
		wr16(region + i, ILLEGAL);
	// two blocks that are each other's successor
	PUT(region, 0x5281);                                    // ADDQ.L #1,D1
	branch(region + 2, 0x6000, region + 0x2000);
	PUT(region + 0x2000, 0x5282);                           // ADDQ.L #1,D2
	END(branch(region + 0x2002, 0x51C8, region));           // DBF D0
	// with the threshold of "1", a block that another one pushes out is never compiled
	fresh("1", 32);
	start(region);
	wr32(R_D(0), 99);
	compare(0);
	uint64_t blocks = 0, instructions = 0;
	m68k_jit_stats(jit, &blocks, &instructions);
	check(blocks >= 2 && blocks <= 4 && instructions > 200, "blocks 8 KB apart are both compiled");
	// 2400 blocks in a row, 29 KB, run through 40 times
	uint32_t a = region;
	for (int i = 0; i < 2400; i++)
	{
		PUT(a, 0x5281, 0x5282, 0x5283, 0x5284);             // ADDQ.L #1,D1 to D4
		a = branch(a + 8, 0x6000, a + 12);
	}
	PUT(a, 0x5385);                                         // SUBQ.L #1,D5
	a = branch(a + 2, 0x6700 /* BEQ.W */, a + 12);
	PUT(a, JMPL, HI(region), LO(region));
	END(a + 6);
	fresh("1", 32);
	start(region);
	wr32(R_D(5), 40);
	compare(0);
	m68k_jit_stats(jit, &blocks, &instructions);
	check(blocks >= 2400 && blocks < 2420, "each of 2400 blocks in a row is compiled once");
	check(instructions > 2400 * 5 * 20, "and then runs compiled");
	munmap(at(region), size);
	fresh("eager", 32);
}

void chain_directed(void)
{
	directed_far_apart();
	directed_budgets();
	directed_changed_successor();
	directed_dropped_successor("eager");
	directed_dropped_successor("1");
	directed_dropped_budget();
	directed_traced_successor();
	directed_flushed_successor();
	directed_24bit_successor();
	directed_rekeyed_successor();
	directed_successor_not_run();
	directed_fault_in_successor();
}

// ADDQ.L, SUBQ.L, MOVEQ or NOP on D0 to D6
static uint16_t plain(void)
{
	const uint32_t r = rnd();
	switch (r % 4)
	{
		case 0: return (uint16_t) (0x5080 | (r >> 4 & 7) << 9 | (r >> 8) % 6);
		case 1: return (uint16_t) (0x5180 | (r >> 4 & 7) << 9 | (r >> 8) % 6);
		case 2: return (uint16_t) (0x7C00 | (r >> 4 & 0xFF));
		default: return NOP;
	}
}

#define BLOCKS 10

// Blocks APART from each other that branch, loop, call and jump to each other, and store instructions into each other
static void program(void)
{
	const int n = 3 + (int) (rnd() % (BLOCKS - 2));
	// the last blocks return
	const int inner = n - 1 - (int) (rnd() % 2);
	uint32_t plains[BLOCKS * 8], stores[BLOCKS * 8];
	int nplain = 0, nstore = 0;
	for (int b = 0; b < n; b++)
	{
		uint32_t pc = CODE + APART * b;
		for (int i = 1 + (int) (rnd() % 4); i > 0; i--)
		{
			const uint32_t r = rnd() % 16;
			if (r < 4)
			{
				// MOVE.W #,(abs.l), whose address is filled in below
				PUT(pc, 0x33FC, plain());
				stores[nstore++] = pc + 4;
				pc += 8;
			}
			else if (r == 4)
			{
				// MOVE #,SR, now and then with a trace bit
				const uint32_t t = rnd() % 8;
				PUT(pc, 0x46FC, (uint16_t) (0x2000 | (rnd() & 0x1F) | (t == 0 ? 0x4000 : t == 1 ? 0x8000 : 0)));
				pc += 4;
			}
			else
			{
				plains[nplain++] = pc;
				wr16(pc, plain());
				pc += 2;
			}
		}
		const uint32_t to = CODE + APART * (rnd() % inner), other = CODE + APART * (rnd() % inner);
		if (b >= inner)
		{
			wr16(pc, 0x4E75);   // RTS
			continue;
		}
		switch (rnd() % 8)
		{
			case 0: case 1: branch(pc, 0x6000, to); break;
			case 2: branch(branch(pc, (uint16_t) (0x6200 + 0x100 * (rnd() % 14)), to), 0x6000, other); break;
			case 3: case 4: branch(branch(pc, (uint16_t) (0x51C8 | rnd() % 6), to), 0x6000, other); break;
			case 5: branch(branch(pc, 0x6100, CODE + APART * (inner + rnd() % (n - inner))), 0x6000, other); break;
			case 6: PUT(pc, JMPL, HI(to), LO(to)); break;
			default: END(pc); break;
		}
	}
	for (int i = 0; i < nstore; i++)
	{
		const uint32_t a = nplain ? plains[rnd() % nplain] : DATA;
		wr16(stores[i], HI(a));
		wr16(stores[i] + 2, LO(a));
	}
}

void chain_blocks(long count)
{
	static uint8_t snapshot[GUEST_SIZE];
	long runs = 0, stale = 0;
	setenv("DARLING_M68K_JIT", "0", 1);
	m68k_ctx* const scout = m68k_create(M68K_MODEL_68030, LOWMEM, STUBS, NSTUBS);
	for (long c = 0; c < count; c++)
	{
		reseed(c);
		memcpy(at(base), pristine, GUEST_SIZE);
		program();
		random_regs(CODE, 0);
		wr16(R_SR, 0x2000 | (rnd() & 0x1F));
		for (int i = 0; i < 6; i++)
			wr32(R_D(i), (rnd() & 0xFFFF0000u) | rnd() % 6);
		// every eighth program runs from its start with every budget up to 80
		if (c % 8 == 0 && !runs_stale(scout, 80))
		{
			memcpy(snapshot, at(base), GUEST_SIZE);
			for (uint32_t budget = 1; budget <= 80; budget++)
			{
				memcpy(at(base), snapshot, GUEST_SIZE);
				compare(budget);
				runs++;
			}
			memcpy(at(base), snapshot, GUEST_SIZE);
		}
		for (int step = 0; step < 6; step++)
		{
			const uint32_t budget = rnd() & 1 ? 1 + rnd() % 16 : 1 + rnd() % 400;
			if (runs_stale(scout, budget))
			{
				stale++;
				break;
			}
			compare(budget);
			runs++;
			if (M68K_EVENT_KIND(event) != M68K_EVENT_POLL)
				break;
		}
	}
	m68k_destroy(scout);
	const uint64_t links = m68k_jit_links(jit);
	check(links > (uint64_t) count, "the programs' blocks were entered from each other");
	printf("chain: %ld programs, %ld runs, %ld stopped for a store into the fetched words, %llu links\n", count, runs, stale,
		(unsigned long long) links);
}
