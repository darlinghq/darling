// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
//
// QUIRK: the POWER instructions of the PowerPC 601 are carried out for a program that runs on a processor without them.
// The 601 has the MQ register (SPR 0) and instructions of the POWER architecture (mul, div, divs, doz, abs, nabs, ...) that later
// PowerPC processors dropped (Apple Technote PT38, "PowerPC 601 vs. 603/604" differences; PowerPC 601 RISC Microprocessor User's
// Manual, "POWER instructions", gives the semantics). Not documented: that the system carries them out when a program executes
// one on a 603 or 604. Evidence: INFERENCE only (tier 5, needs maintainer approval): programs built for the first Power
// Macintoshes use these instructions (a 64-bit multiply-divide helper with MQ and div) and ran on every later Power Macintosh,
// which cannot be if the instruction were a fatal illegal instruction there; no Apple source for the mechanism was found. Kept to
// the instructions whose semantics are certain: mfspr/mtspr of MQ, mul, div, divs, doz, abs, nabs (OE and Rc forms). A result that
// the manual leaves undefined (a divide by zero, or a quotient that does not fit) is 0, with MQ unchanged. Other POWER instructions
// (the MQ shifts, rlmi, maskg, clcs, ...) still get the illegal instruction.
// Test: tests/mldr/ppc_power.c
#include <stdint.h>
#include <stdbool.h>

#include "../emu_bridge.h"
#include "emu_ppc.h"
#include "emu_ppc_backend.h"

// The MQ register of the guest thread (the guest's threads run on host threads of their own)
static _Thread_local uint32_t g_mq;

static uint32_t load32(const uint8_t* p)
{
	return ((uint32_t) p[0] << 24) | ((uint32_t) p[1] << 16) | ((uint32_t) p[2] << 8) | p[3];
}

// CR0 for a result: LT, GT, EQ and the summary overflow bit of XER
static void set_cr0(struct emu_ppc_cpu* cpu, uint32_t result)
{
	uint32_t bits = (int32_t) result < 0 ? 8 : (result ? 4 : 2);

	if (cpu->xer & 0x80000000u)
		bits |= 1;
	cpu->cr = (cpu->cr & 0x0fffffffu) | (bits << 28);
}

enum emu_ppc_power_result emu_ppc_emulate_power(struct emu_ppc_cpu* cpu)
{
	uint8_t raw[4];

	if (emu_copy_from_guest(raw, (const void*) (uintptr_t) cpu->pc, sizeof(raw)) != 0)
		return EMU_PPC_POWER_NOT_EMULATED;

	const uint32_t inst = load32(raw);

	if ((inst >> 26) != 31)
		return EMU_PPC_POWER_NOT_EMULATED;

	const unsigned rd = (inst >> 21) & 31, ra = (inst >> 16) & 31, rb = (inst >> 11) & 31;
	const bool rc = inst & 1, oe = inst & 0x400;
	const uint32_t xo10 = (inst >> 1) & 0x3ff;
	const int32_t a = (int32_t) cpu->gpr[ra], b = (int32_t) cpu->gpr[rb];
	uint32_t result;

	// mfspr and mtspr of the MQ register
	if (xo10 == 339 || xo10 == 467)
	{
		if (((inst >> 11) & 0x3ff) != 0 || rc)
			return EMU_PPC_POWER_NOT_EMULATED;
		if (xo10 == 339)
			cpu->gpr[rd] = g_mq;
		else
			g_mq = cpu->gpr[rd];
		cpu->pc += 4;
		return EMU_PPC_POWER_DONE;
	}
	bool overflow = false;

	switch (xo10 & 0x1ff)
	{
		case 107:  // mul: rD gets the high word of the signed 64-bit product, MQ the low word
		{
			const int64_t product = (int64_t) a * (int64_t) b;

			g_mq = (uint32_t) product;
			result = (uint32_t) (product >> 32);
			overflow = product != (int64_t) (int32_t) product;
			break;
		}
		case 331:  // div: (rA : MQ) / rB, quotient in rD and remainder in MQ
		case 363:  // divs: rA / rB
		{
			const int64_t dividend = (xo10 & 0x1ff) == 331 ? (int64_t) (((uint64_t) cpu->gpr[ra] << 32) | g_mq) : (int64_t) a;

			// no result is defined for a divide by zero or a quotient that does not fit: overflow
			if (b == 0 || (dividend == INT64_MIN && b == -1) || dividend / b > INT32_MAX || dividend / b < INT32_MIN)
			{
				overflow = true;
				result = 0;
				break;
			}
			g_mq = (uint32_t) (dividend % b);
			result = (uint32_t) (dividend / b);
			break;
		}
		case 264:  // doz: the difference rB - rA, or 0 if rB is not greater
			result = b > a ? (uint32_t) b - (uint32_t) a : 0;
			overflow = b > a && (int64_t) b - (int64_t) a > INT32_MAX;
			break;
		case 360:  // abs
			result = a < 0 ? 0u - (uint32_t) a : (uint32_t) a;
			overflow = (uint32_t) a == 0x80000000u;
			break;
		case 488:  // nabs
			result = a < 0 ? (uint32_t) a : 0u - (uint32_t) a;
			break;
		default:
			return EMU_PPC_POWER_NOT_EMULATED;
	}
	cpu->gpr[rd] = result;
	if (oe)
	{
		// OV is this instruction's overflow, SO stays once set
		cpu->xer = (cpu->xer & ~0x40000000u) | (overflow ? 0xc0000000u : 0u);
	}
	if (rc)
		set_cr0(cpu, result);
	cpu->pc += 4;
	return EMU_PPC_POWER_DONE;
}
