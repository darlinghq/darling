// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

// The processor around its instructions: reset, interrupts, WAI and STP, page flags, traps, faults and budgets.
#include "iigs_cpu_yield.h"
#include "iigs_machine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #condition); \
		return false; \
	} \
} while (0)

static struct iigs_cpu start(struct iigs_memory *memory, bool emulation, uint8_t bank,
	uint16_t pc)
{
	return (struct iigs_cpu){
		.s = emulation ? 0x100 : 0x300, .p = emulation ? IIGS_P_M | IIGS_P_X : 0,
		.e = emulation, .pbr = bank, .pc = pc, .memory = memory,
	};
}

static void put_word(struct iigs_memory *memory, uint32_t address, uint16_t value)
{
	memory->ram[address] = (uint8_t)value;
	memory->ram[address + 1] = (uint8_t)(value >> 8);
}

static bool reset(struct iigs_memory *memory)
{
	struct iigs_cpu cpu;
	put_word(memory, 0xfffc, 0x8000);
	memory->ram[0x8000] = 0xdb;
	iigs_cpu_reset(&cpu, memory);
	CHECK(cpu.e && cpu.s == 0x1ff && cpu.p == (IIGS_P_M | IIGS_P_X | IIGS_P_I));
	CHECK(cpu.pc == 0x8000 && cpu.pbr == 0 && cpu.dbr == 0 && cpu.d == 0 && cpu.cycles == 0);
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_STP);
	cpu.nmi = true;
	cpu.irq = true;
	CHECK(iigs_cpu_run(&cpu, 100) == IIGS_STOP_STP);
	CHECK(cpu.pc == 0x8001 && cpu.cycles == 4 && cpu.nmi);
	iigs_cpu_reset(&cpu, memory);
	CHECK(!cpu.nmi && !cpu.irq && cpu.pc == 0x8000);
	CHECK(iigs_cpu_run(&cpu, 0) == IIGS_STOP_BUDGET);
	return true;
}

enum interrupt_type { IRQ, NMI, BRK, COP };

static bool interrupt_case(struct iigs_memory *memory, bool emulation, enum interrupt_type type)
{
	static const uint16_t vectors[2][4] = {
		{0xffee, 0xffea, 0xffe6, 0xffe4},
		{0xfffe, 0xfffa, 0xfffe, 0xfff4},
	};
	bool software = type == BRK || type == COP;
	uint16_t return_pc = software ? 0x8002 : 0x8000;
	struct iigs_cpu cpu = start(memory, emulation, 3, 0x8000);
	cpu.x = 0x44;
	cpu.a = 0xbd13;
	cpu.p |= IIGS_P_D | IIGS_P_C;
	cpu.nmi = type == NMI;
	cpu.irq = !software;
	uint8_t old_p = cpu.p;
	put_word(memory, vectors[emulation][type], 0x6000);
	memory->ram[0x6000] = 0x40; // RTI
	memory->ram[0x038000] = type == COP ? 0x02 : 0x00;
	memory->ram[0x038001] = 0x12;

	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_BUDGET);
	CHECK(cpu.pc == 0x6000 && cpu.pbr == 0 && !cpu.nmi);
	CHECK(cpu.cycles == (emulation ? 7u : 8u));
	CHECK(cpu.p == ((old_p & ~IIGS_P_D) | IIGS_P_I));
	CHECK(cpu.irq == !software && cpu.a == 0xbd13 && cpu.x == 0x44);
	if (emulation) {
		uint8_t stacked_p = software ? old_p : (uint8_t)(old_p & ~IIGS_P_X);
		CHECK(cpu.s == 0x1fd && memory->ram[0x100] == 0x80);
		CHECK(memory->ram[0x1ff] == (uint8_t)return_pc && memory->ram[0x1fe] == stacked_p);
	} else {
		CHECK(cpu.s == 0x2fc && memory->ram[0x300] == 3 && memory->ram[0x2ff] == 0x80);
		CHECK(memory->ram[0x2fe] == (uint8_t)return_pc && memory->ram[0x2fd] == old_p);
	}
	cpu.irq = false;
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_BUDGET);
	CHECK(cpu.pc == return_pc && cpu.pbr == (emulation ? 0 : 3) && cpu.p == old_p);
	CHECK(cpu.cycles == (emulation ? 13u : 15u) && cpu.s == (emulation ? 0x100 : 0x300));
	return true;
}

static bool interrupts(struct iigs_memory *memory)
{
	for (unsigned e = 0; e < 2; e++) {
		CHECK(interrupt_case(memory, e != 0, IRQ));
		CHECK(interrupt_case(memory, e != 0, NMI));
		CHECK(interrupt_case(memory, e != 0, BRK));
		CHECK(interrupt_case(memory, e != 0, COP));
	}
	return true;
}

static bool wait_for_interrupt(struct iigs_memory *memory)
{
	static const uint8_t program[] = {0xcb, 0xe8, 0xea}; // WAI, INX, NOP
	memcpy(memory->ram + 0x8000, program, sizeof program);
	memory->ram[0x6000] = 0x40;
	for (unsigned masked = 0; masked < 2; masked++) {
		struct iigs_cpu cpu = start(memory, true, 0, 0x8000);
		put_word(memory, 0xfffe, 0x6000);
		if (masked)
			cpu.p |= IIGS_P_I;
		CHECK(iigs_cpu_run(&cpu, 100) == IIGS_STOP_WAI);
		CHECK(iigs_cpu_run(&cpu, 100) == IIGS_STOP_WAI);
		CHECK(cpu.pc == 0x8001 && cpu.x == 0 && cpu.cycles == 4);
		cpu.irq = true;
		CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_BUDGET);
		if (masked) {
			CHECK(cpu.pc == 0x8002 && cpu.s == 0x100 && cpu.x == 1 && cpu.cycles == 6);
		} else {
			CHECK(cpu.pc == 0x6000 && cpu.s == 0x1fd && cpu.x == 0 && cpu.cycles == 11);
			CHECK(memory->ram[0x1ff] == 1);
			cpu.irq = false;
			CHECK(iigs_cpu_run(&cpu, 7) == IIGS_STOP_BUDGET);
			CHECK(cpu.pc == 0x8002 && cpu.x == 1 && cpu.cycles == 19);
		}
	}
	struct iigs_cpu cpu = start(memory, false, 0, 0x8000);
	cpu.p = IIGS_P_I;
	put_word(memory, 0xffea, 0x6000);
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_WAI);
	cpu.nmi = true;
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_BUDGET);
	CHECK(cpu.pc == 0x6000 && cpu.s == 0x2fc && cpu.cycles == 12 && !cpu.nmi);
	return true;
}

struct callback_state {
	struct iigs_memory *memory;
	unsigned reads, writes, shadows, traps;
	uint32_t last_read, last_write, last_shadow;
	uint8_t value, shadow_value;
	bool shadow_updated;
	bool redirect, yield;
};

static uint8_t io_read(void *context, uint32_t address)
{
	struct callback_state *state = context;
	state->reads++;
	state->last_read = address;
	return state->value;
}

static void io_write(void *context, uint32_t address, uint8_t value)
{
	struct callback_state *state = context;
	state->writes++;
	state->last_write = address;
	state->value = value;
}

static void shadow_write(void *context, uint32_t address, uint8_t value)
{
	struct callback_state *state = context;
	state->shadows++;
	state->last_shadow = address;
	state->shadow_value = value;
	state->shadow_updated = state->memory->ram[address] == value;
}

static bool trap(void *context, struct iigs_cpu *cpu)
{
	struct callback_state *state = context;
	state->traps++;
	if (state->redirect) {
		cpu->pbr = 1;
		cpu->pc = 0x8100;
		cpu->a = 0x7136;
		if (state->yield)
			cpu->fault_address |= IIGS_CPU_TRAP_YIELD;
		return true;
	}
	return false;
}

static bool traps(struct iigs_memory *memory)
{
	struct callback_state state = {.redirect = true, .memory = memory};
	struct iigs_cpu cpu = start(memory, false, 0, 0x8000);
	cpu.trap = trap;
	cpu.context = &state;
	memory->page[0x80] = IIGS_PAGE_TRAP;
	memory->page[0x181] = IIGS_PAGE_TRAP;
	memory->ram[0x018100] = 0xe8;
	CHECK(iigs_cpu_run(&cpu, 10) == IIGS_STOP_BUDGET);
	CHECK(state.traps == 10 && cpu.x == 0 && cpu.cycles == 0);
	CHECK(cpu.pc == 0x8100 && cpu.pbr == 1 && cpu.a == 0x7136);

	// A trap that yields ends the run at once, and only that run.
	state.yield = true;
	CHECK(iigs_cpu_run(&cpu, 10) == IIGS_STOP_BUDGET);
	CHECK(state.traps == 11 && cpu.cycles == 0 && !(cpu.fault_address & IIGS_CPU_TRAP_YIELD));

	state.redirect = false;
	CHECK(iigs_cpu_run(&cpu, 10) == IIGS_STOP_TRAP);
	CHECK(state.traps == 12 && cpu.pc == 0x8100 && cpu.cycles == 0);
	cpu.trap = NULL;
	CHECK(iigs_cpu_run(&cpu, 10) == IIGS_STOP_TRAP);
	memory->page[0x181] = 0;
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_BUDGET);
	CHECK(cpu.pc == 0x8101 && cpu.x == 1 && cpu.cycles == 2);

	// Operand fetches and data accesses on a trap page still use its memory.
	cpu = start(memory, false, 0, 0x7fff);
	cpu.trap = trap;
	cpu.context = &state;
	memory->ram[0x7fff] = 0xa9;
	put_word(memory, 0x8000, 0xa827);
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_BUDGET);
	CHECK(cpu.a == 0xa827 && cpu.pc == 0x8002 && state.traps == 12);
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_TRAP);
	memory->page[0x80] = 0;
	return true;
}

static bool same_registers(const struct iigs_cpu *a, const struct iigs_cpu *b)
{
	return a->a == b->a && a->x == b->x && a->y == b->y && a->s == b->s && a->d == b->d &&
		a->pc == b->pc && a->pbr == b->pbr && a->dbr == b->dbr && a->p == b->p && a->e == b->e &&
		a->irq == b->irq && a->nmi == b->nmi && a->cycles == b->cycles;
}

static bool memory_pages(struct iigs_memory *memory)
{
	struct callback_state state = {.memory = memory, .value = 0x71};
	memory->context = &state;
	memory->io_read = io_read;
	memory->io_write = io_write;
	memory->shadow_write = shadow_write;
	static const uint8_t program[] = {
		0xad, 0xff, 0x20, // LDA $20ff
		0x8d, 0xff, 0x20, // STA $20ff
		0x8d, 0xff, 0x22, // STA $22ff
		0xad, 0xff, 0x22, // LDA $22ff
		0x20, 0x10, 0x60, // JSR $6010
	};
	memcpy(memory->ram + 0x8000, program, sizeof program);
	struct iigs_cpu cpu = start(memory, false, 0, 0x8000);
	memory->page[0x20] = IIGS_PAGE_READONLY;
	memory->page[0x21] = IIGS_PAGE_IO;
	memory->page[0x22] = IIGS_PAGE_SHADOW;
	memory->page[0x23] = IIGS_PAGE_SHADOW;
	memory->ram[0x20ff] = 0x36;
	memory->ram[0x2100] = 0xdd;
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_BUDGET);
	CHECK(cpu.a == 0x7136 && state.reads == 1 && state.last_read == 0x2100);

	cpu.a = 0x8437;
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_BUDGET);
	CHECK(state.writes == 1 && state.last_write == 0x2100 && state.value == 0x84);
	CHECK(memory->ram[0x2100] == 0xdd && memory->ram[0x20ff] == 0x36);

	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_BUDGET);
	CHECK(state.shadows == 2 && state.last_shadow == 0x2300 && state.shadow_value == 0x84);
	CHECK(state.shadow_updated && memory->ram[0x22ff] == 0x37);

	memory->page[0x23] = IIGS_PAGE_UNMAPPED;
	cpu.a = 0x1357;
	struct iigs_cpu before = cpu;
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_FAULT);
	CHECK(cpu.fault_address == 0x2300);
	CHECK(same_registers(&cpu, &before));
	memory->page[0x23] = 0;
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_BUDGET);
	CHECK(cpu.a == 0x8437 && cpu.pc == 0x800c);

	// The second stack write faults after JSR has already decremented S.
	cpu.s = 0x300;
	memory->page[2] = IIGS_PAGE_UNMAPPED;
	before = cpu;
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_FAULT);
	CHECK(cpu.fault_address == 0x2ff && same_registers(&cpu, &before));
	memory->page[2] = 0;

	memory->page[0x80] = IIGS_PAGE_UNMAPPED | IIGS_PAGE_IO | IIGS_PAGE_TRAP;
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_FAULT);
	CHECK(cpu.fault_address == 0x800c && state.reads == 1);
	memory->page[0x80] = 0;
	memory->ram[0x800f] = 0xad;
	put_word(memory, 0x8010, 0x2100);
	cpu.pc = 0x800f;
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_BUDGET);
	CHECK(cpu.a == 0x8484 && state.reads == 3 && state.last_read == 0x2101);
	memory->page[0x20] = 0;
	memory->page[0x21] = 0;
	memory->page[0x22] = 0;
	memory->context = NULL;
	memory->io_read = NULL;
	memory->io_write = NULL;
	memory->shadow_write = NULL;
	return true;
}

static bool wrapping(struct iigs_memory *memory)
{
	// W65C816S, Instruction Addressing Modes. Fetches stay in the program bank.
	struct iigs_cpu cpu = start(memory, false, 2, 0xfffe);
	memory->ram[0x02fffe] = 0xa9;
	memory->ram[0x02ffff] = 0x39;
	memory->ram[0x020000] = 0xa9;
	memory->ram[0x030000] = 0x73;
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_BUDGET);
	CHECK(cpu.a == 0xa939 && cpu.pc == 1 && cpu.pbr == 2);
	memory->page[0x200] = IIGS_PAGE_UNMAPPED;
	cpu.pc = 0xfffe;
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_FAULT);
	CHECK(cpu.fault_address == 0x020000 && cpu.pc == 0xfffe);
	memory->page[0x200] = 0;

	// An absolute word carries into the next bank, including from $ff to $00.
	cpu = start(memory, false, 0, 0x8000);
	static const uint8_t words[] = {0xad, 0xff, 0xff, 0x8f, 0xff, 0xff, 0xff, 0xa5, 0x01};
	memcpy(memory->ram + 0x8000, words, sizeof words);
	cpu.dbr = 0x33;
	memory->ram[0x33ffff] = 0x82;
	memory->ram[0x340000] = 0x13;
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_BUDGET);
	CHECK(cpu.a == 0x1382);
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_BUDGET);
	CHECK(memory->ram[0xffffff] == 0x82 && memory->ram[0] == 0x13);
	cpu.d = 0xfffe;
	memory->ram[0xffff] = 0x26;
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_BUDGET);
	CHECK(cpu.a == 0x1326);

	cpu = start(memory, true, 0, 0x8000);
	static const uint8_t direct[] = {0xa1, 0xff, 0xb2, 0xff, 0xa7, 0xff, 0xb5, 0xff};
	memcpy(memory->ram + 0x8000, direct, sizeof direct);
	cpu.d = 0x2400;
	cpu.dbr = 5;
	memory->ram[0x24ff] = 0x10;
	memory->ram[0x2400] = 0x60;
	memory->ram[0x2500] = 0x70;
	memory->ram[0x2501] = 0x06;
	memory->ram[0x056010] = 0x93;
	memory->ram[0x067010] = 0x49;
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_BUDGET);
	CHECK(cpu.a == 0x93);
	cpu.d = 0x2401;
	memory->ram[0x050670] = 0x34;
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_BUDGET);
	CHECK(cpu.a == 0x34);
	cpu.d = 0x2400;
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_BUDGET);
	CHECK(cpu.a == 0x49);
	cpu.x = 1;
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_BUDGET);
	CHECK(cpu.a == 0x60);
	return true;
}

static bool move_budget(struct iigs_memory *memory)
{
	struct iigs_cpu cpu = start(memory, false, 2, 0x8000);
	static const uint8_t move[] = {0x54, 4, 3}; // MVN $03 -> $04
	memcpy(memory->ram + 0x028000, move, sizeof move);
	memory->ram[0x030000] = 0x13;
	memory->ram[0x030001] = 0x46;
	memory->ram[0x030002] = 0x72;
	memory->ram[0x040001] = 0;
	memory->ram[0x040002] = 0;
	cpu.a = 2;
	CHECK(iigs_cpu_run(&cpu, 6) == IIGS_STOP_BUDGET);
	CHECK(cpu.pc == 0x8000 && cpu.x == 1 && cpu.y == 1 && cpu.a == 1 && cpu.cycles == 7);
	CHECK(memory->ram[0x040000] == 0x13 && memory->ram[0x040001] == 0);

	put_word(memory, 0xffea, 0x6000);
	memory->ram[0x6000] = 0x40;
	cpu.nmi = true;
	CHECK(iigs_cpu_run(&cpu, 1) == IIGS_STOP_BUDGET);
	CHECK(!cpu.nmi && cpu.pc == 0x6000 && cpu.cycles == 15 && cpu.a == 1);
	CHECK(iigs_cpu_run(&cpu, 7) == IIGS_STOP_BUDGET);
	CHECK(cpu.pc == 0x8000 && cpu.pbr == 2 && memory->ram[0x040001] == 0);
	CHECK(iigs_cpu_run(&cpu, 8) == IIGS_STOP_BUDGET);
	CHECK(cpu.pc == 0x8003 && cpu.a == 0xffff && cpu.dbr == 4 && cpu.cycles == 36);
	CHECK(memory->ram[0x040001] == 0x46 && memory->ram[0x040002] == 0x72);
	return true;
}

int main(void)
{
	struct iigs_memory memory;
	if (!iigs_memory_init(&memory))
		return EXIT_FAILURE;
	bool ok = reset(&memory) && interrupts(&memory) && wait_for_interrupt(&memory) &&
		traps(&memory) && memory_pages(&memory) && wrapping(&memory) && move_budget(&memory);
	iigs_memory_free(&memory);
	return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
