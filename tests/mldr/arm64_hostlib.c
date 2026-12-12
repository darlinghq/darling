/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "emu_arm64_hostlib.h"
#include "emu_arm64_vm.h"
#include "emu_bridge.h"
#include "emu_hostlib.h"

#include <assert.h>
#include <errno.h>
#include <string.h>
#include <sys/mman.h>

enum { U64, I8, I16, DOUBLE, FLOAT, FUNCTION };
static const struct emu_hl_type types[] = {
	[U64] = { .kind = EMU_HL_UINT, .size = {0, 8}, .align = {0, 8} },
	[I8] = { .kind = EMU_HL_SINT, .size = {0, 1}, .align = {0, 1} },
	[I16] = { .kind = EMU_HL_SINT, .size = {0, 2}, .align = {0, 2} },
	[DOUBLE] = { .kind = EMU_HL_FLOAT, .size = {0, 8}, .align = {0, 8} },
	[FLOAT] = { .kind = EMU_HL_FLOAT, .size = {0, 4}, .align = {0, 4} },
	[FUNCTION] = { .kind = EMU_HL_FUNCTION, .ref = U64, .count = 20 },
};
static const struct emu_hl_type_layout guest_types[] = {
	[U64] = {8, 8}, [I8] = {1, 1}, [I16] = {2, 2}, [DOUBLE] = {8, 8}, [FLOAT] = {4, 4},
};
static const uint16_t params[] = {
	U64, U64, U64, U64, U64, U64, U64, U64, I8,
	DOUBLE, DOUBLE, DOUBLE, DOUBLE, DOUBLE, DOUBLE, DOUBLE, DOUBLE, I16, FLOAT, U64,
};
static const struct emu_hl_func function = { .name = "mixed_args", .type = FUNCTION };
static const bool unsupported[] = { false };
static const struct emu_hl_layout layout = {
	.types = guest_types, .unsupported_functions = unsupported,
};
static const struct emu_hl_library library = {
	.name = "arm64_hostlib_test", .soname = "libdarling-arm64-hostlib-test.so.1",
	.types = types, .ntypes = sizeof(types) / sizeof(types[0]), .params = params,
	.funcs = &function, .nfuncs = 1, .darwin_arm64 = &layout,
};
const struct emu_hl_library* const emu_hl_libraries[] = { &library };
const size_t emu_hl_library_count = 1;

const struct emu_hl_func* emu_hl_find(const char* name, const struct emu_hl_library** out)
{
	if (strcmp(name, function.name) != 0)
		return NULL;
	*out = &library;
	return &function;
}

int main(void)
{
	struct emu_arm64_vm vm = EMU_ARM64_VM_INITIALIZER;
	const long page = emu_arm64_vm_map(&vm, 0, EMU_ARM64_PAGE_SIZE, PROT_READ | PROT_WRITE,
		MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	assert(page > 0);
	const uintptr_t library_name = page + 256;
	const uintptr_t function_name = page + 384;
	assert(emu_arm64_vm_write(&vm, library_name, library.soname, strlen(library.soname) + 1));
	assert(emu_arm64_vm_write(&vm, function_name, function.name, strlen(function.name) + 1));

	const uintptr_t token = emu_arm64_hostlib_open(&vm, library_name);
	assert(token);
	assert(emu_arm64_hostlib_open(&vm, library_name) == token);
	assert(!emu_arm64_hostlib_symbol(&vm, 0, function_name));
	assert(!emu_arm64_hostlib_symbol(&vm, token, 1));
	const uintptr_t stub = emu_arm64_hostlib_symbol(&vm, token, function_name);
	assert(stub && emu_arm64_hostlib_symbol(&vm, token, function_name) == stub);
	assert(emu_arm64_vm_access(&vm, stub, sizeof(uint32_t), PROT_EXEC));
	assert(!emu_arm64_vm_access(&vm, stub, sizeof(uint32_t), PROT_WRITE));

	struct darling_emu_arm64_state state = { .sp = page };
	for (unsigned i = 0; i < 8; ++i) {
		state.x[i] = i + 1;
		const double value = (i + 1) / 4.0;
		memcpy(&state.v[i][0], &value, sizeof(value));
	}
	state.x[8] = DARLING_EMU_DLSYM_SYSCALL_BASE;
	const int8_t i = -7;
	const int16_t j = -17;
	const float f9 = 2.25f;
	const uint64_t tail = 300;
	assert(emu_arm64_vm_write(&vm, page, &i, sizeof(i)));
	assert(emu_arm64_vm_write(&vm, page + 2, &j, sizeof(j)));
	assert(emu_arm64_vm_write(&vm, page + 4, &f9, sizeof(f9)));
	assert(emu_arm64_vm_write(&vm, page + 8, &tail, sizeof(tail)));
	uintptr_t fault;
	const uintptr_t svc = stub + 2 * sizeof(uint32_t);
	assert(emu_arm64_hostlib_dispatch(&vm, &state, stub, &fault) == -ENOSYS);
	assert(emu_arm64_hostlib_dispatch(&vm, &state, svc, &fault) == 0);
	assert(state.x[0] == 204 + 25 * 285 + 224 + 17 + 300);

	state.sp = 16;
	assert(emu_arm64_hostlib_dispatch(&vm, &state, svc, &fault) == -EFAULT && fault == 16);
	return 0;
}
