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
#include <time.h>
#include "emu_arm64_backend.h"

#define EMU_ARM64_PAGE_SIZE 16384UL
// Where the shared region of an ARM64 process starts (SHARED_REGION_BASE_ARM64 of XNU's mach/shared_region.h). dyld maps
// a shared cache there, also that of a Simulator runtime. Its size depends on the system, so more is kept free than the
// 4 GiB of SHARED_REGION_SIZE_ARM64.
#define EMU_ARM64_SHARED_REGION_START UINT64_C(0x180000000)
#define EMU_ARM64_SHARED_REGION_END UINT64_C(0x400000000)

// Preferred range for anonymous mappings without a usable hint: behind the shared region, whose mapping would fail
// when something is in its place. The upper bound matches the default non-extended iPhoneOS ARM64 Mach VM limit.
#define EMU_ARM64_ANON_BASE EMU_ARM64_SHARED_REGION_END
#define EMU_ARM64_ANON_LIMIT UINT64_C(0xfc0000000)

struct emu_arm64_region;
struct emu_arm64_waiter;
struct iovec;

struct emu_arm64_vm {
	pthread_rwlock_t lock;
	pthread_mutex_t wait_lock;
	pthread_cond_t wait_changed;
	struct emu_arm64_waiter* waiters;
	struct emu_arm64_region* regions;
	size_t count;
	size_t capacity;
	uintptr_t next_anonymous;
	uint64_t next_owner;
	void (*invalidate)(void* context, uint64_t address, size_t size);
	// Called instead of invalidate for a mapping of a file that allows execution, fixed or not: it drops the
	// translations of other code in the range. NULL: invalidate as for any other fixed mapping.
	void (*map_code)(void* context, uint64_t address, size_t size, int fd, off_t offset);
	void* context;
	// Host memory is visible to the guest: memory no guest mapping covers, above the guest's 4 GiB __PAGEZERO, can be
	// read and written as far as the host has it mapped (the data of host libraries the guest calls).
	bool host_visible;
};

#define EMU_ARM64_VM_INITIALIZER { .lock = PTHREAD_RWLOCK_INITIALIZER, \
	.wait_lock = PTHREAD_MUTEX_INITIALIZER, .wait_changed = PTHREAD_COND_INITIALIZER }

// The caller has stopped all CPUs and released the mappings before teardown.
void emu_arm64_vm_destroy(struct emu_arm64_vm* vm);
bool emu_arm64_vm_register(struct emu_arm64_vm* vm, uintptr_t start, size_t size, int prot);

// Pin the mappings and futex registry across the host fork.
void emu_arm64_vm_fork_lock(struct emu_arm64_vm* vm);
void emu_arm64_vm_fork_finish(struct emu_arm64_vm* vm, bool child);

// Makes host memory visible to the guest (struct emu_arm64_vm.host_visible); it stays so.
void emu_arm64_vm_show_host(struct emu_arm64_vm* vm);
// Whether a guest mapping covers all of the range.
bool emu_arm64_vm_is_guest(struct emu_arm64_vm* vm, uintptr_t address, size_t size);

// Access checks are snapshots. Use the copy operations when address-space
// changes can run concurrently with the memory access itself.
bool emu_arm64_vm_access(struct emu_arm64_vm* vm, uintptr_t address, size_t size, int prot);
bool emu_arm64_vm_read(struct emu_arm64_vm* vm, uintptr_t address, void* data, size_t size, bool execute);
// Copies a NUL-terminated guest string or returns a negative Linux errno.
int emu_arm64_vm_read_string(struct emu_arm64_vm* vm, uintptr_t address, char* data, size_t capacity);
bool emu_arm64_vm_write(struct emu_arm64_vm* vm, uintptr_t address, const void* data, size_t size);
long emu_arm64_vm_read_vectors(struct emu_arm64_vm* vm, const struct iovec* local, size_t local_count,
	const struct iovec* remote, size_t remote_count, size_t limit);
struct emu_arm64_vm_output {
	uintptr_t address;
	const void* data;
	size_t size;
};

// Publish every output together, or leave guest memory untouched.
bool emu_arm64_vm_write_outputs(struct emu_arm64_vm* vm, const struct emu_arm64_vm_output* outputs,
	size_t count);
enum darling_emu_arm64_exchange emu_arm64_vm_exchange(struct emu_arm64_vm* vm, uintptr_t address,
	void* expected, const void* replacement, size_t size);

// Only the wait keeps a reference to the mapping across a blocking syscall. The wait's limit is an absolute time
// on clock (CLOCK_MONOTONIC or CLOCK_REALTIME). A wake reaches the waits whose bit set shares a bit with bitset;
// every wait here takes any wake (a wait that wanted only some bits may wake early, which futex callers allow for).
long emu_arm64_vm_futex_wait(struct emu_arm64_vm* vm, uintptr_t address, int flags, uint32_t expected,
	const struct timespec* limit, clockid_t clock);
long emu_arm64_vm_futex_wake(struct emu_arm64_vm* vm, uintptr_t address, int flags, int count, uint32_t bitset);

// Linux AArch64 mmap family, with raw Linux return values.
long emu_arm64_vm_map(struct emu_arm64_vm* vm, uintptr_t addr, size_t size, int prot, int flags, int fd, off_t offset);
// Host-library storage has a mapping identity so teardown cannot unmap a replacement.
long emu_arm64_vm_map_owned(struct emu_arm64_vm* vm, size_t size, const void* initial, int prot, uint64_t* owner);
bool emu_arm64_vm_owns(struct emu_arm64_vm* vm, uintptr_t address, size_t size, uint64_t owner);
bool emu_arm64_vm_read_owned(struct emu_arm64_vm* vm, uintptr_t address, void* data, size_t size, uint64_t owner);
bool emu_arm64_vm_write_owned(struct emu_arm64_vm* vm, uintptr_t address, const void* data, size_t size, uint64_t owner);
long emu_arm64_vm_unmap_owned(struct emu_arm64_vm* vm, uintptr_t addr, size_t size, uint64_t owner);
long emu_arm64_vm_protect(struct emu_arm64_vm* vm, uintptr_t addr, size_t size, int prot);
long emu_arm64_vm_advise(struct emu_arm64_vm* vm, uintptr_t addr, size_t size, int advice);
long emu_arm64_vm_unmap(struct emu_arm64_vm* vm, uintptr_t addr, size_t size);

#endif
