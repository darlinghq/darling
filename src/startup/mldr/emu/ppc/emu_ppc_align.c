/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// Misaligned accesses of a PowerPC program that the CPU leaves to the operating system. The architecture lets an
// implementation raise an alignment interrupt for a misaligned floating-point load or store and for a misaligned lmw or
// stmw, and expects the system to carry such an access out, so that the program sees it complete (only slower). Mac
// OS X did that in its kernel: programs, and compilers laying out 2-byte-aligned structures (#pragma pack(2), as the
// Carbon headers of the ppc SDKs do), rely on it. The backend reports these accesses as EMU_PPC_EXCEPTION_ALIGNMENT;
// mldr is the kernel of the guest, so it does them here. lwarx and stwcx. cannot be done this way (the reservation
// has to be on an aligned word), and stay an alignment fault.

#include "emu_ppc.h"
#include "emu_ppc_backend.h"
#include "../emu_bridge.h"
#include <stdbool.h>
#include <stdint.h>

static uint32_t load32(const uint8_t* p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static void store32(uint8_t* p, uint32_t v)
{
	p[0] = v >> 24;
	p[1] = v >> 16;
	p[2] = v >> 8;
	p[3] = v;
}

// The double-precision register value of a single-precision word, as a floating-point load single does it: exact,
// with a NaN kept as it is (a signalling NaN is not made quiet).
uint64_t emu_ppc_single_to_double(uint32_t word)
{
	const uint64_t sign = (uint64_t)(word >> 31) << 63;
	uint32_t exponent = (word >> 23) & 0xff;
	uint64_t fraction = word & 0x7fffff;

	if (exponent == 0xff)
		return sign | (0x7ffULL << 52) | (fraction << 29);
	if (exponent != 0)
		return sign | ((uint64_t)(exponent - 127 + 1023) << 52) | (fraction << 29);
	if (fraction == 0)
		return sign;

	// a denormalized single is a normalized double
	int unbiased = -126;
	while (!(fraction & 0x800000)) {
		fraction <<= 1;
		unbiased--;
	}
	return sign | ((uint64_t)(unbiased + 1023) << 52) | ((fraction & 0x7fffff) << 29);
}

// The single-precision word that a floating-point store single writes for a register value: no rounding. A value in
// the range of single-precision denormals is denormalized; for one outside both the normal and the denormal single
// range the architecture leaves the result undefined, and it is the same bit selection as for a value in range.
uint32_t emu_ppc_double_to_single(uint64_t bits)
{
	const uint32_t exponent = (bits >> 52) & 0x7ff;

	if (exponent > 896 || exponent < 874)
		return (uint32_t)((bits >> 32) & 0xc0000000) | (uint32_t)((bits >> 29) & 0x3fffffff);

	// 874 <= exponent <= 896: the implicit one comes in, and the fraction moves right until the exponent is -126
	const uint64_t fraction = (1ULL << 52) | (bits & 0xfffffffffffffULL);
	const int shift = -126 - ((int)exponent - 1023);
	return (uint32_t)((bits >> 32) & 0x80000000) | (uint32_t)(((fraction >> shift) >> 29) & 0x7fffff);
}

enum access {
	LOAD_SINGLE,
	LOAD_DOUBLE,
	STORE_SINGLE,
	STORE_DOUBLE,
	STORE_INTEGER_WORD,  // stfiwx
	LOAD_MULTIPLE,
	STORE_MULTIPLE,
};

enum emu_ppc_align_result emu_ppc_emulate_misaligned(struct emu_ppc_cpu* cpu, uint32_t* fault_address)
{
	uint8_t raw[4];
	if (emu_copy_from_guest(raw, (const void*)(uintptr_t)cpu->pc, sizeof(raw)) != 0) {
		*fault_address = cpu->pc;
		return EMU_PPC_ALIGN_FAULT;
	}
	const uint32_t inst = load32(raw);
	const uint32_t opcode = inst >> 26;
	const uint32_t rt = (inst >> 21) & 31;
	const uint32_t ra = (inst >> 16) & 31;
	const uint32_t rb = (inst >> 11) & 31;
	const uint32_t base = ra ? cpu->gpr[ra] : 0;

	enum access access;
	bool update = false;
	uint32_t address;

	if (opcode >= 46 && opcode <= 55) {
		// D-form: (RA|0) + d
		address = base + (uint32_t)(int32_t)(int16_t)(inst & 0xffff);
		static const enum access d_forms[] = {
			LOAD_MULTIPLE, STORE_MULTIPLE, LOAD_SINGLE, LOAD_SINGLE, LOAD_DOUBLE, LOAD_DOUBLE,
			STORE_SINGLE, STORE_SINGLE, STORE_DOUBLE, STORE_DOUBLE,
		};
		access = d_forms[opcode - 46];
		// lfsu, lfdu, stfsu, stfdu
		update = opcode >= 48 && (opcode & 1);
	} else if (opcode == 31) {
		// X-form: (RA|0) + (RB)
		address = base + cpu->gpr[rb];
		switch ((inst >> 1) & 0x3ff) {
		case 535: access = LOAD_SINGLE; break;                    // lfsx
		case 567: access = LOAD_SINGLE; update = true; break;     // lfsux
		case 599: access = LOAD_DOUBLE; break;                    // lfdx
		case 631: access = LOAD_DOUBLE; update = true; break;     // lfdux
		case 663: access = STORE_SINGLE; break;                   // stfsx
		case 695: access = STORE_SINGLE; update = true; break;    // stfsux
		case 727: access = STORE_DOUBLE; break;                   // stfdx
		case 759: access = STORE_DOUBLE; update = true; break;    // stfdux
		case 983: access = STORE_INTEGER_WORD; break;             // stfiwx
		default: return EMU_PPC_ALIGN_NOT_EMULATED;
		}
	} else {
		return EMU_PPC_ALIGN_NOT_EMULATED;
	}
	// the update forms with RA = 0 are invalid
	if (update && ra == 0)
		return EMU_PPC_ALIGN_NOT_EMULATED;

	void* guest = (void*)(uintptr_t)address;
	uint8_t data[32 * 4];
	int failed = 0;

	switch (access) {
	case LOAD_SINGLE:
		if (!(failed = emu_copy_from_guest(data, guest, 4)))
			cpu->fpr[rt] = emu_ppc_single_to_double(load32(data));
		break;
	case LOAD_DOUBLE:
		if (!(failed = emu_copy_from_guest(data, guest, 8)))
			cpu->fpr[rt] = ((uint64_t)load32(data) << 32) | load32(data + 4);
		break;
	case STORE_SINGLE:
		store32(data, emu_ppc_double_to_single(cpu->fpr[rt]));
		failed = emu_copy_to_guest(guest, data, 4);
		break;
	case STORE_DOUBLE:
		store32(data, (uint32_t)(cpu->fpr[rt] >> 32));
		store32(data + 4, (uint32_t)cpu->fpr[rt]);
		failed = emu_copy_to_guest(guest, data, 8);
		break;
	case STORE_INTEGER_WORD:
		store32(data, (uint32_t)cpu->fpr[rt]);
		failed = emu_copy_to_guest(guest, data, 4);
		break;
	case LOAD_MULTIPLE: {
		const uint32_t count = 32 - rt;
		if (!(failed = emu_copy_from_guest(data, guest, count * 4))) {
			for (uint32_t i = 0; i < count; i++) {
				// the architecture leaves RA in the range undefined; it keeps its value here
				if (rt + i != ra || ra == 0)
					cpu->gpr[rt + i] = load32(data + i * 4);
			}
		}
		break;
	}
	case STORE_MULTIPLE: {
		const uint32_t count = 32 - rt;
		for (uint32_t i = 0; i < count; i++)
			store32(data + i * 4, cpu->gpr[rt + i]);
		failed = emu_copy_to_guest(guest, data, count * 4);
		break;
	}
	}

	if (failed) {
		*fault_address = address;
		return EMU_PPC_ALIGN_FAULT;
	}
	if (update)
		cpu->gpr[ra] = address;
	cpu->pc += 4;
	return EMU_PPC_ALIGN_DONE;
}
