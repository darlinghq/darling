// Copyright (C) 2026 Darling contributors
//
// JMP, JSR, BSR, RTS, RTD, RTR, and BRA and Bcc with 32-bit displacements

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

enum { K_RTS, K_RTD, K_RTR, K_BSR, K_JSR_ABS, K_JSR_AN, K_JSR_PC, K_JMP, K_BCC_L, KINDS };

// the shape that flow_random made at words[], which flow_place then aims
static int kind_of(const uint16_t* words)
{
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

// ADDQ.L #1,D2; RTS to targets that are compiled or not: the return is left to the interpreter for an odd one, and faults
// for one whose two words cannot be read, the first or the second
static void flow_directed(void)
{
	// a page with nothing mapped before it
	const uint32_t lone = base + 0x90000u;
	const uint32_t targets[] = { CODE + 0x100, 0x2000, CODE + 0x101, base + 0xA0000u, EDGE + page - 2, lone - 2 };
	const uint64_t done[] = { 2, 2, 1, 1, 1, 1 };
	if (!map_at(lone, page))
		return;
	for (size_t t = 0; t < 6; t++)
		for (uint32_t budget = 0; budget < 4; budget++)
		{
			memcpy(at(base), pristine, GUEST_SIZE);
			PUT(CODE, 0x5282, RTS);
			END(CODE + 0x100);
			END(LOWMEM + 0x2000);
			start(CODE);
			stack_at(DATA + 0x100);
			wr32(DATA + 0x100, targets[t]);
			const uint64_t count = compiled_instructions();
			compare(budget);
			check(budget == 1 || compiled_instructions() == count + done[t], "RTS in compiled code");
		}
	munmap(at(lone), page);
}

const struct family flow_family = { "flow", KINDS, flow_sweep, flow_random, flow_place, flow_directed };
