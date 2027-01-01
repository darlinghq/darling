// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Scheduler: tasks of a program that wait for the busy flag, and the two vectors that change it
#include "tool_call.h"
#include "iigs_os.h"
#include "iigs_tools.h"

#define COUNT (DATA + 0x100) /* how many tasks have run, and the letters of these */
#define TASKS (DATA + 0x200)
#define BUSY_FLAG 0xe100ffu
#define MORE 0xe10064u
#define LESS 0xe10068u

/* A task that writes its letter down. It needs registers of 16 bits. */
static uint32_t task(char letter)
{
	const uint32_t address = TASKS + 0x20u * (unsigned)(letter - 'a');
	const uint8_t code[] = {
		0xaf, COUNT & 0xff, COUNT >> 8 & 0xff, COUNT >> 16, /* LDA COUNT */
		0xaa, 0x1a,                                         /* TAX, INC */
		0x8f, COUNT & 0xff, COUNT >> 8 & 0xff, COUNT >> 16, /* STA COUNT */
		0xa9, (uint8_t)letter, 0,                           /* LDA #letter */
		0x9f, (COUNT + 2) & 0xff, COUNT >> 8 & 0xff, COUNT >> 16, /* STA COUNT+2,X */
		0xa0, 0x34, 0x12, 0x6b,                             /* LDY #$1234, RTL */
	};
	CHECK(iigs_guest_write(m.memory, address, code, sizeof(code)));
	return address;
}

/* JSL to a vector, with registers that it has to leave alone */
static void vector(uint32_t address, bool narrow)
{
	const uint8_t code[] = {0x22, (uint8_t)address, (uint8_t)(address >> 8), (uint8_t)(address >> 16), 0xdb};
	const uint8_t flags = narrow ? IIGS_P_M | IIGS_P_X : 0;
	CHECK(iigs_guest_write(m.memory, CODE, code, sizeof(code)));
	struct iigs_cpu cpu = {.memory = m.memory, .s = STACK, .pc = (uint16_t)CODE, .pbr = CODE >> 16, .dbr = CODE >> 16, .a = 1, .x = 2, .y = 3,
		.p = flags};
	iigs_dispatch_install(&dispatch, &cpu);
	CHECK(iigs_cpu_run(&cpu, 1000000) == IIGS_STOP_STP);
	CHECK(cpu.s == STACK && cpu.a == 1 && cpu.x == 2 && cpu.y == 3 && !cpu.e && (cpu.p & (IIGS_P_M | IIGS_P_X)) == flags);
}

static const char *done(void)
{
	return (const char *)m.memory->ram + COUNT + 2;
}

static void start_over(void)
{
	memset(m.memory->ram + COUNT, 0, 32);
}

int main(void)
{
	static struct iigs_os *os;
	start_machine();
	dispatch.os = os = iigs_os_create();
	CHECK(dispatch.tools = iigs_tools_create((struct iigs_tools_host){0}, NULL));
	for (unsigned function = 1; function < 256; ++function) {
		const struct iigs_call *row = iigs_call_lookup(IIGS_CALL_TOOL, (uint16_t)(function << 8 | 7));
		CHECK(!row || iigs_handler_for(&dispatch, row));
	}

	CHECK(TOOL(0x0407) == 0x0300 && TOOL(0x0607) == 0xffff);
	TOOL(0x0307);
	CHECK(TOOL(0x0607) == 0);
	TOOL(0x0207);
	CHECK(TOOL(0x0607) == 0xffff);

	/* Nothing is busy. */
	CHECK(TOOL(0x0907, task('a')) == 0xffff && !tool_error && !strcmp(done(), "a"));

	/* Two modules, one in the other: the tasks run when the outer one is left, in the order in which they were posted. */
	start_over();
	vector(MORE, false);
	CHECK(m.memory->ram[BUSY_FLAG] == 1);
	vector(MORE, true);
	CHECK(m.memory->ram[BUSY_FLAG] == 2);
	for (char letter = 'a'; letter < 'e'; ++letter)
		CHECK(TOOL(0x0907, task(letter)) == 0xffff);
	CHECK(TOOL(0x0907, task('e')) == 0 && !tool_error); /* space for four */
	vector(LESS, false);
	CHECK(!strcmp(done(), "") && m.memory->ram[BUSY_FLAG] == 1);
	vector(LESS, true);
	CHECK(!strcmp(done(), "abcd") && m.memory->ram[BUSY_FLAG] == 0);
	vector(LESS, false);
	CHECK(!strcmp(done(), "abcd") && m.memory->ram[BUSY_FLAG] == 0);

	/* A task that is busy itself makes the next one wait. */
	start_over();
	const uint32_t stubborn = TASKS + 0x100;
	const uint8_t code[] = {0x22, MORE & 0xff, MORE >> 8 & 0xff, MORE >> 16, 0x6b}; /* JSL, RTL */
	CHECK(iigs_guest_write(m.memory, stubborn, code, sizeof(code)));
	vector(MORE, false);
	CHECK(TOOL(0x0907, stubborn) == 0xffff && TOOL(0x0907, task('b')) == 0xffff);
	vector(LESS, false);
	CHECK(!strcmp(done(), "") && m.memory->ram[BUSY_FLAG] == 1);
	vector(LESS, false);
	CHECK(!strcmp(done(), "b"));

	/* SchFlush and SchReset */
	start_over();
	for (unsigned i = 0; i < 2; ++i) {
		vector(MORE, false);
		CHECK(TOOL(0x0907, task('a')) == 0xffff);
		TOOL(i ? 0x0507 : 0x0a07);
		CHECK(m.memory->ram[BUSY_FLAG] == !i);
		vector(LESS, false);
		CHECK(!strcmp(done(), ""));
	}

	CHECK(TOOL(0x0907, 0) == 0);

	iigs_tools_destroy(dispatch.tools);
	iigs_os_destroy(os);
	destroy(&m);
	return 0;
}
