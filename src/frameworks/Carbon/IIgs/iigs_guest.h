// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Checked access to the guest's memory, for native code that answers a guest's call.
#ifndef IIGS_GUEST_H
#define IIGS_GUEST_H

#include "iigs_machine.h"

#define IIGS_RAM_SIZE 0x1000000u

/* Whether all of a range is plain memory, which may also be shadowed, and writable if that is asked for. */
bool iigs_guest_range(const struct iigs_memory *memory, uint32_t address, uint32_t size, bool writable);
/* Copy bytes from readable guest RAM. */
bool iigs_guest_read(const struct iigs_memory *memory, uint32_t address, void *bytes, uint32_t size);
/* Copy bytes to writable guest RAM. */
bool iigs_guest_write(struct iigs_memory *memory, uint32_t address, const void *bytes, uint32_t size);

static inline bool iigs_range(uint32_t address, uint32_t size)
{
	return address < IIGS_RAM_SIZE && size <= IIGS_RAM_SIZE - address;
}

/* Numbers of 1 to 4 bytes, the low byte first */
static inline uint32_t iigs_read(const uint8_t *bytes, unsigned size)
{
	uint32_t value = 0;
	for (unsigned i = 0; i < size; ++i)
		value |= (uint32_t)bytes[i] << (8 * i);
	return value;
}

static inline void iigs_write(uint8_t *bytes, unsigned size, uint32_t value)
{
	for (unsigned i = 0; i < size; ++i)
		bytes[i] = (uint8_t)(value >> (8 * i));
}

#endif
