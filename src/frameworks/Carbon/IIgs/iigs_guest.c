// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_guest.h"

#include <string.h>

bool iigs_guest_range(const struct iigs_memory *memory, uint32_t address, uint32_t size,
	bool writable)
{
	if (!memory || !memory->ram || !iigs_range(address, size))
		return false;
	if (!size)
		return true;
	unsigned blocked = IIGS_PAGE_IO | IIGS_PAGE_UNMAPPED;
	if (writable)
		blocked |= IIGS_PAGE_READONLY;
	uint32_t last = (address + size - 1) >> 8;
	for (uint32_t page = address >> 8; page <= last; ++page) {
		if (memory->page[page] & blocked)
			return false;
	}
	return true;
}

bool iigs_guest_read(const struct iigs_memory *memory, uint32_t address, void *bytes, uint32_t size)
{
	if (!iigs_guest_range(memory, address, size, false))
		return false;
	if (size)
		memmove(bytes, memory->ram + address, size);
	return true;
}

bool iigs_guest_write(struct iigs_memory *memory, uint32_t address, const void *bytes, uint32_t size)
{
	if (!iigs_guest_range(memory, address, size, true))
		return false;
	if (!size)
		return true;
	memmove(memory->ram + address, bytes, size);
	if (memory->shadow_write) {
		uint32_t end = address + size;
		while (address < end) {
			uint32_t next = (address | 0xffu) + 1;
			if (next > end)
				next = end;
			if (memory->page[address >> 8] & IIGS_PAGE_SHADOW) {
				for (; address < next; ++address)
					memory->shadow_write(memory->context, address, memory->ram[address]);
			}
			address = next;
		}
	}
	return true;
}
