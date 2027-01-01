// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Interrupts of the lines of the super high-resolution screen: a guest program installs a routine with SetVector and turns them on, and the
// test looks at which lines the routine was called, by the counter of the beam that it can read.

#include "iigs_scan.h"
#include "iigs_test.h"
#include "iigs_tools.h"

#include <string.h>

enum { CODE = 0x030000, ROUTINE = 0x031000, LOG = 0x032000, BYTES = 0xe19d00, FRAME = IIGS_CYCLES_FAST / 60 };

static struct iigs_memory memory;
static struct iigs_cpu cpu;
static struct iigs_hardware hardware;
static struct iigs_dispatch dispatch;

static const uint8_t begin[] = {
	0xf4, 0x0a, 0, 0xf4, ROUTINE >> 16, 0, 0xf4, 0, ROUTINE >> 8 & 0xff, 0xa2, 3, 0x10, 0x22, 0, 0, 0xe1, /* SetVector */
	0xf4, 0x0c, 0, 0xa2, 3, 0x23, 0x22, 0, 0, 0xe1,                                                     /* IntSource */
};
/* PHB, PHK, PLB, LDX count; the counter of the beam, the register $C023, the status and the direct page + data bank in the log */
#define LOOK 0x8b, 0x4b, 0xab, 0xae, 0, 0x20, 0xaf, 0x2f, 0xc0, 0xe0, 0x0a, 0xaf, 0x2e, 0xc0, 0xe0, 0x2a, 0x9f, 0, 0x21, 3, \
	0xaf, 0x23, 0xc0, 0xe0, 0x9f, 0, 0x22, 3, 0x08, 0x68, 0x9f, 0, 0x23, 3, 0x7b, 0x9f, 0, 0x24, 3, 0xe8, 0x8e, 0, 0x20, 0xab
static const uint8_t quiet[] = {LOOK, 0x18, 0x6b};
static const uint8_t ends[] = {0xa9, 0xdf, 0x8f, 0x32, 0xc0, 0xe0, LOOK, 0x18, 0x6b}; /* writes $C032 first */
static const uint8_t around[] = {0xe6, 0x72, 0x80, 0xfc};                             /* INC $72, again and again */
static const uint8_t around_off[] = {0x78, 0xe6, 0x72, 0x80, 0xfc};                   /* the same with interrupts off */
static const uint8_t waits[] = {0xcb, 0xe6, 0x72, 0x80, 0xfb};                        /* WAI, INC $72 */

static void start(const uint8_t *loop, size_t loop_size, const uint8_t *routine, size_t size)
{
	iigs_hardware_install(&hardware, &memory, &cpu);
	iigs_cpu_reset(&cpu, &memory);
	iigs_dispatch_install(&dispatch, &cpu);
	dispatch.guest_depth = 0;
	cpu.e = false;
	cpu.p = 0;
	cpu.s = 0x1fff;
	cpu.d = 0x100;
	cpu.pbr = CODE >> 16;
	cpu.pc = 0;
	cpu.cycles = 0;
	cpu.fault_address = 0;
	memset(memory.ram + LOG, 0, 0x600);
	memset(memory.ram + BYTES, 0, 200);
	memory.ram[0x172] = 0;
	memcpy(memory.ram + CODE, begin, sizeof(begin));
	memcpy(memory.ram + CODE + sizeof(begin), loop, loop_size);
	memcpy(memory.ram + ROUTINE, routine, size);
	/* The interrupts that a program turns on begin with the next run. The frames are to begin with the beam at the top. */
	CHECK(iigs_scan_run(&dispatch, &cpu, &hardware, 200) != IIGS_STOP_TRAP && hardware.scan_enabled);
	hardware.new_video |= 0x80;
	cpu.cycles = hardware.scan_seen = 0;
	memory.ram[0x172] = 0;
}

#define START(loop, routine) start(loop, sizeof(loop), routine, sizeof(routine))

static enum iigs_stop frame(void)
{
	memory.ram[LOG] = 0;
	return iigs_scan_run(&dispatch, &cpu, &hardware, FRAME);
}

static unsigned count(void)
{
	return memory.ram[LOG];
}

static unsigned line(unsigned i)
{
	return memory.ram[LOG + 0x100 + i];
}

static void ask(unsigned y, bool on)
{
	memory.ram[BYTES + y] = on ? 0xc0 : 0x80;
}

int main(void)
{
	CHECK(iigs_memory_init(&memory));
	iigs_hardware_install(&hardware, &memory, &cpu);
	iigs_cpu_reset(&cpu, &memory);
	iigs_dispatch_install(&dispatch, &cpu);
	dispatch.mm = iigs_mm_create(&memory);
	dispatch.tools = iigs_tools_create((struct iigs_tools_host){0}, NULL);
	CHECK(dispatch.mm && dispatch.tools);

	/* Each line that asks, in order and where the beam is there; the program's registers stay as they are. */
	START(around, quiet);
	ask(0, true), ask(80, true), ask(199, true);
	CHECK(frame() == IIGS_STOP_BUDGET && hardware.scan_enabled);
	CHECK(count() == 3 && line(0) == 0 && line(1) == 80 && line(2) == 199);
	CHECK(memory.ram[LOG + 0x200] == 0xa2); /* an interrupt, of a line, and they are on */
	CHECK((memory.ram[LOG + 0x300] & (IIGS_P_M | IIGS_P_X | IIGS_P_I | IIGS_P_D)) == (IIGS_P_M | IIGS_P_X | IIGS_P_I) && !memory.ram[LOG + 0x400]);
	CHECK(cpu.d == 0x100 && cpu.s == 0x1fff && !(cpu.p & (IIGS_P_I | IIGS_P_M)) && !dispatch.guest_depth && memory.ram[0x172]);
	CHECK(!hardware.scan_line && !hardware.scan_served);
	/* The program changes the bytes as it runs. */
	ask(80, false), ask(120, true);
	CHECK(frame() == IIGS_STOP_BUDGET && count() == 3 && line(1) == 120);
	/* no super high-resolution screen, no lines */
	hardware.new_video &= 0x7f;
	CHECK(frame() == IIGS_STOP_BUDGET && !count());
	hardware.new_video |= 0x80;
	/* off and on by the register */
	memory.io_write(memory.context, 0xe0c023, 0);
	CHECK(frame() == IIGS_STOP_BUDGET && !count());
	memory.io_write(memory.context, 0xe0c023, 2);
	CHECK(frame() == IIGS_STOP_BUDGET && count() == 3);
	/* The auxiliary memory is in the place of the program's: the interrupt waits. */
	iigs_hardware_set_state(&hardware, iigs_hardware_state(&hardware) | 0x20);
	CHECK(frame() == IIGS_STOP_BUDGET && !count() && hardware.scan_line);
	iigs_hardware_set_state(&hardware, iigs_hardware_state(&hardware) & 0x4f);
	CHECK(frame() == IIGS_STOP_BUDGET && count() == 4);

	/* All lines: the routine is short enough for each of them. */
	START(around, ends);
	for (unsigned y = 0; y < 200; ++y)
		ask(y, true);
	CHECK(frame() == IIGS_STOP_BUDGET && count() == 200 && line(0) == 0 && line(199) == 199);

	/* Interrupts off: nothing but the bit in the register, and the routine runs once when they are on again. */
	START(around_off, quiet);
	ask(10, true), ask(20, true);
	CHECK(frame() == IIGS_STOP_BUDGET && !count() && hardware.scan_line);
	cpu.p &= (uint8_t)~IIGS_P_I;
	CHECK(iigs_scan_run(&dispatch, &cpu, &hardware, 500) == IIGS_STOP_BUDGET && count() == 1 && !hardware.scan_line);

	/* A program that waits for interrupts goes on once for each, and the rest of the frame passes. */
	START(waits, quiet);
	ask(10, true), ask(150, true);
	CHECK(frame() == IIGS_STOP_WAI && count() == 2 && line(0) == 10 && line(1) == 150 && memory.ram[0x172] == 2);
	CHECK(cpu.cycles >= FRAME && cpu.cycles < FRAME + 1000);

	/* A stopped processor stays so, and a stack that leads nowhere is told. */
	START(around, quiet);
	memory.ram[CODE + sizeof(begin)] = 0xdb;
	ask(10, true);
	CHECK(frame() == IIGS_STOP_STP && iigs_scan_run(&dispatch, &cpu, &hardware, FRAME) == IIGS_STOP_STP);
	START(around, quiet);
	ask(100, true);
	CHECK(iigs_scan_run(&dispatch, &cpu, &hardware, 1000) == IIGS_STOP_BUDGET);
	memory.page[0x1f] = IIGS_PAGE_UNMAPPED;
	CHECK(frame() == IIGS_STOP_TRAP && dispatch.result.stop == IIGS_DISPATCH_BAD_FRAME);

	iigs_tools_destroy(dispatch.tools);
	iigs_mm_destroy(dispatch.mm);
	iigs_memory_free(&memory);
	return 0;
}
