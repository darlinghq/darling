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

enum { U64, I8, I16, DOUBLE, FLOAT, FUNCTION, I32, CHAR, STRING, GREETING };
static const struct emu_hl_type types[] = {
	[U64] = { .kind = EMU_HL_UINT, .size = {0, 8}, .align = {0, 8} },
	[I8] = { .kind = EMU_HL_SINT, .size = {0, 1}, .align = {0, 1} },
	[I16] = { .kind = EMU_HL_SINT, .size = {0, 2}, .align = {0, 2} },
	[DOUBLE] = { .kind = EMU_HL_FLOAT, .size = {0, 8}, .align = {0, 8} },
	[FLOAT] = { .kind = EMU_HL_FLOAT, .size = {0, 4}, .align = {0, 4} },
	[FUNCTION] = { .kind = EMU_HL_FUNCTION, .ref = U64, .count = 20 },
	[I32] = { .kind = EMU_HL_SINT, .size = {0, 4}, .align = {0, 4} },
	[CHAR] = { .kind = EMU_HL_SINT, .flags = EMU_HL_F_CHAR, .size = {0, 1}, .align = {0, 1} },
	[STRING] = { .kind = EMU_HL_POINTER, .ref = CHAR, .flags = EMU_HL_F_CONST },
	[GREETING] = { .kind = EMU_HL_FUNCTION, .ref = STRING, .first = 20, .count = 1 },
};
static const struct emu_hl_type_layout guest_types[] = {
	[U64] = {8, 8}, [I8] = {1, 1}, [I16] = {2, 2}, [DOUBLE] = {8, 8}, [FLOAT] = {4, 4}, [I32] = {4, 4},
};
static const uint16_t params[] = {
	U64, U64, U64, U64, U64, U64, U64, U64, I8,
	DOUBLE, DOUBLE, DOUBLE, DOUBLE, DOUBLE, DOUBLE, DOUBLE, DOUBLE, I16, FLOAT, U64, I32,
};
static const struct emu_hl_func functions[] = {
	{ .name = "mixed_args", .type = FUNCTION },
	{ .name = "greeting", .type = GREETING, .ann_count = 1 },
};
static const struct emu_hl_ann annotations[] = { { .arg = 0, .kind = EMU_HL_A_STRING } };
static const bool unsupported[] = { false, false };
static const struct emu_hl_layout layout = {
	.types = guest_types, .unsupported_functions = unsupported,
};
static const struct emu_hl_library library = {
	.name = "arm64_hostlib_test", .soname = "libdarling-arm64-hostlib-test.so.1",
	.types = types, .ntypes = sizeof(types) / sizeof(types[0]), .params = params,
	.anns = annotations, .funcs = functions, .nfuncs = 2, .darwin_arm64 = &layout,
};
const struct emu_hl_library* const emu_hl_libraries[] = { &library };
const size_t emu_hl_library_count = 1;

const struct emu_hl_func* emu_hl_find(const char* name, const struct emu_hl_library** out)
{
	for (size_t i = 0; i < library.nfuncs; ++i) {
		if (strcmp(name, functions[i].name) == 0) {
			*out = &library;
			return &functions[i];
		}
	}
	return NULL;
}

int emu_hl_type_named(const struct emu_hl_library* lib, const char* name)
{
	(void)lib;
	(void)name;
	return -1;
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
	assert(emu_arm64_vm_write(&vm, function_name, functions[0].name, strlen(functions[0].name) + 1));

	// dlerror(): nothing before a failure, then the failure's message once, in guest memory.
	assert(!emu_arm64_hostlib_error(&vm));
	const uintptr_t unknown_name = page + 512;
	assert(emu_arm64_vm_write(&vm, unknown_name, "libdarling-no-such-library.so.1",
		sizeof("libdarling-no-such-library.so.1")));
	assert(!emu_arm64_hostlib_open(&vm, unknown_name));
	char message[256];
	uintptr_t error = emu_arm64_hostlib_error(&vm);
	assert(error && emu_arm64_vm_read_string(&vm, error, message, sizeof(message)) == 0);
	assert(strstr(message, "libdarling-no-such-library.so.1"));
	assert(!emu_arm64_hostlib_error(&vm));

	const uintptr_t token = emu_arm64_hostlib_open(&vm, library_name);
	assert(token);
	assert(emu_arm64_hostlib_open(&vm, library_name) == token);
	assert(!emu_arm64_hostlib_error(&vm));
	assert(!emu_arm64_hostlib_symbol(&vm, 0, function_name));
	error = emu_arm64_hostlib_error(&vm);
	assert(error && emu_arm64_vm_read_string(&vm, error, message, sizeof(message)) == 0);
	assert(strstr(message, functions[0].name));
	assert(!emu_arm64_hostlib_symbol(&vm, token, 1));
	assert(emu_arm64_hostlib_error(&vm));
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
	assert(emu_arm64_hostlib_dispatch(&vm, &state, stub, &fault, NULL) == -ENOSYS);
	assert(emu_arm64_hostlib_dispatch(&vm, &state, svc, &fault, NULL) == 0);
	assert(state.x[0] == 204 + 25 * 285 + 224 + 17 + 300);

	state.sp = 16;
	assert(emu_arm64_hostlib_dispatch(&vm, &state, svc, &fault, NULL) == -EFAULT && fault == 16);

	assert(emu_arm64_vm_write(&vm, function_name, functions[1].name, strlen(functions[1].name) + 1));
	const uintptr_t greeting = emu_arm64_hostlib_symbol(&vm, token, function_name) + 2 * sizeof(uint32_t);
	state.x[8]++;
	state.x[0] = 0;
	assert(emu_arm64_hostlib_dispatch(&vm, &state, greeting, &fault, NULL) == 0 && !state.x[0]);
	state.x[0] = 1;
	assert(emu_arm64_hostlib_dispatch(&vm, &state, greeting, &fault, NULL) == 0 && state.x[0]);
	const uintptr_t former = state.x[0];
	char text[64];
	assert(!emu_arm64_vm_read_string(&vm, former, text, sizeof(text)) && !strcmp(text, "Darwin ARM64 guest"));
	assert(!emu_arm64_vm_access(&vm, former, 1, PROT_WRITE));
	state.x[0] = 1;
	assert(emu_arm64_hostlib_dispatch(&vm, &state, greeting, &fault, NULL) == 0 && state.x[0] == former);

	const long replacement = emu_arm64_vm_map(&vm, former, sizeof("replacement"), PROT_READ | PROT_WRITE,
		MAP_FIXED | MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	assert(replacement > 0 && (uintptr_t)replacement == former);
	assert(emu_arm64_vm_write(&vm, former, "replacement", sizeof("replacement")));
	state.x[0] = 1;
	assert(emu_arm64_hostlib_dispatch(&vm, &state, greeting, &fault, NULL) == 0 && state.x[0] && state.x[0] != former);
	assert(!emu_arm64_vm_read_string(&vm, former, text, sizeof(text)) && !strcmp(text, "replacement"));
	assert(!emu_arm64_vm_read_string(&vm, state.x[0], text, sizeof(text)) && !strcmp(text, "Darwin ARM64 guest"));
	return 0;
}
