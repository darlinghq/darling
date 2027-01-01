// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#ifndef IIGS_CPU_BUS_H
#define IIGS_CPU_BUS_H

#include "iigs_machine.h"

#include <setjmp.h>
#include <stddef.h>

#define ADDRESS_MASK 0xffffffu
#define REGISTER_BYTES offsetof(struct iigs_cpu, irq)

struct bus {
	struct iigs_cpu *cpu;
	struct iigs_memory *memory;
	jmp_buf fault;
	unsigned char registers[REGISTER_BYTES];
	bool taking_nmi;
};

static _Noreturn void bus_fault(struct bus *bus, uint32_t address)
{
	bus->cpu->fault_address = address;
	longjmp(bus->fault, 1);
}

static uint8_t read_mapped(struct bus *bus, uint32_t address, uint8_t page)
{
	struct iigs_memory *memory = bus->memory;
	if (page & IIGS_PAGE_UNMAPPED)
		bus_fault(bus, address);
	if (page & IIGS_PAGE_IO) {
		// GUESS: An I/O page without a read callback returns all ones.
		return memory->io_read ? memory->io_read(memory->context, address) : 0xff;
	}
	return memory->ram[address];
}

static void write_mapped(struct bus *bus, uint32_t address, uint8_t value, uint8_t page)
{
	struct iigs_memory *memory = bus->memory;
	// GUESS: Unmapped and read-only take precedence over I/O and shadowing.
	if (page & IIGS_PAGE_UNMAPPED)
		bus_fault(bus, address);
	if (page & IIGS_PAGE_READONLY)
		return;
	if (page & IIGS_PAGE_IO) {
		// GUESS: I/O writes leave RAM unchanged, so there is no shadow write.
		if (memory->io_write)
			memory->io_write(memory->context, address, value);
		return;
	}
	memory->ram[address] = value;
	if ((page & IIGS_PAGE_SHADOW) && memory->shadow_write)
		memory->shadow_write(memory->context, address, value);
}

// Addressing mode helpers reduce both bytes of every access to 24 bits.
static inline uint8_t read_byte(struct bus *bus, uint32_t address)
{
	struct iigs_memory *memory = bus->memory;
	uint8_t page = memory->page[address >> 8];
	if (__builtin_expect(page & (IIGS_PAGE_IO | IIGS_PAGE_UNMAPPED), 0))
		return read_mapped(bus, address, page);
	return memory->ram[address];
}

static inline void write_byte(struct bus *bus, uint32_t address, uint8_t value)
{
	struct iigs_memory *memory = bus->memory;
	uint8_t page = memory->page[address >> 8];
	if (__builtin_expect(page != 0, 0))
		write_mapped(bus, address, value, page);
	else
		memory->ram[address] = value;
}

static inline uint16_t read_word(struct bus *bus, uint32_t address, uint32_t next)
{
	struct iigs_memory *memory = bus->memory;
	uint8_t page = memory->page[address >> 8];
	unsigned lo, hi;
	if (__builtin_expect((page & (IIGS_PAGE_IO | IIGS_PAGE_UNMAPPED)) != 0, 0)) {
		lo = read_mapped(bus, address, page);
		hi = read_byte(bus, next);
	} else {
		lo = memory->ram[address];
		hi = (address >> 8) == (next >> 8) ? memory->ram[next] : read_byte(bus, next);
	}
	return (uint16_t)(lo | hi << 8);
}

static inline void write_word(struct bus *bus, uint32_t address, uint32_t next,
	uint16_t value, bool high_first)
{
	struct iigs_memory *memory = bus->memory;
	uint32_t first = high_first ? next : address;
	uint32_t second = high_first ? address : next;
	uint8_t a = high_first ? (uint8_t)(value >> 8) : (uint8_t)value;
	uint8_t b = high_first ? (uint8_t)value : (uint8_t)(value >> 8);
	uint8_t page = memory->page[first >> 8];

	if (__builtin_expect(page != 0, 0)) {
		write_mapped(bus, first, a, page);
		write_byte(bus, second, b);
	} else {
		memory->ram[first] = a;
		if ((first >> 8) == (second >> 8))
			memory->ram[second] = b;
		else
			write_byte(bus, second, b);
	}
}

#endif
