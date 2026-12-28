// Copyright (C) 2026 Darling contributors
//
// MOVEP, LINK and UNLK

#include "m68k_jit_diff.h"
#include <pthread.h>
#include <time.h>

static int multi_sweep(uint16_t op)
{
	const int reg = op & 7;
	uint16_t words[4];
	int n = 0, compiled = 1;
	if ((op & 0xF138) == 0x0108)
		words[n++] = (uint16_t) (rnd() % 0x200 - 0x100);
	else if ((op & 0xFFF8) == 0x4E50 || (op & 0xFFF8) == 0x4808)
	{
		if ((op & 0xFFF8) == 0x4808)
			words[n++] = rnd() & 1 ? 0 : 0xFFFF;
		words[n] = (uint16_t) (words[0] == 0xFFFF && n ? 0xFF00 | (rnd() & 0xFF) : rnd() & 0xFF);
		n++;
		compiled = reg != 7;
	}
	else if ((op & 0xFFF8) != 0x4E58)
		return -1;
	put(CODE + 2, words, n);
	for (uint32_t i = 0; i < 12; i += 2)
		wr16(CODE + 2 + 2 * n + i, i ? word() : ILLEGAL);
	return compiled;
}

static int multi_random(uint16_t* words)
{
	const int reg = 3 + rnd() % 4;
	switch (rnd() % 8)
	{
		case 0:
			words[0] = (uint16_t) (0x0108 | (rnd() & 7) << 9 | (rnd() & 3) << 6 | pointer_register());
			words[1] = (uint16_t) (rnd() % 0x200 - 0x100);
			return 2;
		case 1:
		{
			int n = 2;
			words[0] = (uint16_t) (0x4E50 | reg);
			words[1] = (uint16_t) -(int) (rnd() % 0x80);
			words[n++] = (uint16_t) (0x4E58 | reg);
			return n;
		}
		case 2:
			words[0] = (uint16_t) (0x4808 | reg);
			words[1] = 0xFFFF;
			words[2] = (uint16_t) (0xFF00 | (rnd() & 0xFF));
			return 3;
		default:
			words[0] = (uint16_t) (0x4E58 | (rnd() & 7 ? reg : 7));
			return 1;
	}
}

// One instruction between two others, with every address register at `a` and random data registers. `declined`: whether
// the instruction must be left to the interpreter; a fault leaves it there too.
static void one(const uint16_t* words, size_t n, uint32_t a, int declined)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	if (extra)
		memset(at(extra), 0x5A, page);
	PUT(CODE, 0x5282);                 // ADDQ.L #1,D2
	put(CODE + 2, words, n);
	PUT(CODE + 2 + 2 * (uint32_t) n, 0x5283);   // ADDQ.L #1,D3
	END(CODE + 4 + 2 * (uint32_t) n);
	start(CODE);
	wr16(R_SR, 0x2000 | (rnd() & 0x1F));
	for (int i = 0; i < 8; i++)
	{
		wr32(R_A(i), a);
		// small, to index with
		wr32(R_D(i), rnd() & 1 ? rnd() % 64 : rnd());
	}
	const uint64_t count = compiled_instructions();
	compare(0);
	// after an instruction that is left to the interpreter, the one behind it starts a block of its own
	check(compiled_instructions() - count == (M68K_EVENT_KIND(event) == M68K_EVENT_FAULT ? 1 : declined ? 2 : 3),
		"the instruction ran in compiled code, or was left to the interpreter");
}

// The instructions around both ends of a page with nothing mapped on either side, and across page boundaries
// inside the window
static void directed_faults(void)
{
	const uint32_t lone = base + 0x80000u;
	if (!map_at(lone, page))
		return;
	extra = lone;
	uint32_t places[320];
	size_t nplaces = 0;
	for (int d = -70; d <= 70; d += 1 + (d > -6 && d < 6 ? 0 : 3))
	{
		places[nplaces++] = lone + d;
		places[nplaces++] = lone + page + d;
		places[nplaces++] = DATA + 0x1000 + d;
		places[nplaces++] = DATA + 0x4000 + d;
	}
	for (size_t i = 0; i < nplaces; i++)
	{
		for (int opmode = 0; opmode < 4; opmode++)
		{
			const uint16_t words[] = { (uint16_t) (0x0308 | opmode << 6), 0x0002 };
			one(words, 2, places[i] - 2, 0);
		}
		const uint16_t link[] = { 0x4E50, 0xFFF0 };
		one(link, 2, places[i], 0);
		const uint16_t unlk = 0x4E5D;   // UNLK A5
		one(&unlk, 1, places[i], 0);
		const uint16_t unlk7 = 0x4E5F;
		one(&unlk7, 1, places[i], 0);
		const uint16_t link7[] = { 0x4E57, 0xFFF0 };
		one(link7, 2, places[i], 1);
	}
	extra = 0;
	munmap(at(lone), page);
}

// A fault behind an instruction that must not run again: the instruction that faults is the one that is replayed
static void directed_replay(void)
{
	static const uint16_t faulting[][2] = {
		{ 0x0189, 0x0000 },   // MOVEP.W D0,(0,A1)
		{ 0x4E55, 0xFFFC },   // LINK A5,#-4
		{ 0x4E5D, NOP },      // UNLK A5
	};
	const uint32_t nowhere = base + 0x80000u;
	for (size_t i = 0; i < sizeof(faulting) / sizeof(faulting[0]); i++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		PUT(CODE, 0x2218);   // MOVE.L (A0)+,D1
		put(CODE + 2, faulting[i], 2);
		END(CODE + 6);
		start(CODE);
		wr32(R_A(0), DATA);
		wr32(R_A(1), nowhere);
		wr32(R_A(5), nowhere);
		wr32(R_A(7), nowhere + 8);
		const uint64_t count = compiled_instructions();
		compare(0);
		check(M68K_EVENT_KIND(event) == M68K_EVENT_FAULT && compiled_instructions() == count + 1, "the fault's replay");
	}
}

// A range that is partly read-only: nothing of it may be written
static void directed_read_only(void)
{
	const uint32_t two = base + 0x80000u;
	if (!map_at(two, 2 * page))
		return;
	for (int high = 0; high < 2; high++)
	{
		const uint32_t shut = two + high * page;
		memset(at(two), 0x5A, 2 * page);
		check(!mprotect(at(shut), page, PROT_READ), "a read-only page");
		// the page that both runs write, and compare
		extra = two + !high * page;
		for (int d = -68; d <= 4; d++)
		{
			const uint32_t a = two + page + d;
			const uint16_t words[] = { 0x01C8, 0x0000 };   // MOVEP.L D0,(0,A0)
			one(words, 2, a + (d & 1 ? 56 : 62), 0);
			const uint16_t link[] = { 0x4E50, 0xFFF0 };   // LINK A0,#-16
			one(link, 2, a, 0);
			for (uint32_t k = 0; k < page; k++)
				if (at(shut)[k] != 0x5A)
				{
					check(0, "the read-only page was written");
					break;
				}
		}
		extra = 0;
		check(!mprotect(at(shut), page, PROT_READ | PROT_WRITE), "a writable page");
	}
	munmap(at(two), 2 * page);
}

// Low memory, its end and the top of the address space are the interpreter's
static void directed_boundaries(uint32_t bits)
{
	const uint32_t last = (bits == 24 ? 0x1000000u : 0u) - page;
	if (!map_at(0x10000, page) || !map_at(last, page))
		return;
	for (int e = 0; e < 2; e++)
		for (int load = 0; load < 2; load++)
			for (int size = 2; size <= 4; size += 2)
				for (int d = -68; d <= 4; d++)
				{
					extra = e ? last : 0x10000;
					const uint32_t a = e ? last + page + d : 0x10000 + d;
					const uint16_t movep[] = { (uint16_t) (0x0108 | (!load) << 7 | (size == 4) << 6), 0x0000 };
					one(movep, 2, a, e ? d + 2 * size - 1 > 0 : d < 0);
				}
	extra = 0;
	munmap(at(0x10000), page);
	munmap(at(last), page);
}

// Runs `words` at CODE with the address registers as given; every data register holds `value`
static void into_code(const uint16_t* words, size_t n, const uint32_t a[8], uint32_t value)
{
	for (uint32_t budget = 0; budget < 6; budget++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		put(CODE, words, n);
		END(CODE + 2 * (uint32_t) n);
		start(CODE);
		for (int i = 0; i < 8; i++)
		{
			wr32(R_D(i), value);
			wr32(R_A(i), a[i]);
		}
		const uint64_t count = compiled_instructions();
		run_all(budget);
		check(budget || compiled_instructions() > count, "the storing block ran compiled");
	}
}

// Stores that touch the running block: the instructions that they change are those that run
static void directed_into_code(void)
{
	// the store, then MOVEQ #1,D1 to D7 of which the store can change any
	uint16_t words[16] = { 0, 0, 0x7201, 0x7401, 0x7601, 0x7801, 0x7A01, 0x7C01, 0x7E01, 0x7201, 0x7401, 0x7601, 0x7801,
		0x7A01, 0x7C01, 0x7E01 };
	const uint32_t changed = 0x7E057205u;   // MOVEQ #5,D1 twice over, as two words
	uint32_t a[8] = { 0, DATA, DATA, DATA, DATA, DATA, DATA, STACK };
	// MOVEP writes every other byte: the immediate of a MOVEQ
	for (uint32_t to = CODE + 9; to <= CODE + 15; to += 2)
	{
		const uint16_t movep[] = { 0x01C8, 0x0000 };   // MOVEP.L D0,(0,A0)
		words[0] = movep[0];
		words[1] = movep[1];
		a[0] = to - 6;
		into_code(words, 16, a, 0x09090909);
		a[0] = to;
		into_code(words, 16, a, 0x09090909);
	}
	// LINK with A7 in the code pushes A1 there: LINK A1,#-2; ADDQ.L #1,D2
	uint16_t link[16];
	memcpy(link, words, sizeof(link));
	link[0] = 0x4E51;
	link[1] = 0xFFFE;
	for (uint32_t to = CODE + 8; to <= CODE + 16; to += 2)
	{
		a[1] = changed;
		a[7] = to + 4;
		into_code(link, 16, a, 0);
	}
}

// A store that changes the block's first byte only, from below it; the loop comes back to that byte
static void low_end(uint16_t store, uint16_t ext, uint32_t a0, uint32_t a7)
{
	const uint32_t pc = CODE + 0x100;
	memcpy(at(base), pristine, GUEST_SIZE);
	// MOVEQ #1,D1, which the store makes MOVEQ #1,D4; the store; ADDQ.L #1,D3; DBF D2 back
	PUT(pc, 0x7201, store, ext, 0x5283, 0x51CA, 0xFFF6);
	END(pc + 12);
	start(pc);
	wr32(R_D(0), 0x4E714E78);
	wr32(R_D(2), 1);
	wr32(R_D(4), 0);
	wr32(R_A(0), a0);
	wr32(R_A(1), 0x4E714E78);
	wr32(R_A(7), a7);
	const uint64_t count = compiled_instructions();
	compare(0);
	check(rd32(R_D(4)) == 1 && compiled_instructions() > count, "the changed instruction ran");
}

static void directed_low_end(void)
{
	const uint32_t pc = CODE + 0x100;
	// LINK A1,#4 pushes A1 there, and leaves A7 where it was
	low_end(0x4E51, 0x0004, DATA, pc + 1);
}

// Another thread writes a byte between those of MOVEP, which stays as it wrote it
static volatile int stop;
static volatile uint32_t tries, lost;

static void* writer(void* byte)
{
	volatile uint8_t* const lane = byte;
	for (uint8_t v = 0; !stop; tries++)
	{
		*lane = ++v;
		for (int i = 0; i < 20; i++)
			__asm__ volatile("" ::: "memory");
		if (*lane != v)
			lost++;
	}
	return NULL;
}

static void one_lane(uint32_t byte)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x01C8, 0x0000, 0x51CF, 0xFFFA);   // MOVEP.L D0,(0,A0); DBF D7
	END(CODE + 8);
	start(CODE);
	wr32(R_A(0), DATA);
	stop = 0;
	tries = lost = 0;
	pthread_t thread;
	if (pthread_create(&thread, NULL, writer, at(DATA + byte)))
	{
		check(0, "a second thread");
		return;
	}
	const uint64_t count = compiled_instructions();
	const time_t end = time(NULL) + 2;
	// until the writer has had its share of chances, for at most 2 s where it gets no processor of its own
	while (!lost && tries < 500000 && time(NULL) <= end)
	{
		wr32(R_D(7), 0xFFFF);
		wr32(R_PC, CODE);
		m68k_run(jit, REGS, 0);
	}
	stop = 1;
	pthread_join(thread, NULL);
	check(compiled_instructions() > count, "MOVEP ran compiled beside the writer");
	check(!lost, "MOVEP wrote a byte between its own");
}

static void directed_lanes(void)
{
	one_lane(1);
	// next to the last byte of MOVEP.L
	one_lane(5);
}



static void multi_directed(void)
{
	directed_faults();
	directed_replay();
	directed_read_only();
	directed_boundaries(32);
	fresh("eager", 24);
	directed_boundaries(24);
	// a top byte stays in what LINK leaves in both registers
	static const uint16_t link[] = { 0x4E50, 0xFFF0 };
	one(link, 2, 0xAB000000u | (DATA + 0x200), 0);
	fresh("eager", 32);
	directed_into_code();
	directed_low_end();
	directed_lanes();
}

const struct family multi_family = { "multi", 4, multi_sweep, multi_random, NULL, multi_directed };
