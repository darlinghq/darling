/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "emu_arm64_vm.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

struct emu_arm64_region {
	uintptr_t start;
	uintptr_t end;
	int prot;
};

static bool reserve_regions(struct emu_arm64_vm* vm)
{
	// Replacing a span can leave a region on each side of the new one.
	if (vm->capacity - vm->count >= 2)
		return true;
	if (vm->capacity > SIZE_MAX / 2 / sizeof(*vm->regions))
		return false;
	size_t capacity = vm->capacity ? vm->capacity * 2 : 16;
	struct emu_arm64_region* regions = realloc(vm->regions, capacity * sizeof(*regions));
	if (!regions)
		return false;
	vm->regions = regions;
	vm->capacity = capacity;
	return true;
}

static size_t first_overlap(const struct emu_arm64_vm* vm, uintptr_t start)
{
	size_t lo = 0, hi = vm->count;
	while (lo < hi) {
		const size_t mid = lo + (hi - lo) / 2;
		if (vm->regions[mid].end <= start)
			lo = mid + 1;
		else
			hi = mid;
	}
	return lo;
}

static void replace(struct emu_arm64_vm* vm, uintptr_t start, uintptr_t end, int prot, bool present)
{
	const size_t first = first_overlap(vm, start);
	size_t last = first;
	while (last < vm->count && vm->regions[last].start < end)
		++last;

	struct emu_arm64_region next[3];
	size_t n = 0;
	if (first < last && vm->regions[first].start < start)
		next[n++] = (struct emu_arm64_region){vm->regions[first].start, start, vm->regions[first].prot};
	if (present)
		next[n++] = (struct emu_arm64_region){start, end, prot};
	if (first < last && vm->regions[last - 1].end > end)
		next[n++] = (struct emu_arm64_region){end, vm->regions[last - 1].end, vm->regions[last - 1].prot};

	memmove(vm->regions + first + n, vm->regions + last, (vm->count - last) * sizeof(*vm->regions));
	memcpy(vm->regions + first, next, n * sizeof(*next));
	vm->count = first + n + vm->count - last;
}

bool emu_arm64_vm_register(struct emu_arm64_vm* vm, uintptr_t start, size_t size, int prot)
{
	if (!size || size > UINTPTR_MAX - start)
		return false;
	const size_t i = first_overlap(vm, start);
	if ((i < vm->count && vm->regions[i].start < start + size) || !reserve_regions(vm))
		return false;
	replace(vm, start, start + size, prot, true);
	return true;
}

bool emu_arm64_vm_access(const struct emu_arm64_vm* vm, uintptr_t address, size_t size, int prot)
{
	if (size > UINTPTR_MAX - address)
		return false;
	const uintptr_t end = address + size;
	for (size_t i = first_overlap(vm, address); address < end; ++i) {
		if (i == vm->count || vm->regions[i].start > address || (vm->regions[i].prot & prot) != prot)
			return false;
		address = vm->regions[i].end;
	}
	return true;
}

static bool page_span(uintptr_t start, size_t* size)
{
	const size_t page = (size_t)sysconf(_SC_PAGESIZE);
	if (!*size || (start & (page - 1)) || *size > SIZE_MAX - (page - 1))
		return false;
	*size = (*size + page - 1) & ~(page - 1);
	return *size <= UINTPTR_MAX - start;
}

static int host_prot(int prot)
{
	// The A64 instruction fetch reads host data even for an execute-only guest page.
	return (prot & PROT_EXEC) ? prot | PROT_READ : prot;
}

static bool valid_prot(int prot)
{
	return (prot & ~(PROT_READ | PROT_WRITE | PROT_EXEC)) == 0;
}

static void invalidate(struct emu_arm64_vm* vm, uintptr_t addr, size_t size)
{
	if (vm->invalidate)
		vm->invalidate(vm->context, addr, size);
}

static void* map_aligned(uintptr_t addr, size_t size, int prot, int flags, int fd, off_t offset)
{
	const size_t alignment = EMU_ARM64_PAGE_SIZE;
	if (size > SIZE_MAX - alignment) {
		errno = ENOMEM;
		return MAP_FAILED;
	}
	// Reserve slack to honor the Darwin guest alignment independently of
	// the host's Linux page size, even for file-backed mmap.
	const size_t span = size + alignment;
	void* reservation = mmap((void*)addr, span, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (reservation == MAP_FAILED)
		return MAP_FAILED;
	const uintptr_t base = (uintptr_t)reservation;
	const uintptr_t aligned = (base + alignment - 1) & ~(alignment - 1);
	void* mapped = mmap((void*)aligned, size, prot, flags | MAP_FIXED, fd, offset);
	if (mapped == MAP_FAILED) {
		int error = errno;
		munmap(reservation, span);
		errno = error;
		return MAP_FAILED;
	}
	if (aligned != base)
		munmap(reservation, aligned - base);
	munmap((void*)(aligned + size), base + span - aligned - size);
	return mapped;
}

long emu_arm64_vm_map(struct emu_arm64_vm* vm, uintptr_t addr, size_t size, int prot, int flags, int fd, off_t offset)
{
	const int fixed = flags & (MAP_FIXED | MAP_FIXED_NOREPLACE);
	const int allowed = MAP_TYPE | MAP_FIXED | MAP_FIXED_NOREPLACE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_STACK;
	if (!valid_prot(prot) || (flags & ~allowed) || !page_span(fixed ? addr : 0, &size))
		return -EINVAL;
	if (!reserve_regions(vm))
		return -ENOMEM;

	void* mapped;
	if (fixed) {
		const bool owned = emu_arm64_vm_access(vm, addr, size, PROT_NONE);
		// MAP_FIXED may replace guest mappings, but must never overwrite mldr
		// or a JIT mapping in a gap in the guest address space.
		const bool replace_owned = owned && fixed == MAP_FIXED;
		const int host_flags = (flags & ~(MAP_FIXED | MAP_FIXED_NOREPLACE)) |
			(replace_owned ? MAP_FIXED : MAP_FIXED_NOREPLACE);
		mapped = mmap((void*)addr, size, host_prot(prot), host_flags, fd, offset);
		if (mapped != MAP_FAILED && (uintptr_t)mapped != addr) {
			munmap(mapped, size);
			return -EEXIST;
		}
	} else {
		mapped = map_aligned(addr, size, host_prot(prot), flags, fd, offset);
	}
	if (mapped == MAP_FAILED)
		return -errno;

	const uintptr_t start = (uintptr_t)mapped;
	replace(vm, start, start + size, prot, true);
	if (fixed)
		invalidate(vm, start, size);
	return (long)start;
}

long emu_arm64_vm_protect(struct emu_arm64_vm* vm, uintptr_t addr, size_t size, int prot)
{
	if (!valid_prot(prot) || !page_span(addr, &size))
		return -EINVAL;
	if (!emu_arm64_vm_access(vm, addr, size, PROT_NONE) || !reserve_regions(vm))
		return -ENOMEM;
	if (mprotect((void*)addr, size, host_prot(prot)) < 0)
		return -errno;
	replace(vm, addr, addr + size, prot, true);
	invalidate(vm, addr, size);
	return 0;
}

long emu_arm64_vm_unmap(struct emu_arm64_vm* vm, uintptr_t addr, size_t size)
{
	if (!page_span(addr, &size))
		return -EINVAL;
	if (!reserve_regions(vm))
		return -ENOMEM;
	const uintptr_t end = addr + size;
	// Unmapping from guest holes is a no-op, even when mldr or the JIT
	// has a host mapping at one of those addresses.
	for (size_t i = first_overlap(vm, addr); i < vm->count && vm->regions[i].start < end; i = first_overlap(vm, addr)) {
		const uintptr_t start = vm->regions[i].start > addr ? vm->regions[i].start : addr;
		const uintptr_t limit = vm->regions[i].end < end ? vm->regions[i].end : end;
		if (munmap((void*)start, limit - start) < 0)
			return -errno;
		replace(vm, start, limit, PROT_NONE, false);
		invalidate(vm, start, limit - start);
		addr = limit;
	}
	return 0;
}
