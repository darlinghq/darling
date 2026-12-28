// Copyright (C) 2026 Darling contributors
//
// The JIT going from one block into the next

#include "m68k_jit_diff.h"

// the blocks of most cases are this far apart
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

void chain_directed(void)
{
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
