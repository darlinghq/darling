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

// The low-memory window of a classic Mac OS process. Classic programs read and write the system's global variables
// (Inside Macintosh calls them low-memory globals) at fixed addresses from 0 up, with ordinary loads and stores. A
// Linux process cannot map those pages (vm.mmap_min_addr), so the backend reports the access as an invalid data access,
// and mldr, the kernel of the guest, carries it out here against a backing store that the process registered. The
// window is registered only by a process that asks for it (a classic application run by the PEF launcher); for any
// other process an access below the first page stays an invalid access.
//
// The backing store holds the globals as the guest sees them (big-endian bytes). Two globals are computed when they are
// read: Ticks (sixtieths of a second since the system started) and Time (seconds since 1 January 1904, in local time).
// A program that sets one of them moves it: the difference is kept in the backing store where the 68k engine keeps its
// offsets (emu_m68k.h, M68K_LM_TICKS_OFFSET and M68K_LM_TIME_OFFSET), so PowerPC and 68k code that share the low memory
// (a classic 68k program that loaded a PowerPC fragment) read the same clock.

#include "emu_ppc.h"
#include "emu_ppc_backend.h"
#include "../emu_bridge.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#define TICKS_ADDRESS 0x16aU
#define TIME_ADDRESS 0x20cU
#define SECONDS_1904_TO_1970 2082844800ULL
#define TICKS_OFFSET_ADDRESS 0xff04U
#define TIME_OFFSET_ADDRESS 0xff08U

static struct {
	// guest address of the backing store, and the size of the window (zero: no window)
	uint32_t backing;
	uint32_t length;
} g_window;

void emu_ppc_lowmem_register(uint32_t backing, uint32_t length)
{
	g_window.backing = backing;
	g_window.length = length;
}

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

static uint32_t host_ticks(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	const uint64_t microseconds = (uint64_t)ts.tv_sec * 1000000 + (uint64_t)ts.tv_nsec / 1000;
	return (uint32_t)(microseconds * 60 / 1000000);
}

static uint32_t host_time(void)
{
	const time_t now = time(NULL);
	struct tm local;
	localtime_r(&now, &local);
	return (uint32_t)((uint64_t)now + (uint64_t)(int64_t)local.tm_gmtoff + SECONDS_1904_TO_1970);
}

// The offset the program's clock has from the host's, 0 when the window ends before it
static uint32_t clock_offset(uint32_t at)
{
	uint8_t word[4];
	if (at + 4 > g_window.length || emu_copy_from_guest(word, (const void*)(uintptr_t)(g_window.backing + at), 4) != 0)
		return 0;
	return load32(word);
}

static bool overlaps(uint32_t offset, uint32_t size, uint32_t address)
{
	return offset < address + 4 && offset + size > address;
}

// Brings Ticks and Time in the backing store up to date, if [offset, offset + size) covers any of their bytes
static void refresh_clock(uint32_t offset, uint32_t size)
{
	uint8_t word[4];
	if (overlaps(offset, size, TICKS_ADDRESS)) {
		store32(word, host_ticks() + clock_offset(TICKS_OFFSET_ADDRESS));
		emu_copy_to_guest((void*)(uintptr_t)(g_window.backing + TICKS_ADDRESS), word, 4);
	}
	if (overlaps(offset, size, TIME_ADDRESS)) {
		store32(word, host_time() + clock_offset(TIME_OFFSET_ADDRESS));
		emu_copy_to_guest((void*)(uintptr_t)(g_window.backing + TIME_ADDRESS), word, 4);
	}
}

// After a store to [offset, offset + size) that covers Ticks or Time, keeps what the program set them to as an offset
static void note_clock_set(uint32_t offset, uint32_t size)
{
	static const struct { uint32_t address, offset_address; bool ticks; } clocks[] = {
		{ TICKS_ADDRESS, TICKS_OFFSET_ADDRESS, true }, { TIME_ADDRESS, TIME_OFFSET_ADDRESS, false },
	};
	for (unsigned i = 0; i < 2; i++) {
		uint8_t word[4];
		if (!overlaps(offset, size, clocks[i].address) || clocks[i].offset_address + 4 > g_window.length
				|| emu_copy_from_guest(word, (const void*)(uintptr_t)(g_window.backing + clocks[i].address), 4) != 0)
			continue;
		store32(word, load32(word) - (clocks[i].ticks ? host_ticks() : host_time()));
		emu_copy_to_guest((void*)(uintptr_t)(g_window.backing + clocks[i].offset_address), word, 4);
	}
}

// What an instruction does with memory
struct transfer {
	bool store;
	bool update;
	bool algebraic;  // the loaded halfword is sign-extended (lha)
	bool reversed;   // lwbrx, lhbrx, stwbrx, sthbrx: the bytes are in the other order
	bool multiple;   // lmw, stmw: the registers from RT to r31
	uint32_t size;   // bytes (not for multiple)
};

static bool decode(uint32_t inst, const struct emu_ppc_cpu* cpu, struct transfer* t, uint32_t* address)
{
	const uint32_t opcode = inst >> 26;
	const uint32_t ra = (inst >> 16) & 31;
	const uint32_t rb = (inst >> 11) & 31;
	const uint32_t base = ra ? cpu->gpr[ra] : 0;
	memset(t, 0, sizeof(*t));

	if (opcode >= 32 && opcode <= 47) {
		// D-form: (RA|0) + d
		*address = base + (uint32_t)(int32_t)(int16_t)(inst & 0xffff);
		static const struct transfer d_forms[16] = {
			{ .size = 4 }, { .size = 4, .update = true },  // lwz, lwzu
			{ .size = 1 }, { .size = 1, .update = true },  // lbz, lbzu
			{ .size = 4, .store = true }, { .size = 4, .store = true, .update = true },  // stw, stwu
			{ .size = 1, .store = true }, { .size = 1, .store = true, .update = true },  // stb, stbu
			{ .size = 2 }, { .size = 2, .update = true },  // lhz, lhzu
			{ .size = 2, .algebraic = true }, { .size = 2, .algebraic = true, .update = true },  // lha, lhau
			{ .size = 2, .store = true }, { .size = 2, .store = true, .update = true },  // sth, sthu
			{ .multiple = true }, { .multiple = true, .store = true },  // lmw, stmw
		};
		*t = d_forms[opcode - 32];
		return true;
	}
	if (opcode != 31)
		return false;
	// X-form: (RA|0) + (RB)
	*address = base + cpu->gpr[rb];
	switch ((inst >> 1) & 0x3ff) {
	case 23: t->size = 4; break;                                       // lwzx
	case 55: t->size = 4; t->update = true; break;                     // lwzux
	case 87: t->size = 1; break;                                       // lbzx
	case 119: t->size = 1; t->update = true; break;                    // lbzux
	case 151: t->size = 4; t->store = true; break;                     // stwx
	case 183: t->size = 4; t->store = true; t->update = true; break;   // stwux
	case 215: t->size = 1; t->store = true; break;                     // stbx
	case 247: t->size = 1; t->store = true; t->update = true; break;   // stbux
	case 279: t->size = 2; break;                                      // lhzx
	case 311: t->size = 2; t->update = true; break;                    // lhzux
	case 343: t->size = 2; t->algebraic = true; break;                 // lhax
	case 375: t->size = 2; t->algebraic = true; t->update = true; break;  // lhaux
	case 407: t->size = 2; t->store = true; break;                     // sthx
	case 439: t->size = 2; t->store = true; t->update = true; break;   // sthux
	case 534: t->size = 4; t->reversed = true; break;                  // lwbrx
	case 790: t->size = 2; t->reversed = true; break;                  // lhbrx
	case 662: t->size = 4; t->store = true; t->reversed = true; break;  // stwbrx
	case 918: t->size = 2; t->store = true; t->reversed = true; break;  // sthbrx
	default: return false;
	}
	return true;
}

enum emu_ppc_lowmem_result emu_ppc_lowmem_access(struct emu_ppc_cpu* cpu)
{
	if (g_window.length == 0)
		return EMU_PPC_LOWMEM_NOT_HANDLED;

	uint8_t raw[4];
	if (emu_copy_from_guest(raw, (const void*)(uintptr_t)cpu->pc, sizeof(raw)) != 0)
		return EMU_PPC_LOWMEM_NOT_HANDLED;
	const uint32_t inst = load32(raw);
	const uint32_t rt = (inst >> 21) & 31;
	const uint32_t ra = (inst >> 16) & 31;

	struct transfer t;
	uint32_t address;
	if (!decode(inst, cpu, &t, &address))
		return EMU_PPC_LOWMEM_NOT_HANDLED;
	// the update forms with RA = 0 are invalid, and so is a load with update into RA
	if (t.update && (ra == 0 || (!t.store && ra == rt)))
		return EMU_PPC_LOWMEM_NOT_HANDLED;

	const uint32_t count = t.multiple ? 32 - rt : 1;
	const uint32_t size = t.multiple ? 4 * count : t.size;
	if (address >= g_window.length || size > g_window.length - address)
		return EMU_PPC_LOWMEM_NOT_HANDLED;

	void* const backing = (void*)(uintptr_t)(g_window.backing + address);
	uint8_t data[32 * 4];
	if (!t.store) {
		refresh_clock(address, size);
		if (emu_copy_from_guest(data, backing, size) != 0)
			return EMU_PPC_LOWMEM_NOT_HANDLED;
		if (t.multiple) {
			for (uint32_t i = 0; i < count; i++) {
				// the architecture leaves RA in the range undefined; it keeps its value here
				if (rt + i != ra || ra == 0)
					cpu->gpr[rt + i] = load32(data + i * 4);
			}
		} else {
			uint32_t value = 0;
			for (uint32_t i = 0; i < size; i++)
				value = (value << 8) | data[t.reversed ? size - 1 - i : i];
			if (t.algebraic)
				value = (uint32_t)(int32_t)(int16_t)value;
			cpu->gpr[rt] = value;
		}
	} else {
		if (t.multiple) {
			for (uint32_t i = 0; i < count; i++)
				store32(data + i * 4, cpu->gpr[rt + i]);
		} else {
			for (uint32_t i = 0; i < size; i++) {
				const uint32_t shift = 8 * (t.reversed ? i : size - 1 - i);
				data[i] = (uint8_t)(cpu->gpr[rt] >> shift);
			}
		}
		// a store of part of a clock word changes the current value
		refresh_clock(address, size);
		if (emu_copy_to_guest(backing, data, size) != 0)
			return EMU_PPC_LOWMEM_NOT_HANDLED;
		note_clock_set(address, size);
	}
	if (t.update)
		cpu->gpr[ra] = address;
	cpu->pc += 4;
	return EMU_PPC_LOWMEM_DONE;
}
