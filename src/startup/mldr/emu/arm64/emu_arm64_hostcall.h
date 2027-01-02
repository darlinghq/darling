/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef DARLING_EMU_ARM64_HOSTCALL_H
#define DARLING_EMU_ARM64_HOSTCALL_H

// Calls between ARM64 guest code (the Darwin variant of AAPCS64) and x86_64 host libraries (System V), driven by the
// library descriptions of ../emu_hostlib.h. The guest and the host share one address space: a pointer means the same
// memory on both sides, and both ABIs are LP64, so most data needs no conversion. What does:
// - the calling conventions: registers, stack packing, aggregates passed and returned by value, variadic arguments;
// - function pointers: a guest function the host is to call gets a host stub that runs it in the guest CPU, and a
//   host function the guest calls is entered when the guest branches to it (emu_arm64_hostcall_enter_host);
// - the few structs whose layouts differ (a field of another size), which are converted into a host copy;
// - structs with guest function pointers in them, which the host gets a copy of with host stubs in their place.

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "emu_arm64_hostlib.h"

struct emu_hl_library;
struct emu_hl_ann;
struct emu_hl_func;
struct emu_arm64_vm;
struct darling_emu_arm64_state;

struct emu_arm64_sysv_frame {
	uint64_t gp[6];
	uint64_t fp[8];
	const uint64_t* stack;
	uint64_t nstack;
	uint64_t rax, rdx;
	uint64_t xmm0, xmm1;
};

void emu_arm64_sysv_call(const void* fn, struct emu_arm64_sysv_frame* frame);

// The guest call that is running host code on this thread. A host library that calls back into the guest does so
// on the same thread, and the guest code runs below the stack of that call.
struct emu_arm64_active_call {
	struct emu_arm64_vm* vm;
	const struct darling_emu_arm64_state* state;
	emu_arm64_hostlib_callback run;
	const struct emu_arm64_active_call* previous;
};

void emu_arm64_hostcall_push(struct emu_arm64_active_call* call);
void emu_arm64_hostcall_pop(const struct emu_arm64_active_call* call);
const struct emu_arm64_active_call* emu_arm64_hostcall_active(void);

// Whether the bridge can make calls of the function type fn_type of lib; why not in *reason.
bool emu_arm64_hostcall_supported(const struct emu_hl_library* lib, uint16_t fn_type,
	const struct emu_hl_ann* anns, size_t nanns, const char** reason);

// A host FILE writing to the descriptor of the guest's FILE at guest, for the caller to close; NULL if it has none, or
// with *error and *fault_address set.
FILE* emu_arm64_hostcall_file(struct emu_arm64_vm* vm, uintptr_t guest, uintptr_t* fault_address, int* error);

// Calls the host function target, of the function type fn_type of lib, with the arguments of the guest call in
// state, and puts the result in state. func is the description of the function, or NULL if only its type is known.
// 0, -EFAULT with *fault_address set, or -ENOSYS for a value it cannot pass.
int emu_arm64_hostcall_invoke(struct emu_arm64_vm* vm, struct darling_emu_arm64_state* state,
	const struct emu_hl_library* lib, const struct emu_hl_func* func, uint16_t fn_type, const struct emu_hl_ann* anns,
	size_t nanns, const void* target, uintptr_t* fault_address);

// The System V x86-64 va_list (the AMD64 psABI, section 3.5.7).
struct emu_arm64_sysv_va_list {
	unsigned gp_offset;
	unsigned fp_offset;
	void* overflow_arg_area;
	void* reg_save_area;
};

// A host va_list for the guest's va_list args, whose printf format is the guest string at format. False if the format
// has a conversion that cannot be passed so (long double) or the arguments are not in guest memory.
bool emu_arm64_hostcall_va_list(struct emu_arm64_vm* vm, uintptr_t format, uintptr_t args,
	struct emu_arm64_sysv_va_list* out);
// The arguments of the host's va_list args, read by the printf format, as the 8-byte slots of a Darwin ARM64 va_list.
// False if the format has a conversion that cannot be passed so or more than capacity arguments.
bool emu_arm64_hostcall_darwin_va_list(const char* format, va_list args, uint64_t* slots, size_t capacity);

// Calls a host function whose type is not known with the guest's argument registers in order: right for up to
// eight integer and eight floating-point arguments and no aggregates passed by value.
void emu_arm64_hostcall_untyped(struct darling_emu_arm64_state* state, const void* target);

// A host function pointer that runs the guest function guest_fn, of the function type fn_type of lib; lib NULL for
// a function of unknown type, which gets the argument registers in order. NULL if none can be made.
void* emu_arm64_callback_for(const struct emu_hl_library* lib, int fn_type, uintptr_t guest_fn);
// The guest function a pointer from emu_arm64_callback_for runs; 0 for any other pointer.
uintptr_t emu_arm64_callback_guest(const void* host_fn);

// Records the type of a host function pointer the guest was given, for when the guest calls it.
void emu_arm64_host_function_note(const void* host_fn, const struct emu_hl_library* lib, uint16_t fn_type);

// The guest branched to `target`, outside its own memory. If that is a host function, calls it with the guest's
// arguments and returns to the guest's link register: true. False if target is not host code.
bool emu_arm64_hostcall_enter_host(struct emu_arm64_vm* vm, struct darling_emu_arm64_state* state,
	emu_arm64_hostlib_callback run, uintptr_t target);

#endif
