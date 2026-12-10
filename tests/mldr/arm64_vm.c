/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "emu_arm64_vm.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
		exit(1); \
	} \
} while (0)

struct invalidation {
	uint64_t address;
	size_t size;
	unsigned count;
};

static void invalidate(void* context, uint64_t address, size_t size)
{
	struct invalidation* event = context;
	event->address = address;
	event->size = size;
	++event->count;
}

int main(void)
{
	struct invalidation event = {0};
	struct emu_arm64_vm vm = {.invalidate = invalidate, .context = &event};
	const size_t page = (size_t)sysconf(_SC_PAGESIZE);
	const int flags = MAP_PRIVATE | MAP_ANONYMOUS;
	const int rw = PROT_READ | PROT_WRITE;

	long mapped = emu_arm64_vm_map(&vm, 0, page * 3, rw, flags, -1, 0);
	CHECK(mapped > 0 && mapped % EMU_ARM64_PAGE_SIZE == 0);
	uintptr_t addr = (uintptr_t)mapped;
	CHECK(emu_arm64_vm_access(&vm, addr, page * 3, rw));
	CHECK(!emu_arm64_vm_access(&vm, addr, page, PROT_EXEC));
	CHECK(!emu_arm64_vm_access(&vm, UINTPTR_MAX - 2, 8, rw));
	CHECK(event.count == 0);

	CHECK(emu_arm64_vm_protect(&vm, addr + page, page, PROT_EXEC) == 0);
	CHECK(event.count == 1 && event.address == addr + page && event.size == page);
	CHECK(emu_arm64_vm_access(&vm, addr + page, page, PROT_EXEC));
	CHECK(!emu_arm64_vm_access(&vm, addr + page, page, PROT_READ));
	CHECK(!emu_arm64_vm_access(&vm, addr, page * 3, rw));
	CHECK(emu_arm64_vm_access(&vm, addr + 2 * page, page, rw));

	CHECK(emu_arm64_vm_map(&vm, addr + page, page, rw, flags | MAP_FIXED_NOREPLACE, -1, 0) == -EEXIST);
	CHECK(emu_arm64_vm_map(&vm, addr + page, page, rw, flags | MAP_FIXED, -1, 0) == (long)(addr + page));
	CHECK(event.count == 2 && emu_arm64_vm_access(&vm, addr, page * 3, rw));

	CHECK(emu_arm64_vm_unmap(&vm, addr + page, page) == 0);
	CHECK(event.count == 3 && !emu_arm64_vm_access(&vm, addr, page * 3, PROT_NONE));
	CHECK(emu_arm64_vm_protect(&vm, addr, page * 3, PROT_READ) == -ENOMEM);
	CHECK(event.count == 3 && emu_arm64_vm_access(&vm, addr, page, rw));

	// Occupy a guest hole from the host and prove guest MAP_FIXED and
	// munmap cannot replace or free that host page.
	int* host = mmap((void*)(addr + page), page, rw, flags | MAP_FIXED_NOREPLACE, -1, 0);
	CHECK((uintptr_t)host == addr + page);
	*host = 27;
	CHECK(emu_arm64_vm_map(&vm, (uintptr_t)host, page, rw, flags | MAP_FIXED, -1, 0) == -EEXIST);
	CHECK(emu_arm64_vm_unmap(&vm, addr, page * 3) == 0);
	CHECK(!emu_arm64_vm_access(&vm, addr, page, PROT_NONE));
	CHECK(event.count == 5 && *host == 27);
	CHECK(munmap(host, page) == 0);
	free(vm.regions);
	return 0;
}
