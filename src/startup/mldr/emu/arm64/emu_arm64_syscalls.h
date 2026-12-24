/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef EMU_ARM64_SYSCALLS_H
#define EMU_ARM64_SYSCALLS_H

#include <stdbool.h>
#include <stdint.h>
#include "emu_arm64_vm.h"

// Linux AArch64 system calls described in linux-syscalls.txt: their arguments are copied between guest memory and
// the host as described there, and the host's x86_64 call of the same name is made. Returns false for a call the
// table does not describe; *result is the call's result or negative errno otherwise.
bool emu_arm64_syscall_forward(struct emu_arm64_vm* vm, const uint64_t* x, uint64_t (*open_flags)(uint64_t),
	long* result);

#endif
