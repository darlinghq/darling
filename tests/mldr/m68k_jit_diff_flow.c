// Copyright (C) 2026 Darling contributors
//
// NOP, JMP, JSR, BSR, RTS, RTD, RTR, and BRA and Bcc with 32-bit displacements

#include "m68k_jit_diff.h"

#define RTS 0x4E75
#define RTD 0x4E74
#define RTR 0x4E77
#define JSR 0x4E80
#define JMP 0x4EC0
#define BSR 0x6100

static void stack_at(uint32_t a)
{
	wr32(R_A(7), a);
	wr32(REGS + 76, a);
}

// A control operand of JSR or JMP whose target is even and can be read, unless `odd` says otherwise. Returns whether it
// is compiled.
static int sweep_control(unsigned mode, unsigned reg)
{
	const int odd = !(rnd() % 8);
	for (int i = 0; i < 8; i++)
		wr32(R_D(i), rnd() % 32 * 2);
	for (int i = 0; i < 7; i++)
		wr32(R_A(i), DATA + rnd() % 64 * 2);
	stack_at(STACK - 0x100);
	const uint16_t disp = (uint16_t) (rnd() % 64 * 2 + odd);
	// an index is a data register, or the low word of an address register
	uint16_t brief = (uint16_t) ((rnd() & 0xF000) | (disp & 0xFF));
	if (!(brief & 0x8000))
		brief |= rnd() & 0x0E00;
	// now and then the full format, which is left to the interpreter
	const int full = !(rnd() % 8);
	brief |= full << 8;
	uint32_t end = CODE + 2;
	int compiled = !odd;
	switch (mode < 7 ? mode : 7 + reg)
	{
		case 2:
			if (odd)
				wr32(R_A(reg), rd32(R_A(reg)) + 1);
			if (odd && reg == 7)
				wr32(REGS + 76, rd32(R_A(7)));
			break;
		case 5: case 9: wr16(end, disp); end += 2; break;
		case 6: case 10: wr16(end, brief); end += 2; compiled = !odd && !full; break;
		case 7: wr16(end, (uint16_t) (0x2000 + disp)); end += 2; break;
		case 8: PUT(end, HI(CODE), (uint16_t) (LO(CODE) + 0x100 + disp)); end += 4; break;
		default: return 0;
	}
	for (uint32_t i = 0; i < 8; i += 2)
		wr16(end + i, ILLEGAL);
	return compiled;
}

static int flow_sweep(uint16_t op)
{
	if (op == NOP)
	{
		wr16(CODE + 2, ILLEGAL);
		return 1;
	}
	if (op == RTS || op == RTD || op == RTR)
	{
		stack_at(STACK - 0x100);
		wr32(STACK - 0x100 + (op == RTR ? 2 : 0), CODE + 0x100);
		if (op == RTR)
			wr16(STACK - 0x100, (uint16_t) rnd());
		if (op == RTD)
			wr16(CODE + 2, (uint16_t) rnd());
		return 1;
	}
	if ((op & 0xFF80) == JSR)
	{
		const unsigned mode = (op >> 3) & 7;
		const unsigned reg = op & 7;
		if (mode != 2 && mode != 5 && mode != 6 && !(mode == 7 && reg < 4))
			return -1;
		return sweep_control(mode, reg);
	}
	const int bsr = (op & 0xFF00) == BSR;
	if (!bsr && !(op >> 12 == 6 && (op & 0xFF) == 0xFF))
		return -1;
	uint32_t end = CODE + 2;
	// within the window, odd now and then
	uint32_t disp = (rnd() % 0x1000 - 0x800) & ~1u;
	disp |= !(rnd() & 7);
	if ((op & 0xFF) == 0)
	{
		wr16(end, (uint16_t) disp);
		end += 2;
	}
	else if ((op & 0xFF) == 0xFF)
	{
		PUT(end, HI(disp), LO(disp));
		end += 4;
	}
	else
		disp = op & 1;
	wr16(end, ILLEGAL);
	return !(disp & 1);
}

enum { K_RTS, K_RTD, K_RTR, K_BSR, K_JSR_ABS, K_JSR_AN, K_JSR_PC, K_JMP, K_BCC_L, K_NOP, KINDS };

// the shape that flow_random made at words[], which flow_place then aims
static int kind_of(const uint16_t* words)
{
	if (words[0] == NOP)
		return K_NOP;
	if (words[0] == 0x4879)
		return words[3] == RTS ? K_RTS : words[3] == RTD ? K_RTD : K_RTR;
	if ((words[0] & 0xF1FF) == 0x41F9)
		return K_JSR_AN;
	if ((words[0] & 0xFF00) == BSR)
		return K_BSR;
	if (words[0] == 0x4EB9)
		return K_JSR_ABS;
	if (words[0] == 0x4EBA || words[0] == 0x4EBB)
		return K_JSR_PC;
	if ((words[0] & 0xF000) == 0x6000)
		return K_BCC_L;
	return K_JMP;
}

static int flow_random(uint16_t* words)
{
	switch (rnd() % KINDS)
	{
		// PEA (target).L; RTS, RTD #d or MOVE.W #ccr,-(A7); RTR
		case K_RTS: words[0] = 0x4879; words[3] = RTS; return 4;
		case K_RTD: words[0] = 0x4879; words[3] = RTD; words[4] = (uint16_t) (rnd() % 8 * 2 - 4); return 5;
		case K_RTR: words[0] = 0x4879; words[3] = 0x3F3C; words[4] = (uint16_t) rnd(); words[5] = RTR; return 6;
		case K_BSR:
		{
			static const uint16_t forms[] = { BSR | 2, BSR, BSR | 0xFF };
			const int form = rnd() % 3;
			words[0] = forms[form];
			return 1 + form;
		}
		case K_JSR_ABS: words[0] = 0x4EB9; return 3;
		case K_JSR_AN:
		{
			// LEA (target).L,An; JSR or JMP (An)
			const int n = pointer_register();
			words[0] = (uint16_t) (0x41F9 | n << 9);
			words[3] = (uint16_t) ((rnd() & 1 ? JSR : JMP) | 0x10 | n);
			return 4;
		}
		case K_JSR_PC:
			// d16(PC), or (d8,PC,Dn.L) behind MOVEQ #0,Dn
			words[0] = rnd() & 1 ? 0x4EBA : 0x4EBB;
			words[2] = (uint16_t) (rnd() & 7);
			return words[0] == 0x4EBA ? 2 : 3;
		case K_JMP: words[0] = 0x4EF9; return 3;
		case K_NOP: words[0] = NOP; return 1;
		default:
		{
			const unsigned cc = rnd() % 15;
			words[0] = (uint16_t) (0x60FF | (cc ? cc + 1 : 0) << 8);
			return 3;
		}
	}
}

static void flow_place(uint16_t* words, int i, int n, const uint32_t* off)
{
	const int to = !(rnd() % 4) ? (int) (rnd() % (i + 1)) : i + 1 + (int) (rnd() % (n - i));
	const uint32_t target = CODE + off[to];
	const int32_t disp = (int32_t) off[to] - (int32_t) (off[i] + 2);
	switch (kind_of(words))
	{
		case K_NOP:
			break;
		case K_BSR:
			if (off[i + 1] - off[i] == 2)
				words[0] = (uint16_t) (BSR | (disp && disp >= -126 && disp <= 126 ? disp & 0xFF : 0xFE));
			else if (off[i + 1] - off[i] == 4)
				words[1] = (uint16_t) disp;
			else
			{
				words[1] = HI((uint32_t) disp);
				words[2] = LO((uint32_t) disp);
			}
			break;
		case K_BCC_L:
			words[1] = HI((uint32_t) disp);
			words[2] = LO((uint32_t) disp);
			break;
		case K_JSR_PC:
			if (words[0] == 0x4EBA)
				words[1] = (uint16_t) disp;
			else
			{
				// MOVEQ #0,Dn; JSR (d8,PC,Dn.L), and where the target is too far for d8, JSR d16(PC)
				const int32_t d8 = disp - 2;
				const unsigned reg = words[2];
				if (d8 >= -128 && d8 <= 127)
				{
					words[0] = (uint16_t) (0x7000 | reg << 9);
					words[1] = 0x4EBB;
					words[2] = (uint16_t) (reg << 12 | 0x800 | (d8 & 0xFF));
				}
				else
				{
					words[0] = NOP;
					words[1] = 0x4EBA;
					words[2] = (uint16_t) (disp - 2);
				}
			}
			break;
		default:
			words[1] = HI(target);
			words[2] = LO(target);
			break;
	}
}

// One of the instructions that go elsewhere, at CODE + 2, aimed at `target`, behind MOVE.L (A1)+,D2: that one leaves
// its address for a replay and must not run twice
enum { J_JSR, J_JMP, J_BSR_W, J_BSR_L, J_BRA_L, J_RTS, J_RTD, J_RTR, J_COUNT };

static void lay(int kind, uint32_t target)
{
	const uint32_t disp = target - (CODE + 4);
	PUT(CODE, 0x2419);
	switch (kind)
	{
		case J_JSR: PUT(CODE + 2, JSR | 0x10); break;   // (A0)
		case J_JMP: PUT(CODE + 2, JMP | 0x10); break;
		case J_BSR_W: PUT(CODE + 2, BSR, (uint16_t) disp); break;
		case J_BSR_L: PUT(CODE + 2, BSR | 0xFF, HI(disp), LO(disp)); break;
		case J_BRA_L: PUT(CODE + 2, 0x60FF, HI(disp), LO(disp)); break;
		case J_RTS: PUT(CODE + 2, RTS); break;
		case J_RTD: PUT(CODE + 2, RTD, 8); break;
		default: PUT(CODE + 2, RTR); break;
	}
}

// The registers for a case of `lay`, with A7 at `sp`; a return finds its target on the stack when `sp` is in the window
static void aim(int kind, uint32_t target, uint32_t sp)
{
	start(CODE);
	wr16(R_SR, 0x2000 | (rnd() & 0x1F));
	wr32(R_A(0), target);
	stack_at(sp);
	if (kind >= J_RTS && sp >= DATA && sp < STACK)
	{
		if (kind == J_RTR)
			wr16(sp, (uint16_t) rnd());
		wr32(sp + (kind == J_RTR ? 2 : 0), target);
	}
}

// Targets that are compiled or not, in the stubs, odd, and whose two words cannot be read
static void directed_targets(void)
{
	// a page with nothing mapped before it
	const uint32_t lone = base + 0x90000u;
	const uint32_t targets[] = { CODE + 0x100, 0x2000, STUBS, STUBS + 2 * 5, STUBS + 2 * (NSTUBS - 1), EDGE + page - 4,
		CODE + 0x101, base + 0xA0000u, EDGE + page - 2, EDGE + page, lone - 2 };
	if (!map_at(lone, page))
		return;
	for (int kind = 0; kind < J_COUNT; kind++)
		for (size_t t = 0; t < sizeof(targets) / sizeof(targets[0]); t++)
			for (uint32_t budget = 0; budget < 4; budget++)
			{
				// BSR.W does not reach all of them
				if (kind == J_BSR_W && targets[t] - (CODE + 4) + 0x8000 > 0xFFFF)
					continue;
				memcpy(at(base), pristine, GUEST_SIZE);
				lay(kind, targets[t]);
				END(CODE + 0x100);
				END(LOWMEM + 0x2000);
				wr16(EDGE + page - 4, ILLEGAL);
				wr16(EDGE + page - 2, NOP);
				aim(kind, targets[t], DATA + 0x100);
				const uint64_t count = compiled_instructions();
				compare(budget);
				// only the first six are readable and even; a static branch to an odd address is not compiled
				if (!budget)
					check(compiled_instructions() - count >= (t < 6 ? 2u : 1u), "a jump in compiled code");
				if (!budget && t == 3)
					check(M68K_EVENT_KIND(event) == M68K_EVENT_NATIVE, "a jump into the stubs");
				if (!budget && t >= 7)
					check(M68K_EVENT_KIND(event) == M68K_EVENT_FAULT, "a jump to an unreadable target");
			}
	munmap(at(lone), page);
}

// Stacks that fault, partly or wholly, are in low memory, or wrap; with a good target and with one that faults too
static void directed_stacks(void)
{
	// the stacks at the edge are outside the window: compared and put back with each case
	extra = EDGE;
	for (int kind = 0; kind < J_COUNT; kind++)
	{
		if (kind == J_JMP || kind == J_BRA_L)
			continue;
		uint32_t stacks[40];
		int n = 0;
		for (uint32_t k = 0; k <= 8; k++)
			stacks[n++] = EDGE + page - 4 + k;
		for (uint32_t k = 1; k <= 4; k++)
			stacks[n++] = EDGE + page - 4 - k;
		for (uint32_t k = 0; k <= 6; k++)
			stacks[n++] = 0xFFFD + k;
		stacks[n++] = 0x1000;
		stacks[n++] = 2;
		stacks[n++] = 0;
		stacks[n++] = base + 0xA0000u;
		stacks[n++] = DATA + 0x101;
		for (int s = 0; s < n; s++)
			for (int bad = 0; bad < 2; bad++)
			{
				const uint32_t target = bad ? base + 0xA0000u : CODE + 0x100;
				memcpy(at(base), pristine, GUEST_SIZE);
				memset(at(EDGE), 0x5A, page);
				lay(kind, target);
				END(CODE + 0x100);
				// the returns read their target from the stack, as far as it is there
				for (uint32_t k = 0; k < 16; k += 4)
					wr32(EDGE + page - 16 + k, target);
				wr32(LOWMEM + 0x1000, target);
				wr32(LOWMEM + 0x1002, target);
				aim(kind, target, stacks[s]);
				compare(0);
			}
	}
	extra = 0;
}

// ADDQ.L #1,D2, then words, from CODE, with A0 and A7 as given and code that ends the run at `a` and at `b`
static void one_case(const uint16_t* words, size_t n, uint32_t a0, uint32_t sp, uint32_t a, uint32_t b)
{
	for (uint32_t budget = 0; budget < 4; budget++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		PUT(CODE, 0x5282);
		put(CODE + 2, words, n);
		END(a);
		END(b);
		start(CODE);
		wr32(R_D(0), 8);
		wr32(R_A(0), a0);
		stack_at(sp);
		const uint64_t count = compiled_instructions();
		compare(budget);
		if (!budget)
			check(compiled_instructions() >= count + 2, "a call through A7 in compiled code");
	}
}

// The operand is read with A7 as it is before the push, which may then overwrite the target
static void directed_through_a7(void)
{
	const uint32_t sp = DATA + 0x200;
	static const uint16_t calls[][2] = {
		{ JSR | 0x17, NOP },           // JSR (A7)
		{ JMP | 0x17, NOP },           // JMP (A7)
		{ JSR | 0x2F, 8 },             // JSR 8(A7)
		{ JSR | 0x37, 0x0000 },        // JSR (0,A7,D0.W)
		{ JSR | 0x30, 0xF800 },        // JSR (0,A0,A7.L)
		{ JSR | 0x2F, 0xFFFC },        // JSR -4(A7): the push writes the target
		{ JSR | 0x2F, 0xFFFE },        // JSR -2(A7)
	};
	static const int32_t offsets[] = { 0, 0, 8, 8, 0, -4, -2 };
	for (size_t i = 0; i < 7; i++)
	{
		const uint32_t a0 = i == 4 ? CODE + 0x200 - sp : 0;
		one_case(calls[i], 2, a0, sp, i == 4 ? CODE + 0x200 : sp + offsets[i], sp + 0x40);
	}
	// RTD with a negative displacement
	static const uint16_t rtd[] = { RTD, 0xFFF8 };
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x5282);
	put(CODE + 2, rtd, 2);
	END(CODE + 0x100);
	start(CODE);
	stack_at(sp);
	wr32(sp, CODE + 0x100);
	compare(0);
	check(rd32(R_A(7)) == sp - 4, "RTD with a negative displacement");
}

// Pushes into the running block, into the block that is called, and over the words behind the call
static void directed_push_into_code(void)
{
	static const uint16_t self[] = { 0x5282, BSR | 0xFC };          // ADDQ.L #1,D2; BSR.B back to it
	static const uint16_t next[] = { 0x5282, BSR, 0x0006, NOP, NOP, 0x5283 };
	static const uint16_t jsr[] = { 0x5282, JSR | 0x10, 0x5283, 0x5284 };
	for (uint32_t sp = 0; sp <= 16; sp += 2)
	{
		for (uint32_t budget = 1; budget < 8; budget++)
		{
			const uint16_t* const programs[] = { self, next, jsr };
			const size_t lengths[] = { 2, 6, 4 };
			for (int p = 0; p < 3; p++)
			{
				memcpy(at(base), pristine, GUEST_SIZE);
				put(CODE, programs[p], lengths[p]);
				END(CODE + 2 * (uint32_t) lengths[p]);
				start(CODE);
				stack_at(CODE + sp);
				wr32(R_A(0), CODE + 4);
				for (int step = 0; step < 4; step++)
				{
					compare(budget);
					if (M68K_EVENT_KIND(event) != M68K_EVENT_POLL)
						break;
				}
			}
		}
	}
}

// BRA.L and BSR with each budget, around a loop that stays in its block for BRA.L
static void directed_budget_loop(void)
{
	static const uint16_t bra[] = { 0x5281, 0x60FF, 0xFFFF, 0xFFFC };   // ADDQ.L #1,D1; BRA.L back to it
	static const uint16_t bsr[] = { 0x5281, BSR, 0xFFFC };
	for (uint32_t budget = 1; budget < 12; budget++)
		for (int p = 0; p < 2; p++)
		{
			memcpy(at(base), pristine, GUEST_SIZE);
			put(CODE, p ? bsr : bra, p ? 3 : 4);
			start(CODE);
			const uint64_t count = compiled_instructions();
			compare(budget);
			check(budget == 1 || compiled_instructions() > count, "a loop by a jump ran in compiled code");
		}
}

// With 24 address bits, the high byte of a target and of the pc is kept in what is pushed and in the pc
static void directed_24bit(void)
{
	fresh("eager", 24);
	for (int kind = 0; kind < J_COUNT; kind++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		const uint32_t target = 0x55000000u | (CODE + 0x100);
		lay(kind, target);
		END(CODE + 0x100);
		aim(kind, target, DATA + 0x100);
		wr32(R_PC, 0x7F000000u | CODE);
		const uint64_t count = compiled_instructions();
		// stopped at the target, which shows as the pc
		compare(2);
		check(compiled_instructions() >= count + 2, "a jump with 24 address bits");
	}
	fresh("eager", 32);
}

// A DBF loop with a NOP in it stays in one compiled block
static void directed_nop_loop(void)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x7401, NOP, 0x51C8, 0xFFFA);   // MOVEQ #1,D2; NOP; DBF D0,back
	END(CODE + 8);
	start(CODE);
	wr32(R_D(0), 9);
	const uint64_t count = compiled_instructions();
	compare(0);
	check(compiled_instructions() == count + 30, "a loop with a NOP ran in compiled code");
}

static void flow_directed(void)
{
	directed_nop_loop();
	directed_targets();
	directed_stacks();
	directed_through_a7();
	directed_push_into_code();
	directed_budget_loop();
	directed_24bit();
}

const struct family flow_family = { "flow", KINDS, flow_sweep, flow_random, flow_place, flow_directed };
