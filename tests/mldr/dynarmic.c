/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "emu_arm64_backend.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
		exit(1); \
	} \
} while (0)

enum { CODE = 0x1000, DATA = 0x2000 };

struct memory {
	uint32_t code[16];
	uint64_t data;
};

static bool read_memory(void* context, uint64_t address, void* data, size_t size, bool execute)
{
	struct memory* memory = context;
	if (address >= CODE && size <= sizeof(memory->code) &&
		address - CODE <= sizeof(memory->code) - size) {
		memcpy(data, (const char*)memory->code + (address - CODE), size);
		return true;
	}
	if (!execute && address == DATA && size == sizeof(memory->data)) {
		memcpy(data, &memory->data, size);
		return true;
	}
	return false;
}

static bool write_memory(void* context, uint64_t address, const void* data, size_t size)
{
	struct memory* memory = context;
	if (address != DATA || size != sizeof(memory->data))
		return false;
	memcpy(&memory->data, data, size);
	return true;
}

static enum darling_emu_arm64_exchange compare_exchange(void* context, uint64_t address,
	const void* expected, const void* replacement, size_t size)
{
	struct memory* memory = context;
	if (address != DATA || size != sizeof(memory->data))
		return DARLING_EMU_ARM64_EXCHANGE_FAULT;
	if (memcmp(expected, &memory->data, size))
		return DARLING_EMU_ARM64_MISMATCH;
	memcpy(&memory->data, replacement, size);
	return DARLING_EMU_ARM64_EXCHANGED;
}

int main(void)
{
	struct memory memory = {
		.code = {
			0x91001c00, // add x0, x0, #7
			0xd53bd061, // mrs x1, tpidrro_el0
			0xf9000040, // str x0, [x2]
			0xd4001001, // svc #0x80
			0xf9400043, // ldr x3, [x2]
			0xd4000001, // svc #0
			0xc85f7c40, // ldxr x0, [x2]
			0x91000400, // add x0, x0, #1
			0xc8047c40, // stxr w4, x0, [x2]
			0xd4000001, // svc #0
			0xd4200000, // brk #0
		},
	};
	const struct darling_emu_arm64_memory callbacks = {&memory, read_memory, write_memory, compare_exchange};
	CHECK(darling_emu_arm64_abi_version() == DARLING_EMU_ARM64_ABI_VERSION);
	CHECK(!darling_emu_arm64_create(NULL));
	struct darling_emu_arm64* cpu = darling_emu_arm64_create(&callbacks);
	CHECK(cpu);

	struct darling_emu_arm64_state state = {.x = {35, 0, DATA}, .pc = CODE, .tpidrro = 0xcafe};
	struct darling_emu_arm64_exit stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && stop.immediate == 0x80);
	CHECK(stop.address == CODE + 12 && state.pc == CODE + 16);
	CHECK(state.x[0] == 42 && state.x[1] == state.tpidrro && memory.data == 42);

	state.x[2] = 0;
	stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_READ_FAULT && stop.address == 0);
	CHECK(state.pc == CODE + 16);

	state.x[2] = DATA;
	stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && stop.immediate == 0);
	CHECK(state.x[3] == 42 && state.pc == CODE + 24);

	stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC);
	CHECK(state.x[4] == 0 && memory.data == 43);

	stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_BREAKPOINT && stop.address == CODE + 40);
	state.pc = DATA;
	stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_FETCH_FAULT && stop.address == DATA);

	memory.code[0] = 0x91002000; // add x0, x0, #8
	darling_emu_arm64_invalidate(cpu, CODE, sizeof(memory.code[0]));
	state.pc = CODE;
	state.x[0] = 35;
	stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_SVC && memory.data == 43);

	state.pc = CODE + 8;
	state.x[2] = CODE;
	stop = darling_emu_arm64_run(cpu, &state);
	CHECK(stop.reason == DARLING_EMU_ARM64_WRITE_FAULT && stop.address == CODE);
	CHECK(state.pc == CODE + 8);

	darling_emu_arm64_destroy(cpu);
	return 0;
}
