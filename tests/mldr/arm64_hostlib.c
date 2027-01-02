/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// The ARM64 host-library bridge (emu_arm64_hostlib.c, emu_arm64_hostcall.c) against a fixture library: the Darwin
// AAPCS64 and System V conventions for scalars, aggregates by value and variadic arguments, guest functions the host
// calls, host functions the guest calls, structs the bridge converts, and host memory the guest reads and writes.
// The guest side is simulated: a call is set up in a register state, and the "guest functions" the host calls back
// are carried out by run_guest below.

#include "emu_arm64_hostlib.h"
#include "emu_arm64_hostcall.h"
#include "emu_arm64_vm.h"
#include "emu_bridge.h"
#include "emu_hostlib.h"

#include <assert.h>
#include <dlfcn.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

enum {
	U64, I8, I16, DOUBLE, FLOAT, FUNCTION, I32, CHAR, STRING, GREETING,
	I64, PAIR, VEC3, BIG, MIXED, ARR5,
	F_PAIR_VALUE, F_PAIR_MAKE, F_VEC3_SCALE, F_BIG_SUM, F_BIG_MAKE, F_MIXED_VALUE,
	CB_TYPE, CB_PTR, F_APPLY,
	GET_TYPE, GET_PTR, VOIDP, HO_TYPE, HO_PTR, F_HAND_OVER,
	OP_TYPE, OP_PTR, OPS, OPS_PTR, F_USE_OPS,
	SPAN, SPAN_CPTR, SPAN_PTR, F_SPAN_END, VOID, F_SPAN_GROW,
	F_SUM_LIST, CHARP, F_FORMAT, F_SUM_KINDS, F_PRINT_VALUE,
	NTYPES
};

// parameter lists, indexes into params[]
enum {
	P_MIXED = 0, P_GREETING = 20, P_PAIR_VALUE = 21, P_PAIR_MAKE = 22, P_VEC3_SCALE = 24, P_BIG_SUM = 26,
	P_BIG_MAKE = 28, P_MIXED_VALUE = 29, P_CB = 30, P_APPLY = 32, P_HO = 34, P_HAND_OVER = 36, P_OP = 38,
	P_USE_OPS = 39, P_SPAN_END = 41, P_SPAN_GROW = 42, P_SUM_LIST = 44, P_FORMAT = 45, P_SUM_KINDS = 48, P_PRINT_VALUE = 49,
	P_END = 51
};

// fields
enum { FL_PAIR = 0, FL_VEC3 = 2, FL_BIG = 5, FL_MIXED = 6, FL_OPS = 8, FL_SPAN = 10, FL_END = 12 };

#define SCALAR(k, s) { .kind = (k), .size = {0, (s)}, .align = {0, (s)} }
#define FN(r, f, n) { .kind = EMU_HL_FUNCTION, .ref = (r), .first = (f), .count = (n) }
#define PTR(r) { .kind = EMU_HL_POINTER, .ref = (r), .size = {0, 8}, .align = {0, 8} }
#define REC(f, n, s, a) { .kind = EMU_HL_STRUCT, .first = (f), .count = (n), .size = {0, (s)}, .align = {0, (a)} }

static const struct emu_hl_type types[NTYPES] = {
	[U64] = SCALAR(EMU_HL_UINT, 8), [I8] = SCALAR(EMU_HL_SINT, 1), [I16] = SCALAR(EMU_HL_SINT, 2),
	[DOUBLE] = SCALAR(EMU_HL_FLOAT, 8), [FLOAT] = SCALAR(EMU_HL_FLOAT, 4), [FUNCTION] = FN(U64, P_MIXED, 20),
	[I32] = SCALAR(EMU_HL_SINT, 4),
	[CHAR] = { .kind = EMU_HL_SINT, .flags = EMU_HL_F_CHAR, .size = {0, 1}, .align = {0, 1} },
	[STRING] = { .kind = EMU_HL_POINTER, .ref = CHAR, .flags = EMU_HL_F_CONST, .size = {0, 8}, .align = {0, 8} },
	[GREETING] = FN(STRING, P_GREETING, 1),
	[I64] = SCALAR(EMU_HL_SINT, 8),
	[PAIR] = REC(FL_PAIR, 2, 16, 8), [VEC3] = REC(FL_VEC3, 3, 24, 8), [BIG] = REC(FL_BIG, 1, 40, 8),
	[MIXED] = REC(FL_MIXED, 2, 8, 4),
	[ARR5] = { .kind = EMU_HL_ARRAY, .ref = I64, .count = 5, .size = {0, 40}, .align = {0, 8} },
	[F_PAIR_VALUE] = FN(I64, P_PAIR_VALUE, 1), [F_PAIR_MAKE] = FN(PAIR, P_PAIR_MAKE, 2),
	[F_VEC3_SCALE] = FN(VEC3, P_VEC3_SCALE, 2), [F_BIG_SUM] = FN(I64, P_BIG_SUM, 2),
	[F_BIG_MAKE] = FN(BIG, P_BIG_MAKE, 1), [F_MIXED_VALUE] = FN(DOUBLE, P_MIXED_VALUE, 1),
	[CB_TYPE] = FN(I64, P_CB, 2), [CB_PTR] = PTR(CB_TYPE), [F_APPLY] = FN(I64, P_APPLY, 2),
	[GET_TYPE] = FN(I64, 0, 0), [GET_PTR] = PTR(GET_TYPE),
	[VOIDP] = { .kind = EMU_HL_POINTER, .ref = VOID, .size = {0, 8}, .align = {0, 8} },
	[HO_TYPE] = FN(I64, P_HO, 2), [HO_PTR] = PTR(HO_TYPE), [F_HAND_OVER] = FN(I64, P_HAND_OVER, 2),
	[OP_TYPE] = FN(I64, P_OP, 1), [OP_PTR] = PTR(OP_TYPE), [OPS] = REC(FL_OPS, 2, 16, 8),
	[OPS_PTR] = { .kind = EMU_HL_POINTER, .ref = OPS, .flags = EMU_HL_F_CONST, .size = {0, 8}, .align = {0, 8} },
	[F_USE_OPS] = FN(I64, P_USE_OPS, 2),
	[SPAN] = REC(FL_SPAN, 2, 16, 8),
	[SPAN_CPTR] = { .kind = EMU_HL_POINTER, .ref = SPAN, .flags = EMU_HL_F_CONST, .size = {0, 8}, .align = {0, 8} },
	[SPAN_PTR] = PTR(SPAN), [F_SPAN_END] = FN(I64, P_SPAN_END, 1), [VOID] = { .kind = EMU_HL_VOID },
	[F_SPAN_GROW] = FN(VOID, P_SPAN_GROW, 2),
	[F_SUM_LIST] = { .kind = EMU_HL_FUNCTION, .flags = EMU_HL_F_VARIADIC, .ref = I64, .first = P_SUM_LIST, .count = 1 },
	[CHARP] = PTR(CHAR),
	[F_FORMAT] = { .kind = EMU_HL_FUNCTION, .flags = EMU_HL_F_VARIADIC, .ref = I32, .first = P_FORMAT, .count = 3 },
	[F_SUM_KINDS] = { .kind = EMU_HL_FUNCTION, .flags = EMU_HL_F_VARIADIC, .ref = DOUBLE, .first = P_SUM_KINDS, .count = 1 },
	[F_PRINT_VALUE] = FN(VOID, P_PRINT_VALUE, 2),
};

// The names of the description, each in a slot of its own; a name is the offset of its slot
#define NAME_SIZE 32
#define NAME(slot) ((slot) * NAME_SIZE)
static const char names[][NAME_SIZE] = {
	[0] = "mixed_args",
	[1] = "greeting",
	[2] = "pair_value",
	[3] = "pair_make",
	[4] = "vec3_scale",
	[5] = "big_sum",
	[6] = "big_make",
	[7] = "mixed_value",
	[8] = "apply",
	[9] = "hand_over",
	[10] = "use_ops",
	[11] = "span_end",
	[12] = "span_grow",
	[13] = "sum_list",
	[14] = "format_text",
	[30] = "sum_kinds",
	[31] = "print_value",
	[15] = "a",
	[16] = "b",
	[17] = "x",
	[18] = "y",
	[19] = "z",
	[20] = "v",
	[21] = "i",
	[22] = "f",
	[23] = "op",
	[24] = "bias",
	[25] = "start",
	[26] = "length",
};

static const struct emu_hl_field fields[FL_END] = {
	[FL_PAIR] = { .type = I64, .offset_bits = {0, 0}, .name = NAME(15) }, { .type = I64, .offset_bits = {0, 64}, .name = NAME(16) },
	[FL_VEC3] = { .type = DOUBLE, .offset_bits = {0, 0}, .name = NAME(17) }, { .type = DOUBLE, .offset_bits = {0, 64}, .name = NAME(18) },
	{ .type = DOUBLE, .offset_bits = {0, 128}, .name = NAME(19) },
	[FL_BIG] = { .type = ARR5, .offset_bits = {0, 0}, .name = NAME(20) },
	[FL_MIXED] = { .type = I32, .offset_bits = {0, 0}, .name = NAME(21) }, { .type = FLOAT, .offset_bits = {0, 32}, .name = NAME(22) },
	[FL_OPS] = { .type = OP_PTR, .offset_bits = {0, 0}, .name = NAME(23) }, { .type = I64, .offset_bits = {0, 64}, .name = NAME(24) },
	[FL_SPAN] = { .type = I64, .offset_bits = {0, 0}, .name = NAME(25) }, { .type = I64, .offset_bits = {0, 64}, .name = NAME(26) },
};

static const uint32_t guest_field_offsets[FL_END] = { 0, 64, 0, 64, 128, 0, 0, 32, 0, 64, 0, 64 };
// the guest's span.length is a 4-byte int, as a field of a C library type of another width would be
static const uint8_t guest_field_bytes[FL_END] = { [FL_SPAN + 1] = 4 };

static const struct emu_hl_type_layout guest_types[NTYPES] = {
	[U64] = {8, 8}, [I8] = {1, 1}, [I16] = {2, 2}, [DOUBLE] = {8, 8}, [FLOAT] = {4, 4}, [I32] = {4, 4},
	[CHAR] = {1, 1}, [STRING] = {8, 8}, [I64] = {8, 8}, [PAIR] = {16, 8}, [VEC3] = {24, 8}, [BIG] = {40, 8},
	[MIXED] = {8, 4}, [ARR5] = {40, 8}, [CB_PTR] = {8, 8}, [GET_PTR] = {8, 8}, [VOIDP] = {8, 8}, [HO_PTR] = {8, 8},
	[OP_PTR] = {8, 8}, [OPS] = {16, 8}, [OPS_PTR] = {8, 8}, [SPAN] = {16, 8}, [SPAN_CPTR] = {8, 8},
	[SPAN_PTR] = {8, 8}, [CHARP] = {8, 8},
};

static const uint16_t params[P_END] = {
	U64, U64, U64, U64, U64, U64, U64, U64, I8,
	DOUBLE, DOUBLE, DOUBLE, DOUBLE, DOUBLE, DOUBLE, DOUBLE, DOUBLE, I16, FLOAT, U64,
	[P_GREETING] = I32, [P_PAIR_VALUE] = PAIR, [P_PAIR_MAKE] = I64, I64, [P_VEC3_SCALE] = VEC3, DOUBLE,
	[P_BIG_SUM] = BIG, I64, [P_BIG_MAKE] = I64, [P_MIXED_VALUE] = MIXED, [P_CB] = I64, DOUBLE,
	[P_APPLY] = CB_PTR, I64, [P_HO] = VOIDP, GET_PTR, [P_HAND_OVER] = HO_PTR, VOIDP, [P_OP] = I64,
	[P_USE_OPS] = OPS_PTR, I64, [P_SPAN_END] = SPAN_CPTR, [P_SPAN_GROW] = SPAN_PTR, I64, [P_SUM_LIST] = I64,
	[P_FORMAT] = CHARP, U64, STRING, [P_SUM_KINDS] = STRING, [P_PRINT_VALUE] = VOIDP, I64,
};

static const struct emu_hl_ann annotations[] = {
	{ .arg = 0, .kind = EMU_HL_A_STRING },
	{ .arg = EMU_HL_VA_ARG, .kind = EMU_HL_A_VARARGS, .value = EMU_HL_VA_NULLTERM },
	{ .arg = EMU_HL_VA_ARG, .kind = EMU_HL_A_VARARGS, .value = EMU_HL_VA_PRINTF | (3 << 8) },
	{ .arg = EMU_HL_VA_ARG, .kind = EMU_HL_A_VARARGS, .value = EMU_HL_VA_REGISTERS | (3 << 8) },
	{ .arg = 1, .kind = EMU_HL_A_FILE },
};

static const struct emu_hl_func functions[] = {
	{ .name = NAME(0), .type = FUNCTION },
	{ .name = NAME(1), .type = GREETING, .ann_first = 0, .ann_count = 1 },
	{ .name = NAME(2), .type = F_PAIR_VALUE }, { .name = NAME(3), .type = F_PAIR_MAKE },
	{ .name = NAME(4), .type = F_VEC3_SCALE }, { .name = NAME(5), .type = F_BIG_SUM },
	{ .name = NAME(6), .type = F_BIG_MAKE }, { .name = NAME(7), .type = F_MIXED_VALUE },
	{ .name = NAME(8), .type = F_APPLY }, { .name = NAME(9), .type = F_HAND_OVER },
	{ .name = NAME(10), .type = F_USE_OPS }, { .name = NAME(11), .type = F_SPAN_END },
	{ .name = NAME(12), .type = F_SPAN_GROW },
	{ .name = NAME(13), .type = F_SUM_LIST, .ann_first = 1, .ann_count = 1 },
	{ .name = NAME(14), .type = F_FORMAT, .ann_first = 2, .ann_count = 1 },
	{ .name = NAME(30), .type = F_SUM_KINDS, .ann_first = 3, .ann_count = 1 },
	{ .name = NAME(31), .type = F_PRINT_VALUE, .ann_first = 4, .ann_count = 1 },
};
#define NFUNCS (sizeof(functions) / sizeof(functions[0]))

static const bool unsupported[NFUNCS];
static const struct emu_hl_layout layout = {
	.types = guest_types, .field_offsets = guest_field_offsets, .unsupported_functions = unsupported,
	.field_bytes = guest_field_bytes,
};
static const struct emu_hl_library library = {
	.name = "arm64_hostlib_test", .soname = "libdarling-arm64-hostlib-test.so.1", .strings = names[0],
	.types = types, .ntypes = NTYPES, .fields = fields, .params = params,
	.anns = annotations, .funcs = functions, .nfuncs = NFUNCS, .darwin_arm64 = &layout,
};
const struct emu_hl_library* const emu_hl_libraries[] = { &library };
const size_t emu_hl_library_count = 1;

const struct emu_hl_func* emu_hl_find(const char* name, const struct emu_hl_library** out)
{
	for (size_t i = 0; i < NFUNCS; ++i) {
		if (strcmp(name, emu_hl_name(&library, functions[i].name)) == 0) {
			*out = &library;
			return &functions[i];
		}
	}
	return NULL;
}

const struct emu_hl_func* emu_hl_find_provider(const char* name, const void* symbol,
	const struct emu_hl_library** out)
{
	(void)symbol;
	return emu_hl_find(name, out);
}

int emu_hl_type_named(const struct emu_hl_library* lib, const char* name)
{
	(void)lib;
	(void)name;
	return -1;
}

static struct emu_arm64_vm vm = EMU_ARM64_VM_INITIALIZER;
static uintptr_t page, code, stack_top, token, first_stub;

// The guest functions the fixture calls back, at code + 16 * n
enum { G_APPLY, G_HAND, G_OP };

static bool run_guest(const struct darling_emu_arm64_state* caller, struct darling_emu_arm64_state* call)
{
	assert(call->sp < caller->sp && !(call->sp & 15));
	switch ((call->pc - code) / 16) {
	case G_APPLY: {
		double d;
		memcpy(&d, &call->v[0][0], sizeof(d));
		call->x[0] = call->x[0] * 2 + (int64_t)(d * 10);
		return true;
	}
	case G_HAND: {
		// the guest calls the host function it was handed: a branch out of guest memory
		struct darling_emu_arm64_state inner = *call;
		inner.x[30] = 0x1234;
		assert(emu_arm64_hostcall_enter_host(&vm, &inner, run_guest, call->x[1]));
		assert(inner.pc == 0x1234);
		call->x[0] = inner.x[0] * 100 + call->x[0];
		return true;
	}
	case G_OP:
		call->x[0] *= 3;
		return true;
	}
	return false;
}

static uintptr_t symbol(const char* name)
{
	const uintptr_t at = page + 384;
	assert(emu_arm64_vm_write(&vm, at, name, strlen(name) + 1));
	return emu_arm64_hostlib_symbol(&vm, token, at);
}

static int call(uintptr_t stub, struct darling_emu_arm64_state* state)
{
	uintptr_t fault;
	// the stub keeps x8 in x17 and puts its call number in x8
	state->x[17] = state->x[8];
	state->x[8] = DARLING_EMU_DLSYM_SYSCALL_BASE + (stub - first_stub) / 32;
	return emu_arm64_hostlib_dispatch(&vm, state, stub + 3 * sizeof(uint32_t), &fault, run_guest);
}

static struct darling_emu_arm64_state fresh(void)
{
	return (struct darling_emu_arm64_state){ .sp = stack_top };
}

static void set_double(struct darling_emu_arm64_state* s, unsigned reg, double value)
{
	memcpy(&s->v[reg][0], &value, sizeof(value));
	s->v[reg][1] = 0;
}

static double get_double(const struct darling_emu_arm64_state* s, unsigned reg)
{
	double value;
	memcpy(&value, &s->v[reg][0], sizeof(value));
	return value;
}

static void test_scalars_and_strings(void)
{
	char message[256];
	const uintptr_t stub = symbol("mixed_args");
	first_stub = stub;
	assert(stub && symbol("mixed_args") == stub);
	assert(emu_arm64_vm_access(&vm, stub, sizeof(uint32_t), PROT_EXEC));
	assert(!emu_arm64_vm_access(&vm, stub, sizeof(uint32_t), PROT_WRITE));

	// Darwin packs stack arguments by their natural size: i8 at 0, i16 at 2, float at 4, u64 at 8
	struct darling_emu_arm64_state state = { .sp = page };
	for (unsigned i = 0; i < 8; ++i) {
		state.x[i] = i + 1;
		set_double(&state, i, (i + 1) / 4.0);
	}
	const int8_t i = -7;
	const int16_t j = -17;
	const float f9 = 2.25f;
	const uint64_t tail = 300;
	assert(emu_arm64_vm_write(&vm, page, &i, sizeof(i)));
	assert(emu_arm64_vm_write(&vm, page + 2, &j, sizeof(j)));
	assert(emu_arm64_vm_write(&vm, page + 4, &f9, sizeof(f9)));
	assert(emu_arm64_vm_write(&vm, page + 8, &tail, sizeof(tail)));
	uintptr_t fault;
	state.x[8] = DARLING_EMU_DLSYM_SYSCALL_BASE;
	assert(emu_arm64_hostlib_dispatch(&vm, &state, stub, &fault, NULL) == -ENOSYS);
	assert(call(stub, &state) == 0);
	assert(state.x[0] == 204 + 25 * 285 + 224 + 17 + 300);

	state.sp = 16;
	state.x[8] = DARLING_EMU_DLSYM_SYSCALL_BASE;
	assert(emu_arm64_hostlib_dispatch(&vm, &state, stub + 12, &fault, NULL) == -EFAULT && fault == 16);

	// A string the host returns is the host's own: the guest reads it in place
	const uintptr_t greeting = symbol("greeting");
	state = fresh();
	state.x[0] = 0;
	assert(call(greeting, &state) == 0 && !state.x[0]);
	state.x[0] = 1;
	assert(call(greeting, &state) == 0 && state.x[0]);
	void* fixture = dlopen("libdarling-arm64-hostlib-test.so.1", RTLD_NOW | RTLD_NOLOAD);
	const char* (*host_greeting)(int) = dlsym(fixture, "greeting");
	assert(state.x[0] == (uintptr_t)host_greeting(1));
	assert(!emu_arm64_vm_read_string(&vm, state.x[0], message, sizeof(message)));
	assert(!strcmp(message, "Darwin ARM64 guest"));
	assert(!emu_arm64_vm_access(&vm, state.x[0], 1, PROT_WRITE));
	dlclose(fixture);
}

static void test_aggregates(void)
{
	// a 16-byte struct in two registers
	struct darling_emu_arm64_state s = fresh();
	s.x[0] = 3;
	s.x[1] = 4;
	assert(call(symbol("pair_value"), &s) == 0 && s.x[0] == 34);
	s = fresh();
	s.x[0] = 5;
	s.x[1] = 6;
	assert(call(symbol("pair_make"), &s) == 0 && s.x[0] == 5 && s.x[1] == 6);

	// three doubles: a Darwin homogeneous aggregate (v0-v2), in memory for System V, both ways
	s = fresh();
	set_double(&s, 0, 1.0);
	set_double(&s, 1, 2.0);
	set_double(&s, 2, 3.0);
	set_double(&s, 3, 1.5);
	assert(call(symbol("vec3_scale"), &s) == 0);
	assert(get_double(&s, 0) == 1.5 && get_double(&s, 1) == 3.0 && get_double(&s, 2) == 4.5);

	// more than 16 bytes: Darwin passes a pointer to a copy and returns through x8
	const int64_t big[5] = { 1, 2, 3, 4, 5 };
	const uintptr_t copy = page + 1024;
	assert(emu_arm64_vm_write(&vm, copy, big, sizeof(big)));
	s = fresh();
	s.x[0] = copy;
	s.x[1] = 100;
	assert(call(symbol("big_sum"), &s) == 0 && s.x[0] == 115);
	s = fresh();
	s.x[0] = 10;
	s.x[8] = page + 1536;
	assert(call(symbol("big_make"), &s) == 0);
	int64_t made[5];
	assert(emu_arm64_vm_read(&vm, page + 1536, made, sizeof(made), false));
	assert(made[0] == 10 && made[4] == 14);

	// an int and a float: one integer register on both sides
	s = fresh();
	const int32_t i = 3;
	const float f = 0.25f;
	memcpy(&s.x[0], &i, 4);
	memcpy((char*)&s.x[0] + 4, &f, 4);
	assert(call(symbol("mixed_value"), &s) == 0 && get_double(&s, 0) == 3.25);
}

static void test_callbacks(void)
{
	// a guest function the host calls through a host stub
	struct darling_emu_arm64_state s = fresh();
	s.x[0] = code + 16 * G_APPLY;
	s.x[1] = 5;
	assert(call(symbol("apply"), &s) == 0 && s.x[0] == 16);
	// the same guest function gets the same stub
	const void* stub = emu_arm64_callback_for(&library, CB_TYPE, code + 16 * G_APPLY);
	assert(stub && emu_arm64_callback_for(&library, CB_TYPE, code + 16 * G_APPLY) == stub);
	assert(emu_arm64_callback_guest(stub) == code + 16 * G_APPLY);
	assert(!emu_arm64_callback_guest((const void*)&run_guest));

	// a host function handed to the guest, which calls it
	s = fresh();
	s.x[0] = code + 16 * G_HAND;
	s.x[1] = 3;
	assert(call(symbol("hand_over"), &s) == 0 && s.x[0] == 703);

	// an exported host function the guest calls at its address is called through its description: the System V
	// result of three doubles comes back in memory, and the guest gets it in v0-v2
	void* fixture = dlopen("libdarling-arm64-hostlib-test.so.1", RTLD_NOW | RTLD_NOLOAD);
	s = fresh();
	set_double(&s, 0, 1.0);
	set_double(&s, 1, -2.0);
	set_double(&s, 2, 4.0);
	set_double(&s, 3, 0.5);
	s.x[30] = 0x5678;
	assert(emu_arm64_hostcall_enter_host(&vm, &s, run_guest, (uintptr_t)dlsym(fixture, "vec3_scale")));
	assert(s.pc == 0x5678 && get_double(&s, 0) == 0.5 && get_double(&s, 1) == -1.0 && get_double(&s, 2) == 2.0);
	// not data, nor guest memory
	assert(!emu_arm64_hostcall_enter_host(&vm, &s, run_guest, (uintptr_t)dlsym(fixture, "answer")));
	assert(!emu_arm64_hostcall_enter_host(&vm, &s, run_guest, code));
	dlclose(fixture);

	// a struct with a guest function pointer in it: the host gets a copy with a stub, the guest's stays
	const uint64_t ops[2] = { code + 16 * G_OP, 1000 };
	const uintptr_t at = page + 2048;
	assert(emu_arm64_vm_write(&vm, at, ops, sizeof(ops)));
	s = fresh();
	s.x[0] = at;
	s.x[1] = 4;
	assert(call(symbol("use_ops"), &s) == 0 && s.x[0] == 1012);
	uint64_t after[2];
	assert(emu_arm64_vm_read(&vm, at, after, sizeof(after), false) && !memcmp(after, ops, sizeof(ops)));
}

static void test_translated_struct(void)
{
	// span.length is 4 bytes on the guest's side, 8 on the host's: converted both ways
	uint8_t span[16];
	const int64_t start = 100;
	const int32_t length = 23;
	const uint32_t padding = 0xdeadbeef;
	memcpy(span, &start, 8);
	memcpy(span + 8, &length, 4);
	memcpy(span + 12, &padding, 4);
	const uintptr_t at = page + 2560;
	assert(emu_arm64_vm_write(&vm, at, span, sizeof(span)));
	struct darling_emu_arm64_state s = fresh();
	s.x[0] = at;
	assert(call(symbol("span_end"), &s) == 0 && s.x[0] == 123);
	s = fresh();
	s.x[0] = at;
	s.x[1] = 7;
	assert(call(symbol("span_grow"), &s) == 0);
	int32_t grown;
	assert(emu_arm64_vm_read(&vm, at + 8, &grown, 4, false) && grown == 30);
}

static void test_variadic(void)
{
	// Darling's ARM64 code passes variadic arguments on from the named ones, as AAPCS64 on Linux takes them
	struct darling_emu_arm64_state s = fresh();
	s.x[0] = 1;
	s.x[1] = 2;
	s.x[2] = 3;
	s.x[3] = 0;
	const uintptr_t sum = symbol("sum_list");
	assert(call(sum, &s) == 0 && s.x[0] == 6);
	s = fresh();
	for (unsigned i = 0; i < 8; ++i)
		s.x[i] = i + 1;
	const uint64_t rest[2] = { 9, 0 };
	s.sp = stack_top - 64;
	assert(emu_arm64_vm_write(&vm, s.sp, rest, sizeof(rest)));
	assert(call(sum, &s) == 0 && s.x[0] == 45);

	// a printf format: integers and pointers in x registers, doubles in v registers
	const uintptr_t out = page + 3072, format = page + 3200, text = page + 3264;
	assert(emu_arm64_vm_write(&vm, format, "%d-%s-%.1f", sizeof("%d-%s-%.1f")));
	assert(emu_arm64_vm_write(&vm, text, "x", 2));
	s = fresh();
	s.x[0] = out;
	s.x[1] = 64;
	s.x[2] = format;
	s.x[3] = 7;
	s.x[4] = text;
	set_double(&s, 0, 2.5);
	assert(call(symbol("format_text"), &s) == 0 && s.x[0] == 7);
	char result[16];
	assert(!emu_arm64_vm_read_string(&vm, out, result, sizeof(result)) && !strcmp(result, "7-x-2.5"));
}

static void test_variadic_registers(void)
{
	const uintptr_t kinds = page + 3072;
	const uintptr_t sum = symbol("sum_kinds");
	assert(emu_arm64_vm_write(&vm, kinds, "ipd", sizeof("ipd")));
	struct darling_emu_arm64_state s = fresh();
	s.x[0] = kinds;
	s.x[1] = 0xabcdef00fffffffeULL; // an int: the upper half of its register is anything
	s.x[2] = 1000;
	set_double(&s, 0, 0.25);
	assert(call(sum, &s) == 0 && get_double(&s, 0) == 998.25);

	assert(emu_arm64_vm_write(&vm, kinds, "ddd", sizeof("ddd")));
	s = fresh();
	s.x[0] = kinds;
	set_double(&s, 0, 1);
	set_double(&s, 1, 2);
	set_double(&s, 2, 4);
	assert(call(sum, &s) == 0 && get_double(&s, 0) == 7);

	assert(emu_arm64_vm_write(&vm, kinds, "ppp", sizeof("ppp")));
	s = fresh();
	s.x[0] = kinds;
	s.x[1] = 1;
	s.x[2] = 2;
	s.x[3] = 4;
	assert(call(sum, &s) == 0 && get_double(&s, 0) == 7);
}

// a FILE argument: the host function gets a FILE of its own on the descriptor of the guest's
static void test_file(void)
{
	// Darwin's struct __sFILE: the descriptor is the short after a pointer, two ints and a short
	const uintptr_t file = page + 3072;
	const uintptr_t print = symbol("print_value");
	int ends[2];
	assert(pipe(ends) == 0 && ends[1] < 0x7fff);
	int16_t descriptor = (int16_t)ends[1];
	assert(emu_arm64_vm_write(&vm, file + 18, &descriptor, sizeof(descriptor)));
	struct darling_emu_arm64_state s = fresh();
	s.x[0] = file;
	s.x[1] = 42;
	assert(call(print, &s) == 0);
	char text[16] = {0};
	assert(read(ends[0], text, sizeof(text)) == 9 && !strcmp(text, "value 42\n"));

	// a FILE with no descriptor (funopen()): nothing is written
	descriptor = -1;
	assert(emu_arm64_vm_write(&vm, file + 18, &descriptor, sizeof(descriptor)));
	s = fresh();
	s.x[0] = file;
	assert(call(print, &s) == 0);
	close(ends[1]);
	assert(read(ends[0], text, sizeof(text)) == 0);
	close(ends[0]);

	s = fresh();
	s.x[0] = 8;
	assert(call(print, &s) == -EFAULT);
}

// va_list conversions: a Darwin ARM64 va_list (an 8-byte slot per argument) for a host function that takes a
// System V one, and a host va_list as Darwin ARM64 slots for a guest function
static bool darwin_slots(uint64_t* slots, size_t capacity, const char* format, ...)
{
	va_list args;
	va_start(args, format);
	const bool converted = emu_arm64_hostcall_darwin_va_list(format, args, slots, capacity);
	va_end(args);
	return converted;
}

static void test_va_list(void)
{
	const uintptr_t format = page + 3200, text = page + 3264, slots = page + 3328;
	static const char spec[] = "%d|%s|%.2f|%c|%lld";
	assert(emu_arm64_vm_write(&vm, format, spec, sizeof(spec)));
	assert(emu_arm64_vm_write(&vm, text, "x", 2));
	const double fraction = 1.25;
	uint64_t values[5] = { (uint64_t)(int64_t)-5, text, 0, 'q', UINT64_C(1) << 40 };
	memcpy(&values[2], &fraction, sizeof(fraction));
	assert(emu_arm64_vm_write(&vm, slots, values, sizeof(values)));
	struct emu_arm64_sysv_va_list args;
	assert(emu_arm64_hostcall_va_list(&vm, format, slots, &args));
	int (*format_list)(char*, size_t, const char*, void*) = (void*)vsnprintf;
	char out[64];
	format_list(out, sizeof(out), spec, &args);
	assert(!strcmp(out, "-5|x|1.25|q|1099511627776"));
	// a long double has no 8-byte slot
	assert(emu_arm64_vm_write(&vm, format, "%Lf", 4));
	assert(!emu_arm64_hostcall_va_list(&vm, format, slots, &args));

	uint64_t back[4];
	assert(darwin_slots(back, 4, "%d %s %f", -5, "x", 1.25));
	double value;
	memcpy(&value, &back[2], sizeof(value));
	assert((int32_t)back[0] == -5 && !strcmp((const char*)back[1], "x") && value == 1.25);
	assert(!darwin_slots(back, 1, "%d %d", 1, 2));
}

static void test_host_memory(void)
{
	// visible once a host library is open: host data reads and writes, within the host's protections
	char* heap = malloc(32);
	strcpy(heap, "host heap");
	char text[32];
	assert(emu_arm64_vm_read(&vm, (uintptr_t)heap, text, 10, false) && !strcmp(text, "host heap"));
	assert(emu_arm64_vm_write(&vm, (uintptr_t)heap, "guest", 6) && !strcmp(heap, "guest"));
	static const char constant[] = "read-only host data";
	assert(emu_arm64_vm_read(&vm, (uintptr_t)constant, text, 5, false));
	assert(!emu_arm64_vm_write(&vm, (uintptr_t)constant, "x", 1) && constant[0] == 'r');
	// not as instructions, and not in the guest's __PAGEZERO
	assert(!emu_arm64_vm_read(&vm, (uintptr_t)heap, text, 4, true));
	assert(!emu_arm64_vm_read(&vm, 0x1000, text, 4, false));
	free(heap);

	// data symbols: the host address
	void* fixture = dlopen("libdarling-arm64-hostlib-test.so.1", RTLD_NOW | RTLD_NOLOAD);
	const uintptr_t answer = symbol("answer");
	assert(answer && answer == (uintptr_t)dlsym(fixture, "answer"));
	int64_t value;
	assert(emu_arm64_vm_read(&vm, answer, &value, sizeof(value), false) && value == 42);
	const uintptr_t scratch = symbol("scratch");
	assert(emu_arm64_vm_write(&vm, scratch, "written", 8) && !strcmp((const char*)scratch, "written"));
	dlclose(fixture);
}

// dlclose(): an open handle closes, and the library stays usable through what the guest already has from it, and
// through the same handle when it is opened again; any other handle is refused with a dlerror() message.
static void test_close(void)
{
	assert(emu_arm64_hostlib_close(token) == 0);
	assert(!emu_arm64_hostlib_error(&vm));
	test_scalars_and_strings();
	const uintptr_t library_name = page + 256;
	assert(emu_arm64_hostlib_open(&vm, library_name) == token);

	static int not_a_library;
	assert(emu_arm64_hostlib_close((uintptr_t)&not_a_library) == -1);
	assert(emu_arm64_hostlib_error(&vm));
	assert(emu_arm64_hostlib_close(0) == -1);
	assert(emu_arm64_hostlib_error(&vm));
}

int main(void)
{
	page = emu_arm64_vm_map(&vm, 0, 4 * EMU_ARM64_PAGE_SIZE, PROT_READ | PROT_WRITE,
		MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	assert(page > 0);
	stack_top = page + 4 * EMU_ARM64_PAGE_SIZE - 256;
	code = emu_arm64_vm_map(&vm, 0, EMU_ARM64_PAGE_SIZE, PROT_READ | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	assert(code > 0);

	const uintptr_t library_name = page + 256;
	assert(emu_arm64_vm_write(&vm, library_name, library.soname, strlen(library.soname) + 1));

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
	// host memory stays hidden until a host library is open
	static const char hidden[] = "hidden";
	assert(!emu_arm64_vm_read(&vm, (uintptr_t)hidden, message, 4, false));

	token = emu_arm64_hostlib_open(&vm, library_name);
	assert(token);
	assert(emu_arm64_hostlib_open(&vm, library_name) == token);
	assert(!emu_arm64_hostlib_error(&vm));
	assert(!emu_arm64_hostlib_symbol(&vm, token, 1));
	assert(emu_arm64_hostlib_error(&vm));

	test_scalars_and_strings();
	test_aggregates();
	test_callbacks();
	test_translated_struct();
	test_variadic();
	test_variadic_registers();
	test_file();
	test_va_list();
	test_host_memory();
	test_close();
	return 0;
}
