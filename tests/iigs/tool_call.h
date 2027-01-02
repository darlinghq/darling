// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Tool calls as a program makes them, with pushed parameters and a JSL to the dispatcher, for the tests of single tool sets
#ifndef IIGS_TOOL_CALL_H
#define IIGS_TOOL_CALL_H

#include "iigs_handlers.h"
#include "iigs_test.h"

#define CODE 0x020000u
#define DATA 0x021000u /* parameter records of the tests, 28 KB */
#define STACK 0x3fffu

static struct machine m;
static struct iigs_dispatch dispatch;
static uint16_t tool_error;     /* of the last call */
static uint8_t tool_answer[16]; /* what it left on the stack */

static uint32_t call_tool(uint16_t number, const uint32_t *arguments)
{
	const struct iigs_call *row = iigs_call_lookup(IIGS_CALL_TOOL, number);
	uint8_t code[256];
	unsigned at = 0;
	if (!row) {
		fprintf(stderr, "no call %04x\n", number);
		exit(1);
	}
	for (unsigned i = 0; i < row->result_bytes; i += 2) {
		code[at++] = 0xf4; /* PEA */
		code[at++] = 0;
		code[at++] = 0;
	}
	for (unsigned i = 0; i < row->parameter_count; ++i) {
		for (int part = row->parameter_bytes[i] - 2; part >= 0; part -= 2) {
			code[at++] = 0xf4;
			code[at++] = (uint8_t)(arguments[i] >> (8 * part));
			code[at++] = (uint8_t)(arguments[i] >> (8 * part + 8));
		}
	}
	const uint8_t tail[] = {0xa2, (uint8_t)number, (uint8_t)(number >> 8), 0x22, 0, 0, 0xe1, 0xdb}; /* LDX, JSL $E10000, STP */
	memcpy(code + at, tail, sizeof(tail));
	CHECK(iigs_guest_write(m.memory, CODE, code, at + (uint32_t)sizeof(tail)));
	struct iigs_cpu cpu = {.memory = m.memory, .s = STACK, .pc = (uint16_t)CODE, .pbr = CODE >> 16, .dbr = CODE >> 16};
	iigs_dispatch_install(&dispatch, &cpu);
	if (iigs_cpu_run(&cpu, 1000000) != IIGS_STOP_STP || cpu.s != STACK - row->result_bytes) {
		fprintf(stderr, "%s: stopped, dispatcher %d, stack %04x\n", row->name, (int)dispatch.result.stop, cpu.s);
		exit(1);
	}
	tool_error = cpu.p & IIGS_P_C ? cpu.a : 0;
	memset(tool_answer, 0, sizeof(tool_answer));
	CHECK(iigs_guest_read(m.memory, STACK + 1u - row->result_bytes, tool_answer, row->result_bytes));
	return iigs_read(tool_answer, row->result_bytes < 4 ? row->result_bytes : 4);
}
#define TOOL(number, ...) call_tool(number, (const uint32_t[]){__VA_ARGS__ __VA_OPT__(,) 0})

static void start_machine(void)
{
	uint32_t handle;
	m = machine();
	dispatch.mm = m.mm;
	const uint16_t attributes = IIGS_MM_LOCKED | IIGS_MM_FIXED | IIGS_MM_ADDRESS;
	CHECK(iigs_mm_allocate(m.mm, 0x3000, m.id, attributes, 0x1000, &handle) == 0);
	CHECK(iigs_mm_allocate(m.mm, 0x20000, m.id, attributes, CODE, &handle) == 0);
}

static inline void put_words(uint32_t address, const int *values, size_t count)
{
	uint8_t bytes[2];
	for (uint32_t i = 0; i < count; ++i) {
		iigs_write(bytes, 2, (uint16_t)values[i]);
		CHECK(iigs_guest_write(m.memory, address + 2 * i, bytes, 2));
	}
}
#define WORDS(address, ...) put_words(address, (const int[]){__VA_ARGS__}, sizeof((const int[]){__VA_ARGS__}) / sizeof(int))

static inline int get_word(uint32_t address)
{
	return (int16_t)iigs_read(m.memory->ram + address, 2);
}

/* A rectangle at DATA */
static inline uint32_t rectangle_at(int top, int left, int bottom, int right)
{
	WORDS(DATA, top, left, bottom, right);
	return DATA;
}

/* Each function of a tool set has a row, and each of its rows a handler. */
static inline void check_rows(uint8_t number, unsigned count)
{
	unsigned rows = 0;
	for (unsigned function = 1; function < 256; ++function) {
		const struct iigs_call *row = iigs_call_lookup(IIGS_CALL_TOOL, (uint16_t)(function << 8 | number));
		CHECK(!row || iigs_handler_for(&dispatch, row));
		rows += row != NULL;
	}
	CHECK(rows == count);
	const struct iigs_handler_table *table = dispatch.toolsets[number].handlers;
	for (size_t function = 0; function < table->count; ++function)
		CHECK(!table->handlers[function] || iigs_call_lookup(IIGS_CALL_TOOL, (uint16_t)(function << 8 | number)));
}

#endif
