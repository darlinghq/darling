/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "emu_arm64_blocking.h"
#include "emu_arm64_vm.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/futex.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <unistd.h>

struct emu_arm64_region {
	uintptr_t start;
	uintptr_t end;
	int prot;
	bool dontfork;
	uint64_t owner;
};

struct emu_arm64_waiter {
	struct emu_arm64_waiter* next;
	uintptr_t address;
	_Atomic uint32_t changed;
};

static void lock_vm(struct emu_arm64_vm* vm, bool write);
static void unlock_vm(struct emu_arm64_vm* vm);

static void cancel_waiters(struct emu_arm64_vm* vm, uintptr_t start, size_t size)
{
	pthread_mutex_lock(&vm->wait_lock);
	for (;;) {
		bool waiting = false;
		for (struct emu_arm64_waiter* w = vm->waiters; w; w = w->next) {
			if (start <= w->address && w->address - start < size) {
				atomic_store(&w->changed, 1);
				syscall(SYS_futex, &w->changed, FUTEX_WAKE_PRIVATE, 1, NULL, NULL, 0);
				waiting = true;
			}
		}
		if (!waiting)
			break;
		pthread_cond_wait(&vm->wait_changed, &vm->wait_lock);
	}
	pthread_mutex_unlock(&vm->wait_lock);
}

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
	if (first < last && vm->regions[first].start < start) {
		next[n] = vm->regions[first];
		next[n].end = start;
		++n;
	}
	if (present)
		next[n++] = (struct emu_arm64_region){.start = start, .end = end, .prot = prot};
	if (first < last && vm->regions[last - 1].end > end) {
		next[n] = vm->regions[last - 1];
		next[n].start = end;
		++n;
	}

	memmove(vm->regions + first + n, vm->regions + last, (vm->count - last) * sizeof(*vm->regions));
	memcpy(vm->regions + first, next, n * sizeof(*next));
	vm->count = first + n + vm->count - last;
}

// Callers reserve space for both ends before changing the host mappings.
static void split_region(struct emu_arm64_vm* vm, uintptr_t address)
{
	const size_t i = first_overlap(vm, address);
	if (i == vm->count || vm->regions[i].start >= address)
		return;
	memmove(vm->regions + i + 2, vm->regions + i + 1,
		(vm->count - i - 1) * sizeof(*vm->regions));
	vm->regions[i + 1] = vm->regions[i];
	vm->regions[i].end = address;
	vm->regions[i + 1].start = address;
	++vm->count;
}

static bool register_locked(struct emu_arm64_vm* vm, uintptr_t start, size_t size, int prot)
{
	if (!size || size > UINTPTR_MAX - start)
		return false;
	const size_t i = first_overlap(vm, start);
	if ((i < vm->count && vm->regions[i].start < start + size) || !reserve_regions(vm))
		return false;
	replace(vm, start, start + size, prot, true);
	return true;
}

static size_t accessible_prefix(const struct emu_arm64_vm* vm, uintptr_t start, size_t size, int prot)
{
	if (size > UINTPTR_MAX - start)
		return 0;
	uintptr_t address = start;
	const uintptr_t end = start + size;
	for (size_t i = first_overlap(vm, address); address < end; ++i) {
		if (i == vm->count || vm->regions[i].start > address || (vm->regions[i].prot & prot) != prot)
			return address - start;
		address = vm->regions[i].end;
	}
	return size;
}

// Host memory the guest may see: a range no guest mapping covers, above the guest's __PAGEZERO.
#define HOST_VISIBLE_FLOOR UINT64_C(0x100000000)

static bool host_range(const struct emu_arm64_vm* vm, uintptr_t address, size_t size)
{
	if (!__atomic_load_n(&vm->host_visible, __ATOMIC_ACQUIRE) || !size || address < HOST_VISIBLE_FLOOR ||
		size > UINTPTR_MAX - address)
		return false;
	const size_t i = first_overlap(vm, address);
	return i == vm->count || vm->regions[i].start >= address + size;
}

// The kernel checks the host's mappings and protections for these copies: an unmapped or read-only page fails
// them instead of faulting in the loader.
static bool host_read(void* data, uintptr_t address, size_t size)
{
	const struct iovec local = { data, size };
	const struct iovec remote = { (void*)address, size };
	return syscall(SYS_process_vm_readv, getpid(), &local, 1UL, &remote, 1UL, 0UL) == (long)size;
}

static bool host_write(uintptr_t address, const void* data, size_t size)
{
	const struct iovec local = { (void*)data, size };
	const struct iovec remote = { (void*)address, size };
	return syscall(SYS_process_vm_writev, getpid(), &local, 1UL, &remote, 1UL, 0UL) == (long)size;
}

// Whether the host has all of the range mapped writable.
static bool host_writable(uintptr_t address, size_t size)
{
	FILE* maps = fopen("/proc/self/maps", "re");
	if (!maps)
		return false;
	char line[512];
	uintptr_t covered = address;
	const uintptr_t end = address + size;
	while (covered < end && fgets(line, sizeof(line), maps)) {
		unsigned long start, stop;
		char perms[5];
		if (sscanf(line, "%lx-%lx %4s", &start, &stop, perms) != 3)
			continue;
		if (start <= covered && covered < stop) {
			if (perms[1] != 'w')
				break;
			covered = stop;
		}
	}
	fclose(maps);
	return covered >= end;
}

static bool host_access(const struct emu_arm64_vm* vm, uintptr_t address, size_t size, int prot)
{
	if ((prot & PROT_EXEC) || !host_range(vm, address, size))
		return false;
	if (!(prot & (PROT_READ | PROT_WRITE))) {
		// Only whether something is mapped there: mincore() fails for a page without a mapping.
		const uintptr_t page = (uintptr_t)sysconf(_SC_PAGESIZE);
		for (uintptr_t p = address & ~(page - 1); p < address + size; p += page) {
			unsigned char resident;
			if (mincore((void*)p, page, &resident) != 0)
				return false;
		}
		return true;
	}
	if (prot & PROT_READ) {
		uint8_t buffer[256];
		for (size_t done = 0; done < size;) {
			const size_t chunk = size - done < sizeof(buffer) ? size - done : sizeof(buffer);
			if (!host_read(buffer, address + done, chunk))
				return false;
			done += chunk;
		}
	}
	return !(prot & PROT_WRITE) || host_writable(address, size);
}

static bool access_locked(const struct emu_arm64_vm* vm, uintptr_t address, size_t size, int prot)
{
	return accessible_prefix(vm, address, size, prot) == size;
}

void emu_arm64_vm_show_host(struct emu_arm64_vm* vm)
{
	__atomic_store_n(&vm->host_visible, true, __ATOMIC_RELEASE);
}

bool emu_arm64_vm_is_guest(struct emu_arm64_vm* vm, uintptr_t address, size_t size)
{
	lock_vm(vm, false);
	const bool result = accessible_prefix(vm, address, size, 0) == size;
	unlock_vm(vm);
	return result;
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

static void* map_exact(uintptr_t addr, size_t size, int prot, int flags, int fd, off_t offset)
{
	void* mapped = mmap((void*)addr, size, prot, flags, fd, offset);
	if (mapped != MAP_FAILED && (uintptr_t)mapped != addr) {
		munmap(mapped, size);
		errno = EEXIST;
		return MAP_FAILED;
	}
	return mapped;
}

// Where the first mapping without an address goes: a random place, but the same one in every process until the next
// boot. Translations are kept for the program's next run by address, and only the same place lets that run use them.
static uintptr_t anonymous_start(void)
{
	char id[36]; // random(4): a random UUID made at boot, as text
	uint64_t seed = 0xcbf29ce484222325ull;
	const int fd = open("/proc/sys/kernel/random/boot_id", O_RDONLY | O_CLOEXEC);
	const bool known = fd >= 0 && read(fd, id, sizeof(id)) == (ssize_t)sizeof(id);
	if (fd >= 0)
		close(fd);
	if (known) {
		for (size_t i = 0; i < sizeof(id); ++i)
			seed = (seed ^ (unsigned char)id[i]) * 0x100000001b3ull;
		seed ^= seed >> 32;
	} else if (syscall(SYS_getrandom, &seed, sizeof(seed), 0) != (long)sizeof(seed)) {
		seed = (uintptr_t)&seed;
	}
	const uintptr_t slots = (EMU_ARM64_ANON_LIMIT - EMU_ARM64_ANON_BASE) / EMU_ARM64_PAGE_SIZE;
	return EMU_ARM64_ANON_BASE + (seed % slots) * EMU_ARM64_PAGE_SIZE;
}

static void* map_anonymous_locked(struct emu_arm64_vm* vm, uintptr_t hint, size_t size,
	int prot, int flags, int fd, off_t offset)
{
	const uintptr_t mask = EMU_ARM64_PAGE_SIZE - 1;
	const uintptr_t requested = hint & ~mask;
	const int exact = flags | MAP_FIXED_NOREPLACE;
	if (requested && size <= UINTPTR_MAX - requested) {
		void* mapped = map_exact(requested, size, prot, exact, fd, offset);
		if (mapped != MAP_FAILED)
			return mapped;
	}

	// A Linux hint that collides may land in the host's high address range.
	// Prefer free space in the guest range on both unhinted and colliding
	// anonymous requests. Keep the final reservation atomic with host mmap.
	if (size <= EMU_ARM64_ANON_LIMIT - EMU_ARM64_ANON_BASE) {
		const uintptr_t origin = vm->next_anonymous ? vm->next_anonymous : anonymous_start();
		uintptr_t start = origin;
		uintptr_t limit = EMU_ARM64_ANON_LIMIT;
		bool wrapped = false;
		for (unsigned collisions = 0; collisions < 64; ) {
			if (start > limit - size) {
				if (wrapped || origin - EMU_ARM64_ANON_BASE < size)
					break;
				start = EMU_ARM64_ANON_BASE;
				limit = origin;
				wrapped = true;
			}
			const size_t index = first_overlap(vm, start);
			if (index < vm->count && vm->regions[index].start < start + size) {
				const uintptr_t end = vm->regions[index].end;
				start = end < limit ? (end + mask) & ~mask : limit;
				continue;
			}
			void* mapped = map_exact(start, size, prot, exact, fd, offset);
			if (mapped != MAP_FAILED) {
				vm->next_anonymous = (start + size + mask) & ~mask;
				return mapped;
			}
			if (errno != EEXIST)
				break;
			// The gap contains a host mapping that is outside the guest table.
			start = (start + size + mask) & ~mask;
			++collisions;
		}
	}
	return map_aligned(hint, size, prot, flags, fd, offset);
}

static long map_locked(struct emu_arm64_vm* vm, uintptr_t addr, size_t size, int prot, int flags, int fd, off_t offset)
{
	const int fixed = flags & (MAP_FIXED | MAP_FIXED_NOREPLACE);
	const int allowed = MAP_TYPE | MAP_FIXED | MAP_FIXED_NOREPLACE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_STACK;
	if (!valid_prot(prot) || (flags & ~allowed) || !page_span(fixed ? addr : 0, &size))
		return -EINVAL;
	if (!reserve_regions(vm))
		return -ENOMEM;

	void* mapped;
	if (fixed) {
		const bool owned = access_locked(vm, addr, size, PROT_NONE);
		// MAP_FIXED may replace guest mappings, but must never overwrite mldr
		// or a JIT mapping in a gap in the guest address space.
		const bool replace_owned = owned && fixed == MAP_FIXED;
		const int host_flags = (flags & ~(MAP_FIXED | MAP_FIXED_NOREPLACE)) |
			(replace_owned ? MAP_FIXED : MAP_FIXED_NOREPLACE);
		if (replace_owned)
			cancel_waiters(vm, addr, size);
		mapped = map_exact(addr, size, host_prot(prot), host_flags, fd, offset);
	} else if (flags & MAP_ANONYMOUS) {
		mapped = map_anonymous_locked(vm, addr, size, host_prot(prot), flags, fd, offset);
	} else {
		mapped = map_aligned(addr, size, host_prot(prot), flags, fd, offset);
	}
	if (mapped == MAP_FAILED)
		return -errno;

	const uintptr_t start = (uintptr_t)mapped;
	replace(vm, start, start + size, prot, true);
	if (vm->map_code && !(flags & MAP_ANONYMOUS) && fd >= 0 && (prot & PROT_EXEC))
		vm->map_code(vm->context, start, size, fd, offset);
	else if (fixed)
		invalidate(vm, start, size);
	return (long)start;
}

static long protect_locked(struct emu_arm64_vm* vm, uintptr_t addr, size_t size, int prot)
{
	if (!valid_prot(prot) || !page_span(addr, &size))
		return -EINVAL;
	if (!access_locked(vm, addr, size, PROT_NONE) || !reserve_regions(vm))
		return -ENOMEM;
	cancel_waiters(vm, addr, size);
	if (mprotect((void*)addr, size, host_prot(prot)) < 0)
		return -errno;
	const uintptr_t end = addr + size;
	split_region(vm, addr);
	split_region(vm, end);
	for (size_t i = first_overlap(vm, addr); i < vm->count && vm->regions[i].start < end; ++i)
		vm->regions[i].prot = prot;
	invalidate(vm, addr, size);
	return 0;
}

static long advise_locked(struct emu_arm64_vm* vm, uintptr_t addr, size_t size, int advice)
{
	if (!size)
		return madvise((void*)addr, 0, advice) < 0 ? -errno : 0;
	if (!page_span(addr, &size))
		return -EINVAL;
	if (!access_locked(vm, addr, size, PROT_NONE))
		return -ENOMEM;
	if (!reserve_regions(vm))
		return -ENOMEM;

	const uintptr_t end = addr + size;
	split_region(vm, addr);
	split_region(vm, end);
	// Record each successful change, including when a later mapping fails.
	for (size_t i = first_overlap(vm, addr); i < vm->count && vm->regions[i].start < end; ++i) {
		struct emu_arm64_region* region = &vm->regions[i];
		if (madvise((void*)region->start, region->end - region->start, advice) < 0)
			return -errno;
		region->dontfork = advice == MADV_DONTFORK;
	}
	return 0;
}

static long unmap_locked(struct emu_arm64_vm* vm, uintptr_t addr, size_t size, uint64_t owner)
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
		if (owner && vm->regions[i].owner != owner) {
			addr = limit;
			continue;
		}
		cancel_waiters(vm, start, limit - start);
		if (munmap((void*)start, limit - start) < 0)
			return -errno;
		replace(vm, start, limit, PROT_NONE, false);
		invalidate(vm, start, limit - start);
		addr = limit;
	}
	return 0;
}

static void lock_vm(struct emu_arm64_vm* vm, bool write)
{
	if ((write ? pthread_rwlock_wrlock(&vm->lock) : pthread_rwlock_rdlock(&vm->lock)) != 0)
		abort();
}

static void unlock_vm(struct emu_arm64_vm* vm)
{
	if (pthread_rwlock_unlock(&vm->lock) != 0)
		abort();
}

void emu_arm64_vm_fork_lock(struct emu_arm64_vm* vm)
{
	lock_vm(vm, true);
	pthread_mutex_lock(&vm->wait_lock);
}

void emu_arm64_vm_fork_finish(struct emu_arm64_vm* vm, bool child)
{
	if (child) {
		// The host omitted these mappings. Drop their guest permissions and
		// any translations still cached by the surviving CPU.
		size_t inherited = 0;
		for (size_t i = 0; i < vm->count; ++i) {
			const struct emu_arm64_region region = vm->regions[i];
			if (region.dontfork)
				invalidate(vm, region.start, region.end - region.start);
			else
				vm->regions[inherited++] = region;
		}
		vm->count = inherited;
		// Futex waiters belong to the parent threads.
		vm->waiters = NULL;
		vm->wait_changed = (pthread_cond_t)PTHREAD_COND_INITIALIZER;
		vm->wait_lock = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
		vm->lock = (pthread_rwlock_t)PTHREAD_RWLOCK_INITIALIZER;
		return;
	}
	pthread_mutex_unlock(&vm->wait_lock);
	unlock_vm(vm);
}

void emu_arm64_vm_destroy(struct emu_arm64_vm* vm)
{
	free(vm->regions);
	pthread_rwlock_destroy(&vm->lock);
	pthread_cond_destroy(&vm->wait_changed);
	pthread_mutex_destroy(&vm->wait_lock);
}

bool emu_arm64_vm_register(struct emu_arm64_vm* vm, uintptr_t start, size_t size, int prot)
{
	lock_vm(vm, true);
	const bool result = register_locked(vm, start, size, prot);
	unlock_vm(vm);
	return result;
}

bool emu_arm64_vm_access(struct emu_arm64_vm* vm, uintptr_t address, size_t size, int prot)
{
	lock_vm(vm, false);
	const bool result = access_locked(vm, address, size, prot) || host_access(vm, address, size, prot);
	unlock_vm(vm);
	return result;
}

bool emu_arm64_vm_read(struct emu_arm64_vm* vm, uintptr_t address, void* data, size_t size, bool execute)
{
	lock_vm(vm, false);
	bool allowed = access_locked(vm, address, size, execute ? PROT_EXEC : PROT_READ);
	// The loader and VM bridge give the host read permission on executable
	// mappings so the CPU backend can fetch their instructions.
	if (allowed && size)
		memcpy(data, (const void*)address, size);
	else if (!allowed && !execute && host_range(vm, address, size))
		allowed = host_read(data, address, size);
	unlock_vm(vm);
	return allowed;
}

long emu_arm64_vm_read_vectors(struct emu_arm64_vm* vm, const struct iovec* local, size_t local_count,
	const struct iovec* remote, size_t remote_count, size_t limit)
{
	size_t li = 0, ri = 0, lo = 0, ro = 0;
	long copied = 0;
	lock_vm(vm, false);
	while (li < local_count && ri < remote_count && limit) {
		const size_t local_remaining = local[li].iov_len - lo;
		const size_t remote_remaining = remote[ri].iov_len - ro;
		if (!local_remaining) {
			++li;
			lo = 0;
			continue;
		}
		if (!remote_remaining) {
			++ri;
			ro = 0;
			continue;
		}
		size_t size = local_remaining < remote_remaining ? local_remaining : remote_remaining;
		if (size > limit)
			size = limit;
		const uintptr_t destination = (uintptr_t)local[li].iov_base + lo;
		const uintptr_t source = (uintptr_t)remote[ri].iov_base + ro;
		const size_t writable = accessible_prefix(vm, destination, size, PROT_WRITE);
		const size_t readable = accessible_prefix(vm, source, size, PROT_READ);
		const size_t available = writable < readable ? writable : readable;
		if (!available) {
			if (!copied)
				copied = -EFAULT;
			break;
		}

		// Keep the checked guest mappings installed for the duration of the
		// kernel copy. It can still fault on the backing store after the check.
		const struct iovec dst = {(void*)destination, available};
		const struct iovec src = {(void*)source, available};
		const long result = syscall(SYS_process_vm_readv, getpid(), &dst, 1UL, &src, 1UL, 0UL);
		if (result < 0) {
			if (!copied)
				copied = -errno;
			break;
		}
		copied += result;
		if ((size_t)result < size)
			break;
		limit -= size;
		lo += size;
		ro += size;
	}
	unlock_vm(vm);
	return copied;
}

int emu_arm64_vm_read_string(struct emu_arm64_vm* vm, uintptr_t address, char* data, size_t capacity)
{
	lock_vm(vm, false);
	int result = -ENAMETOOLONG;
	size_t copied = 0;
	for (size_t i = first_overlap(vm, address); copied < capacity; ++i) {
		if (copied == 0 && host_range(vm, address, 1)) {
			// a host string: read up to each page end, as the next page may not be mapped
			const size_t page = (size_t)sysconf(_SC_PAGESIZE);
			result = -EFAULT;
			while (copied < capacity) {
				const size_t room = page - (address & (page - 1));
				const size_t length = room < capacity - copied ? room : capacity - copied;
				if (!host_range(vm, address, length) || !host_read(data + copied, address, length))
					break;
				if (memchr(data + copied, '\0', length)) {
					result = 0;
					break;
				}
				address += length;
				copied += length;
			}
			if (copied >= capacity)
				result = -ENAMETOOLONG;
			break;
		}
		if (i == vm->count || vm->regions[i].start > address || !(vm->regions[i].prot & PROT_READ)) {
			result = -EFAULT;
			break;
		}
		const size_t available = vm->regions[i].end - address;
		const size_t length = available < capacity - copied ? available : capacity - copied;
		if (memccpy(data + copied, (const void*)address, '\0', length)) {
			result = 0;
			break;
		}
		address += length;
		copied += length;
	}
	unlock_vm(vm);
	return result;
}

bool emu_arm64_vm_write_outputs(struct emu_arm64_vm* vm, const struct emu_arm64_vm_output* outputs,
	size_t count)
{
	// All outputs are checked before the first one is written, and the mappings stay as they are meanwhile (a shared
	// lock). Most system calls that return data come here, so those of all threads must not wait for each other.
	lock_vm(vm, false);
	bool host = false;
	for (size_t i = 0; i < count; ++i) {
		if (!access_locked(vm, outputs[i].address, outputs[i].size, PROT_WRITE)) {
			if (!host_range(vm, outputs[i].address, outputs[i].size)) {
				unlock_vm(vm);
				return false;
			}
			host = true;
		}
	}
	for (size_t i = 0; i < count; ++i) {
		if (!outputs[i].size)
			continue;
		if (host && !access_locked(vm, outputs[i].address, outputs[i].size, PROT_WRITE)) {
			if (!host_write(outputs[i].address, outputs[i].data, outputs[i].size)) {
				unlock_vm(vm);
				return false;
			}
		} else {
			memcpy((void*)outputs[i].address, outputs[i].data, outputs[i].size);
		}
	}
	unlock_vm(vm);
	return true;
}

bool emu_arm64_vm_write(struct emu_arm64_vm* vm, uintptr_t address, const void* data, size_t size)
{
	// One output is published by itself, so the mappings only need to stay as they are (a shared lock): the guest's
	// stores of all threads, which come here, do not wait for each other.
	lock_vm(vm, false);
	bool written = access_locked(vm, address, size, PROT_WRITE);
	if (written && size)
		memcpy((void*)address, data, size);
	else if (!written && host_range(vm, address, size))
		written = host_write(address, data, size);
	unlock_vm(vm);
	return written;
}

static enum darling_emu_arm64_exchange exchange_locked(const struct emu_arm64_vm* vm, uintptr_t address,
	void* expected, const void* replacement, size_t size)
{
	if (!size || (address & (size - 1)) || (!access_locked(vm, address, size, PROT_READ | PROT_WRITE) &&
		!host_access(vm, address, size, PROT_READ | PROT_WRITE)))
		return DARLING_EMU_ARM64_EXCHANGE_FAULT;
#define EXCHANGE(type) do { \
		type old_value, new_value; \
		memcpy(&old_value, expected, sizeof(type)); \
		memcpy(&new_value, replacement, sizeof(type)); \
		if (__atomic_compare_exchange_n((type*)address, &old_value, new_value, false, \
			__ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) \
			return DARLING_EMU_ARM64_EXCHANGED; \
		memcpy(expected, &old_value, sizeof(type)); \
		return DARLING_EMU_ARM64_MISMATCH; \
	} while (0)
	switch (size) {
	case 1: EXCHANGE(uint8_t);
	case 2: EXCHANGE(uint16_t);
	case 4: EXCHANGE(uint32_t);
	case 8: EXCHANGE(uint64_t);
	case 16: EXCHANGE(__uint128_t);
	default: return DARLING_EMU_ARM64_EXCHANGE_FAULT;
	}
#undef EXCHANGE
}

enum darling_emu_arm64_exchange emu_arm64_vm_exchange(struct emu_arm64_vm* vm, uintptr_t address,
	void* expected, const void* replacement, size_t size)
{
	// The compare-exchange is a single host atomic, so like a plain write it only needs the mappings to stay as they
	// are (a shared lock). An exclusive lock made every guest atomic of every thread wait for all the others.
	lock_vm(vm, false);
	const enum darling_emu_arm64_exchange result = exchange_locked(vm, address, expected, replacement, size);
	unlock_vm(vm);
	return result;
}

long emu_arm64_vm_map(struct emu_arm64_vm* vm, uintptr_t addr, size_t size, int prot, int flags, int fd, off_t offset)
{
	lock_vm(vm, true);
	const long result = map_locked(vm, addr, size, prot, flags, fd, offset);
	unlock_vm(vm);
	return result;
}

long emu_arm64_vm_map_owned(struct emu_arm64_vm* vm, size_t size, const void* initial, int prot, uint64_t* owner)
{
	lock_vm(vm, true);
	long result = -ENOSPC;
	if (vm->next_owner < UINT64_MAX) {
		result = map_locked(vm, 0, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		if (result >= 0) {
			*owner = ++vm->next_owner;
			vm->regions[first_overlap(vm, result)].owner = *owner;
			if (initial)
				memcpy((void*)(uintptr_t)result, initial, size);
			const long error = protect_locked(vm, result, size, prot);
			if (error < 0) {
				unmap_locked(vm, result, size, *owner);
				result = error;
			}
		}
	}
	unlock_vm(vm);
	return result;
}

static bool owns_locked(struct emu_arm64_vm* vm, uintptr_t address, size_t size, uint64_t owner, int prot)
{
	if (!owner || !size || size > UINTPTR_MAX - address)
		return false;
	const uintptr_t end = address + size;
	for (size_t i = first_overlap(vm, address); address < end && i < vm->count; ++i) {
		const struct emu_arm64_region* region = &vm->regions[i];
		if (region->start > address || region->owner != owner || (region->prot & prot) != prot)
			break;
		address = region->end;
	}
	return address >= end;
}

bool emu_arm64_vm_owns(struct emu_arm64_vm* vm, uintptr_t address, size_t size, uint64_t owner)
{
	lock_vm(vm, false);
	const bool result = owns_locked(vm, address, size, owner, PROT_NONE);
	unlock_vm(vm);
	return result;
}

bool emu_arm64_vm_read_owned(struct emu_arm64_vm* vm, uintptr_t address, void* data, size_t size, uint64_t owner)
{
	lock_vm(vm, false);
	const bool result = owns_locked(vm, address, size, owner, PROT_READ);
	if (result)
		memcpy(data, (const void*)address, size);
	unlock_vm(vm);
	return result;
}

bool emu_arm64_vm_write_owned(struct emu_arm64_vm* vm, uintptr_t address, const void* data, size_t size, uint64_t owner)
{
	lock_vm(vm, false);
	const bool result = owns_locked(vm, address, size, owner, PROT_WRITE);
	if (result)
		memcpy((void*)address, data, size);
	unlock_vm(vm);
	return result;
}

long emu_arm64_vm_unmap_owned(struct emu_arm64_vm* vm, uintptr_t addr, size_t size, uint64_t owner)
{
	if (!owner)
		return -EINVAL;
	lock_vm(vm, true);
	const long result = unmap_locked(vm, addr, size, owner);
	unlock_vm(vm);
	return result;
}

long emu_arm64_vm_protect(struct emu_arm64_vm* vm, uintptr_t addr, size_t size, int prot)
{
	lock_vm(vm, true);
	const long result = protect_locked(vm, addr, size, prot);
	unlock_vm(vm);
	return result;
}

// Whether the advice may change what the memory contains.
static bool discards(int advice)
{
	return advice == MADV_FREE || advice == MADV_DONTNEED;
}

static bool has_code(const struct emu_arm64_vm* vm, uintptr_t start, uintptr_t end)
{
	for (size_t i = first_overlap(vm, start); i < vm->count && vm->regions[i].start < end; ++i)
		if (vm->regions[i].prot & PROT_EXEC)
			return true;
	return false;
}

// Advice that needs no record: Linux gets it for the guest's own mappings only. As madvise(2) does, it is applied to
// all of them before a hole is reported.
static long hint_locked(struct emu_arm64_vm* vm, uintptr_t addr, size_t size, int advice)
{
	const uintptr_t end = addr + size;
	bool hole = false;
	for (size_t i = first_overlap(vm, addr); addr < end; ++i) {
		if (i == vm->count || vm->regions[i].start >= end) {
			hole = true;
			break;
		}
		const uintptr_t start = vm->regions[i].start > addr ? vm->regions[i].start : addr;
		const uintptr_t limit = vm->regions[i].end < end ? vm->regions[i].end : end;
		hole |= start > addr;
		if (madvise((void*)start, limit - start, advice) < 0)
			return -errno;
		if (discards(advice) && (vm->regions[i].prot & PROT_EXEC))
			invalidate(vm, start, limit - start);
		addr = limit;
	}
	return hole ? -ENOMEM : 0;
}

long emu_arm64_vm_advise(struct emu_arm64_vm* vm, uintptr_t addr, size_t size, int advice)
{
	bool record = false;
	switch (advice) {
	case MADV_DONTFORK:
	case MADV_DOFORK:
		record = true;
		break;
	case MADV_NORMAL:
	case MADV_RANDOM:
	case MADV_SEQUENTIAL:
	case MADV_WILLNEED:
	case MADV_DONTNEED:
	case MADV_FREE:
	case MADV_COLD:
	case MADV_PAGEOUT:
	case MADV_POPULATE_READ:
	case MADV_POPULATE_WRITE:
		break;
	default:
		return -EINVAL;
	}
	if (!record && !size)
		return madvise((void*)addr, 0, advice) < 0 ? -errno : 0;
	if (!record && !page_span(addr, &size))
		return -EINVAL;
	// Dropping translations needs the exclusive lock, a hint about data does not.
	bool exclusive = record;
	long result;
	for (;;) {
		lock_vm(vm, exclusive);
		if (record) {
			result = advise_locked(vm, addr, size, advice);
			break;
		}
		if (exclusive || !discards(advice) || !has_code(vm, addr, addr + size)) {
			result = hint_locked(vm, addr, size, advice);
			break;
		}
		unlock_vm(vm);
		exclusive = true;
	}
	unlock_vm(vm);
	return result;
}

long emu_arm64_vm_unmap(struct emu_arm64_vm* vm, uintptr_t addr, size_t size)
{
	lock_vm(vm, true);
	const long result = unmap_locked(vm, addr, size, 0);
	unlock_vm(vm);
	return result;
}

long emu_arm64_vm_futex_wake(struct emu_arm64_vm* vm, uintptr_t address, int flags, int count, uint32_t bitset)
{
	lock_vm(vm, false);
	long result = -EFAULT;
	if (access_locked(vm, address, sizeof(uint32_t), PROT_READ)) {
		result = syscall(SYS_futex, address, FUTEX_WAKE_BITSET | flags, count, NULL, NULL, bitset);
		if (result == -1)
			result = -errno;
	}
	unlock_vm(vm);
	return result;
}

long emu_arm64_vm_futex_wait(struct emu_arm64_vm* vm, uintptr_t address, int flags, uint32_t expected,
	const struct timespec* limit, clockid_t clock)
{
#if defined(SYS_futex_waitv) && defined(FUTEX_32)
	struct emu_arm64_waiter wait = {.address = address};
	lock_vm(vm, false);
	if (!access_locked(vm, address, sizeof(uint32_t), PROT_READ)) {
		unlock_vm(vm);
		return -EFAULT;
	}

	pthread_mutex_lock(&vm->wait_lock);
	wait.next = vm->waiters;
	vm->waiters = &wait;
	pthread_mutex_unlock(&vm->wait_lock);
	unlock_vm(vm);

	// Waiting on the mapping's private notification word as well as the
	// requested futex lets VM operations interrupt the wait. The kernel
	// checks both expected values together, including if the VM operation
	// started before this syscall entered the kernel.
	struct futex_waitv words[] = {
		{.val = expected, .uaddr = address, .flags = FUTEX_32 | flags},
		{.uaddr = (uintptr_t)&wait.changed, .flags = FUTEX_32 | FUTEX_PRIVATE_FLAG},
	};
	long result = emu_arm64_blocking_call(SYS_futex_waitv, (long)words, 2, 0, (long)limit, clock, 0);

	pthread_mutex_lock(&vm->wait_lock);
	struct emu_arm64_waiter** link = &vm->waiters;
	while (*link != &wait)
		link = &(*link)->next;
	*link = wait.next;
	if (atomic_load(&wait.changed)) {
		result = -EINTR;
		pthread_cond_broadcast(&vm->wait_changed);
	}
	pthread_mutex_unlock(&vm->wait_lock);
	return result;
#else
	return -ENOSYS;
#endif
}
