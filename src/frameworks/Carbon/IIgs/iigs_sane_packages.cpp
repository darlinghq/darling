// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_sane_packages.h"

#include "emu_m68k_sane.h"

namespace {
uint8_t read8(void *context, uint32_t address)
{
	auto *memory = static_cast<const iigs_sane_memory *>(context);
	return memory->read(memory->context, address);
}

uint16_t read16(void *context, uint32_t address)
{
	return static_cast<uint16_t>(read8(context, address) << 8 | read8(context, address + 1));
}

uint32_t read32(void *context, uint32_t address)
{
	return static_cast<uint32_t>(read16(context, address)) << 16 | read16(context, address + 2);
}

void write8(void *context, uint32_t address, uint8_t value)
{
	auto *memory = static_cast<const iigs_sane_memory *>(context);
	memory->write(memory->context, address, value);
}

void write16(void *context, uint32_t address, uint16_t value)
{
	write8(context, address, static_cast<uint8_t>(value >> 8));
	write8(context, address + 1, static_cast<uint8_t>(value));
}

void write32(void *context, uint32_t address, uint32_t value)
{
	write16(context, address, static_cast<uint16_t>(value >> 16));
	write16(context, address + 2, static_cast<uint16_t>(value));
}

template <class Package>
bool call(Package package, const iigs_sane_memory *memory, uint32_t stack, uint8_t *status, uint32_t *d0)
{
	/* No halt is taken there: the program's handler is 65C816 code. */
	const M68kSaneIO io = { read8, read16, read32, write8, write16, write32, const_cast<iigs_sane_memory *>(memory), 0 };
	uint32_t pc = 0;
	return package(io, pc, stack, *status, *d0);
}
}

bool iigs_sane_fp68k(const iigs_sane_memory *memory, uint32_t stack, uint8_t *status, uint32_t *d0)
{
	return call(m68k_sane_pack4, memory, stack, status, d0);
}

bool iigs_sane_elems68k(const iigs_sane_memory *memory, uint32_t stack, uint8_t *status, uint32_t *d0)
{
	return call(m68k_sane_pack5, memory, stack, status, d0);
}

bool iigs_sane_decstr68k(const iigs_sane_memory *memory, uint32_t stack, uint8_t *status, uint32_t *d0)
{
	return call(m68k_sane_pack7, memory, stack, status, d0);
}
