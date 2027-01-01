// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Calls of tool sets, each made by a small guest program, for the tests of the tool sets. CALLER is where the macros find the struct
// caller, in the function that uses them.
#ifndef IIGS_TOOL_TEST_H
#define IIGS_TOOL_TEST_H

#include "iigs_os.h"
#include "iigs_test.h"
#include "iigs_tools_internal.h"

#define ENTRY 0x030000u
#define TOOL_STACK 0x5fffu

enum test_case { NORMAL = 1, EDGE = 2 };

struct caller {
	struct iigs_memory *memory;
	struct iigs_cpu cpu;
	struct iigs_dispatch dispatch;
	bool alternate; /* use the vector for calls from a routine */
	uint8_t coverage[256][256]; /* function, tool set */
	unsigned calls;
};

struct outcome {
	enum iigs_stop cpu_stop;
	enum iigs_dispatch_stop stop;
	uint16_t selector, error;
	uint8_t bytes[128];
};

static inline void put(struct caller *c, uint32_t address, unsigned size, uint32_t value)
{
	uint8_t bytes[4];
	iigs_write(bytes, size, value);
	CHECK(iigs_guest_write(c->memory, address, bytes, size));
}

static inline struct outcome execute(struct caller *c, enum iigs_call_family family, uint16_t number,
	const struct iigs_call *sig, const uint32_t *args)
{
	uint8_t *ram = c->memory->ram;
	iigs_cpu_reset(&c->cpu, c->memory);
	iigs_dispatch_install(&c->dispatch, &c->cpu);
	c->cpu.e = false;
	c->cpu.p = 0;
	c->cpu.s = TOOL_STACK;
	c->cpu.x = number;
	c->cpu.pc = (uint16_t)ENTRY;
	c->cpu.pbr = c->cpu.dbr = (uint8_t)(ENTRY >> 16);
	unsigned whole = sig->result_bytes;
	c->cpu.s = (uint16_t)(c->cpu.s - whole);
	memset(ram + c->cpu.s + 1, 0, whole);
	for (unsigned i = 0; i < sig->parameter_count; ++i) {
		unsigned size = sig->parameter_bytes[i];
		c->cpu.s = (uint16_t)(c->cpu.s - size);
		iigs_write(ram + c->cpu.s + 1, size, args[i]);
	}
	uint8_t vector = family == IIGS_CALL_USER ? 8 : 0;
	if (c->alternate) {
		/* the return address of the routine that makes the call */
		c->cpu.s -= 3;
		iigs_write(ram + c->cpu.s + 1, 3, ENTRY + 3);
		vector |= 4;
	}
	const uint8_t code[] = {0x22, vector, 0, 0xe1, 0xdb};
	memcpy(ram + ENTRY, code, sizeof(code));
	struct outcome out = {.selector = number};
	out.cpu_stop = iigs_cpu_run(&c->cpu, 20000);
	out.stop = c->dispatch.result.stop;
	out.error = out.cpu_stop == IIGS_STOP_STP ? c->cpu.a : c->dispatch.result.error;
	memcpy(out.bytes, ram + TOOL_STACK + 1 - whole, whole);
	++c->calls;
	if (out.cpu_stop == IIGS_STOP_STP) {
		uint16_t expected = (uint16_t)(TOOL_STACK - whole - (c->alternate ? 3 : 0));
		CHECK(c->cpu.s == expected);
		CHECK(!!(c->cpu.p & IIGS_P_C) == !!out.error);
	}
	return out;
}

static inline struct outcome run(struct caller *c, uint16_t number, enum test_case test,
	const uint32_t *args, size_t count)
{
	const struct iigs_call *sig = iigs_call_lookup(IIGS_CALL_TOOL, number);
	CHECK(sig && sig->parameter_count == count);
	c->coverage[number >> 8][number & 0xff] |= (uint8_t)test;
	return execute(c, IIGS_CALL_TOOL, number, sig, args);
}

static inline uint32_t ok_impl(struct outcome out, unsigned size)
{
	if (out.cpu_stop != IIGS_STOP_STP || out.stop != IIGS_DISPATCH_NONE || out.error)
		fprintf(stderr, "%04x stopped with CPU state %d, dispatch state %d, error %04x\n",
			out.selector, out.cpu_stop, out.stop, out.error);
	CHECK(out.cpu_stop == IIGS_STOP_STP && out.stop == IIGS_DISPATCH_NONE && !out.error);
	return iigs_read(out.bytes, size);
}

static inline void error_impl(struct outcome out, uint16_t error)
{
	if (out.cpu_stop != IIGS_STOP_STP || out.error != error)
		fprintf(stderr, "%04x stopped with CPU state %d, dispatch state %d, error %04x instead of %04x\n",
			out.selector, out.cpu_stop, out.stop, out.error, error);
	CHECK(out.cpu_stop == IIGS_STOP_STP && out.stop == IIGS_DISPATCH_NONE && out.error == error);
}

static inline void stopped_impl(struct outcome out, enum iigs_dispatch_stop stop)
{
	CHECK(out.cpu_stop == IIGS_STOP_TRAP && out.stop == stop);
}

#define TOOL_ARGS(...) ((const uint32_t[]){0, ##__VA_ARGS__})
#define RUN(n, t, ...) run(CALLER, 0x##n, t, TOOL_ARGS(__VA_ARGS__) + 1, \
	sizeof(TOOL_ARGS(__VA_ARGS__)) / sizeof(uint32_t) - 1)
#define OK(n, t, ...) ok_impl(RUN(n, t, ##__VA_ARGS__), 4)
#define ERR(n, t, e, ...) error_impl(RUN(n, t, ##__VA_ARGS__), e)
#define STOP(n, t, s, ...) stopped_impl(RUN(n, t, ##__VA_ARGS__), s)

static inline void check_coverage(const struct caller *c, unsigned set)
{
	unsigned covered = 0;
	for (unsigned function = 1; function < 256; ++function) {
		const struct iigs_call *call = iigs_call_lookup(IIGS_CALL_TOOL, (uint16_t)(function << 8 | set));
		if (!call)
			continue;
		if (c->coverage[function][set] != (NORMAL | EDGE))
			fprintf(stderr, "%04x %s has missing cases\n", call->number, call->name);
		CHECK(c->coverage[function][set] == (NORMAL | EDGE));
		++covered;
	}
	printf("Tool set %02x: %u functions with normal and edge cases, %u calls\n", set, covered, c->calls);
}

/* 50,000 calls of a tool set from a function number on, with random parameters. Many of the addresses are near the end of memory. */
static inline void random_calls(struct caller *c, unsigned set, unsigned from)
{
	uint32_t seed = 0x1234af7b + set;
	unsigned made = 0;
	while (made < 50000) {
		unsigned function = from + random_value(&seed) % (256 - from);
		const struct iigs_call *call = iigs_call_lookup(IIGS_CALL_TOOL, (uint16_t)(function << 8 | set));
		if (!call)
			continue;
		uint32_t args[32];
		for (unsigned i = 0; i < call->parameter_count; ++i) {
			uint32_t value = args[i] = random_value(&seed);
			if (call->parameter_bytes[i] == 4 && value % 3 < 2)
				args[i] = value % 3 ? IIGS_RAM_SIZE - (value & 0xff) + 32 : value & 0xffffff;
		}
		c->memory->ram[IIGS_RAM_SIZE - 1 - (random_value(&seed) & 0xff)] = (uint8_t)random_value(&seed);
		c->alternate = random_value(&seed) & 1;
		(void)execute(c, IIGS_CALL_TOOL, call->number, call, args);
		/* A routine of the guest at a random address may run until the budget is used up. */
		c->dispatch.guest_depth = 0;
		iigs_resources_abandon(&c->dispatch);
		iigs_desk_abandon(&c->dispatch);
		++made;
	}
}

#endif
