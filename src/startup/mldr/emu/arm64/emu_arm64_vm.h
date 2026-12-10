/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef DARLING_MLDR_ARM64_VM_H
#define DARLING_MLDR_ARM64_VM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#define EMU_ARM64_PAGE_SIZE 16384UL

struct emu_arm64_region;

struct emu_arm64_vm {
	struct emu_arm64_region* regions;
	size_t count;
	size_t capacity;
	void (*invalidate)(void* context, uint64_t address, size_t size);
	void* context;
};

bool emu_arm64_vm_register(struct emu_arm64_vm* vm, uintptr_t start, size_t size, int prot);
bool emu_arm64_vm_access(const struct emu_arm64_vm* vm, uintptr_t address, size_t size, int prot);

// Linux AArch64 mmap family, with raw Linux return values. The caller
// serializes address-space changes with guest execution.
long emu_arm64_vm_map(struct emu_arm64_vm* vm, uintptr_t addr, size_t size, int prot, int flags, int fd, off_t offset);
long emu_arm64_vm_protect(struct emu_arm64_vm* vm, uintptr_t addr, size_t size, int prot);
long emu_arm64_vm_unmap(struct emu_arm64_vm* vm, uintptr_t addr, size_t size);

#endif
