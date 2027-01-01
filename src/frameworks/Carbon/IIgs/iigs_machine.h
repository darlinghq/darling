// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// What the parts of the program share: the processor, the memory it sees and the places where native code answers for the
// system. Every part is written against this header only.
#ifndef IIGS_MACHINE_H
#define IIGS_MACHINE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define IIGS_PAGE_COUNT 0x10000u /* pages of 256 bytes in the 24-bit address space */

// Bits of iigs_memory.page[]. A page without bits is plain memory.
enum {
	IIGS_PAGE_IO = 1,       // reads and writes go to the callbacks
	IIGS_PAGE_READONLY = 2, // writes are ignored
	IIGS_PAGE_SHADOW = 4,   // writes also go to the shadow callback, after the memory was changed
	IIGS_PAGE_TRAP = 8,     // an instruction fetched here is answered by the trap callback
	IIGS_PAGE_UNMAPPED = 16 // an access stops the processor with IIGS_STOP_FAULT
};

struct iigs_memory {
	uint8_t *ram;               // 16 MB, one byte per address
	uint8_t page[IIGS_PAGE_COUNT];
	void *context;
	uint8_t (*io_read)(void *context, uint32_t address);
	void (*io_write)(void *context, uint32_t address, uint8_t value);
	void (*shadow_write)(void *context, uint32_t address, uint8_t value);
};

enum { IIGS_P_C = 1, IIGS_P_Z = 2, IIGS_P_I = 4, IIGS_P_D = 8, IIGS_P_X = 16, IIGS_P_M = 32, IIGS_P_V = 64, IIGS_P_N = 128 };

enum iigs_stop {
	IIGS_STOP_BUDGET, // the cycles are used up
	IIGS_STOP_TRAP,   // the trap callback asked to stop
	IIGS_STOP_WAI,    // waiting for an interrupt
	IIGS_STOP_STP,    // STP was executed
	IIGS_STOP_FAULT   // an unmapped page was accessed; the registers are those before the instruction
};

struct iigs_cpu {
	uint16_t a, x, y, s, d, pc;
	uint8_t pbr, dbr, p;
	bool e;
	bool irq; // level of the interrupt line
	bool nmi; // an edge; cleared when taken
	uint64_t cycles;
	uint32_t fault_address;
	struct iigs_memory *memory;
	void *context;
	// Called before the instruction at pbr:pc is fetched from an IIGS_PAGE_TRAP page. It changes the registers, including pc
	// and pbr. Returns false to stop the processor.
	bool (*trap)(void *context, struct iigs_cpu *cpu);
};

void iigs_cpu_reset(struct iigs_cpu *cpu, struct iigs_memory *memory);
enum iigs_stop iigs_cpu_run(struct iigs_cpu *cpu, uint64_t cycles);
bool iigs_memory_init(struct iigs_memory *memory);
void iigs_memory_free(struct iigs_memory *memory);

#ifdef __cplusplus
}
#endif
#endif
