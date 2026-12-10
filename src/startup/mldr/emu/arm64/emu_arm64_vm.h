/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef DARLING_MLDR_ARM64_VM_H
#define DARLING_MLDR_ARM64_VM_H

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include "emu_arm64_backend.h"

#define EMU_ARM64_PAGE_SIZE 16384UL

struct emu_arm64_region;

struct emu_arm64_vm {
	pthread_rwlock_t lock;
	struct emu_arm64_region* regions;
	size_t count;
	size_t capacity;
	void (*invalidate)(void* context, uint64_t address, size_t size);
	void* context;
};

#define EMU_ARM64_VM_INITIALIZER { .lock = PTHREAD_RWLOCK_INITIALIZER }

// The caller has stopped all CPUs and released the mappings before teardown.
void emu_arm64_vm_destroy(struct emu_arm64_vm* vm);
bool emu_arm64_vm_register(struct emu_arm64_vm* vm, uintptr_t start, size_t size, int prot);

// Access checks are snapshots. Use the copy operations when address-space
// changes can run concurrently with the memory access itself.
bool emu_arm64_vm_access(struct emu_arm64_vm* vm, uintptr_t address, size_t size, int prot);
bool emu_arm64_vm_read(struct emu_arm64_vm* vm, uintptr_t address, void* data, size_t size, bool execute);
bool emu_arm64_vm_write(struct emu_arm64_vm* vm, uintptr_t address, const void* data, size_t size);
enum darling_emu_arm64_exchange emu_arm64_vm_exchange(struct emu_arm64_vm* vm, uintptr_t address,
	const void* expected, const void* replacement, size_t size);

// Linux AArch64 mmap family, with raw Linux return values.
long emu_arm64_vm_map(struct emu_arm64_vm* vm, uintptr_t addr, size_t size, int prot, int flags, int fd, off_t offset);
long emu_arm64_vm_protect(struct emu_arm64_vm* vm, uintptr_t addr, size_t size, int prot);
long emu_arm64_vm_unmap(struct emu_arm64_vm* vm, uintptr_t addr, size_t size);

#endif
