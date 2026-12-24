/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef DARLING_EMU_ARM64_HOSTLIB_H
#define DARLING_EMU_ARM64_HOSTLIB_H

#include <stdbool.h>
#include <stdint.h>

struct emu_arm64_vm;
struct darling_emu_arm64_state;

// Runs guest code from host code on the thread of the guest call `caller`: from call->pc, with the registers and the
// stack pointer of `call` (below caller's stack), until it returns; call then holds the registers it returned with.
typedef bool (*emu_arm64_hostlib_callback)(const struct darling_emu_arm64_state* caller,
	struct darling_emu_arm64_state* call);

uintptr_t emu_arm64_hostlib_open(struct emu_arm64_vm* vm, uintptr_t name);
uintptr_t emu_arm64_hostlib_symbol(struct emu_arm64_vm* vm, uintptr_t token, uintptr_t name);
// dlclose(): 0 for a handle emu_arm64_hostlib_open() gave, -1 (with a dlerror() message) for any other. The library
// stays loaded: stubs, symbols and callbacks the guest got from it refer to it for the life of the process.
int emu_arm64_hostlib_close(uintptr_t token);
// dlerror(): a guest copy of the last open or lookup failure of this thread, or 0 if none; reading clears it.
uintptr_t emu_arm64_hostlib_error(struct emu_arm64_vm* vm);
// A read-only guest copy of a host string, one per distinct string for the life of the process; 0 for NULL or when
// no guest memory is left.
uintptr_t emu_arm64_hostlib_intern_string(struct emu_arm64_vm* vm, const char* text);
int emu_arm64_hostlib_dispatch(struct emu_arm64_vm* vm, struct darling_emu_arm64_state* state,
	uintptr_t instruction, uintptr_t* fault_address, emu_arm64_hostlib_callback callback);
void emu_arm64_hostlib_fork_lock(void);
void emu_arm64_hostlib_fork_unlock(bool child);

// A stub uses x8 as the call number, as for the Linux AArch64 syscall ABI.
static inline void emu_arm64_write_call_stub(uint32_t code[4], uint32_t number)
{
	code[0] = 0xd2800008 | ((number & 0xffff) << 5); // movz x8, lo16
	code[1] = 0xf2a00008 | ((number >> 16) << 5);    // movk x8, hi16, lsl #16
	code[2] = 0xd4000001;                           // svc #0
	code[3] = 0xd65f03c0;                           // ret
}

#endif
