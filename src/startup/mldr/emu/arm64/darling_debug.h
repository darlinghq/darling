/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Breakpoints and watchpoints of a virtual CPU, compared in software before each instruction while a thread has any
// armed. The register fields, the instruction encodings and what each instruction accesses are those of the Arm
// Architecture Reference Manual (DBGBCR<n>_EL1, DBGWCR<n>_EL1, "Loads and Stores", "Watchpoint exceptions").

#ifndef DARLING_DEBUG_H
#define DARLING_DEBUG_H

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

#include "emu_arm64_backend.h"

namespace darling_debug {

struct data_access {
	uint64_t address;
	uint32_t size;
	bool load, store;
};

constexpr uint32_t field(uint32_t instruction, unsigned high, unsigned low)
{
	return (instruction >> low) & ((1u << (high - low + 1)) - 1);
}

constexpr int64_t signed_field(uint32_t instruction, unsigned high, unsigned low)
{
	const uint32_t sign = 1u << (high - low);
	return static_cast<int64_t>(field(instruction, high, low) ^ sign) - sign;
}

// The memory an instruction is going to access, or nothing. Cpu gives x(n) (0 for 31), sp() and dc_zva_size().
// Every access is one run of bytes. Loads that authenticate their address leave it as it is (the keys are off).
// Prefetches and cache maintenance (DC ZVA apart, which writes) give no watchpoint. The address keeps its tag.
template<typename Cpu>
std::optional<data_access> decode_access(uint32_t i, uint64_t pc, const Cpu& cpu)
{
	const auto base = [&](unsigned n) { return n == 31 ? cpu.sp() : cpu.x(n); };
	const unsigned n = field(i, 9, 5);

	if ((i & 0xffffffe0) == 0xd50b7420) { // DC ZVA
		const uint32_t size = cpu.dc_zva_size();
		return data_access{cpu.x(field(i, 4, 0)) & ~uint64_t{size - 1}, size, false, true};
	}
	if ((i & 0x0a000000) != 0x08000000)
		return {};

	const unsigned size = field(i, 31, 30);
	const bool vector = field(i, 26, 26);
	const bool upper = field(i, 24, 24);
	switch (field(i, 29, 28)) {
	case 0:
		if (vector) { // whole structures, and single ones
			const bool load = field(i, 22, 22);
			uint32_t bytes;
			if (!upper) {
				static constexpr uint8_t registers[16] = {4, 0, 4, 0, 3, 0, 3, 1, 2, 0, 2};
				bytes = registers[field(i, 15, 12)] * (field(i, 30, 30) ? 16 : 8);
			} else {
				const uint32_t elements = ((field(i, 13, 13) << 1) | field(i, 21, 21)) + 1;
				const unsigned scale = field(i, 15, 14);
				const unsigned element = field(i, 11, 10);
				bytes = elements << (scale == 3 ? element : scale == 2 ? 2 + (element & 1) : scale);
			}
			if (!bytes || field(i, 31, 31))
				return {};
			return data_access{base(n), bytes, load, !load};
		}
		if (upper)
			return {};
		{
			const bool load = field(i, 22, 22);
			const bool ordered = field(i, 23, 23);
			if (!field(i, 21, 21)) // exclusive, or load-acquire and store-release
				return data_access{base(n), 1u << size, load, !load};
			if (ordered) // compare and swap
				return data_access{base(n), 1u << size, true, true};
			if (size & 2) // exclusive pair
				return data_access{base(n), 8u << (size & 1), load, !load};
			return data_access{base(n), 8u << (size & 1), true, true}; // compare and swap pair
		}
	case 1:
		if (!upper) { // literal
			if (size == 3)
				return {};
			const uint32_t bytes = vector ? 4u << size : size == 1 ? 8 : 4;
			return data_access{pc + static_cast<uint64_t>(signed_field(i, 23, 5) * 4), bytes, true, false};
		}
		// unscaled load-acquire and store-release
		if (vector || field(i, 21, 21) || field(i, 11, 10) || (size == 3 && field(i, 23, 22) > 1))
			return {};
		{
			const bool load = field(i, 23, 22) != 0;
			return data_access{base(n) + static_cast<uint64_t>(signed_field(i, 20, 12)), 1u << size, load, !load};
		}
	case 2: { // pairs
		const bool load = field(i, 22, 22);
		if (size == 3 || (size == 1 && !vector && !load))
			return {};
		const uint32_t bytes = vector ? 4u << size : size == 2 ? 8 : 4;
		const bool post = field(i, 24, 23) == 1;
		const int64_t offset = post ? 0 : signed_field(i, 21, 15) * static_cast<int64_t>(bytes);
		return data_access{base(n) + static_cast<uint64_t>(offset), bytes * 2, load, !load};
	}
	default:
		break;
	}

	// one register
	const unsigned opc = field(i, 23, 22);
	const unsigned mode = field(i, 11, 10);
	if (!upper && field(i, 21, 21) && mode != 2) {
		if (vector)
			return {};
		if (mode & 1) { // with an authenticated address
			if (size != 3)
				return {};
			const int64_t offset = ((signed_field(i, 22, 22) * 512) + static_cast<int64_t>(field(i, 20, 12))) * 8;
			return data_access{base(n) + static_cast<uint64_t>(offset), 8, true, false};
		}
		// atomic operations; LDAPR only loads
		const bool load_only = field(i, 15, 12) == 12;
		return data_access{base(n), 1u << size, true, !load_only};
	}
	const unsigned scale = vector ? ((opc >> 1) << 2) | size : size;
	if (scale > 4 || (!vector && size == 3 && opc >= 2)) // unallocated, or a prefetch
		return {};
	const bool load = vector ? opc & 1 : opc != 0;
	uint64_t offset;
	if (upper) {
		offset = uint64_t{field(i, 21, 10)} << scale;
	} else if (field(i, 21, 21)) {
		const uint64_t index = cpu.x(field(i, 20, 16));
		switch (field(i, 15, 13)) {
		case 2: offset = static_cast<uint32_t>(index); break;
		case 6: offset = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(index))); break;
		default: offset = index; break;
		}
		if (field(i, 12, 12))
			offset <<= scale;
	} else {
		offset = mode == 1 ? 0 : static_cast<uint64_t>(signed_field(i, 20, 12)); // mode 1 moves the base afterwards
	}
	return data_access{base(n) + offset, 1u << scale, load, !load};
}

// The enabled registers, prepared for the comparison.
class armed_registers {
public:
	void set(const darling_emu_arm64_debug_registers& registers)
	{
		breakpoints = watchpoints = 0;
		for (size_t i = 0; i < DARLING_EMU_ARM64_DEBUG_REGISTERS; ++i) {
			if (registers.bcr[i] & 1)
				addresses[breakpoints++] = registers.bvr[i] & ~uint64_t{3};
			const uint64_t control = registers.wcr[i];
			if (!(control & 1))
				continue;
			watch w{registers.wvr[i] & ~uint64_t{3}, 8, static_cast<uint8_t>(control >> 5),
				(control & 8) != 0, (control & 16) != 0};
			if (const unsigned mask = (control >> 24) & 31; mask >= 3) {
				w.size = uint64_t{1} << mask;
				w.address &= ~(w.size - 1);
				w.bytes = 0xff;
			} else if (w.address & 4) {
				w.bytes &= 15; // the other selected bytes are beyond the doubleword
			}
			if (w.bytes && (w.load || w.store))
				watched[watchpoints++] = w;
		}
	}

	bool breaks_at(uint64_t pc) const
	{
		for (size_t i = 0; i < breakpoints; ++i) {
			if (addresses[i] == pc)
				return true;
		}
		return false;
	}

	bool any() const { return breakpoints || watchpoints; }
	bool watches() const { return watchpoints != 0; }

	// The first watched byte of the access, whose address has no tag.
	std::optional<uint64_t> hit(const data_access& access) const
	{
		std::optional<uint64_t> first;
		for (size_t i = 0; i < watchpoints; ++i) {
			const watch& w = watched[i];
			if (!((access.load && w.load) || (access.store && w.store)))
				continue;
			const uint64_t start = std::max(access.address, w.address);
			const uint64_t end = std::min(access.address + access.size, w.address + w.size);
			for (uint64_t a = start; a < end && (!first || a < *first); ++a) {
				if (w.size > 8 || (w.bytes >> (a - w.address) & 1)) {
					first = a;
					break;
				}
			}
		}
		return first;
	}

private:
	struct watch {
		uint64_t address, size;
		uint8_t bytes;
		bool load, store;
	};
	std::array<uint64_t, DARLING_EMU_ARM64_DEBUG_REGISTERS> addresses;
	std::array<watch, DARLING_EMU_ARM64_DEBUG_REGISTERS> watched;
	size_t breakpoints = 0, watchpoints = 0;
};

} // namespace darling_debug

#endif
