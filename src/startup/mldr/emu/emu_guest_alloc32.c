#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_guest_alloc32.h"
#include "emu_lowheap32.h"
#include "emu_syscall_shared.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif
// x86-only flag that the i386 kernel ignores.
#define GUEST_MAP_32BIT 0x40
#define GUEST_PAGE      4096ULL

// On a host with 16 KiB pages the kernel answers EINVAL to a 4 KiB-aligned fixed mapping; the backend refuses such hosts
// too, so an i386 guest needs a 4 KiB-page kernel (a muvm guest).
static uint64_t unit(void)
{
	long page = sysconf(_SC_PAGESIZE);
	return page > (long)GUEST_PAGE ? (uint64_t)page : GUEST_PAGE;
}

static uint64_t align_up(uint64_t v, uint64_t a)
{
	return (v + a - 1) & ~(a - 1);
}

void emu_guest32_init(struct emu_guest_space32* space, uint64_t window_lo, uint64_t window_hi)
{
	memset(space, 0, sizeof(*space));
	pthread_mutex_init(&space->lock, NULL);
	space->maps_path = "/proc/self/maps";
	space->window_lo = window_lo;
	space->window_hi = window_hi;
}

static struct emu_guest_space32 g_default_space;
static pthread_once_t g_default_once = PTHREAD_ONCE_INIT;

static void init_default_space(void)
{
	emu_guest32_init(&g_default_space, EMU_GUEST32_WINDOW_LO, EMU_GUEST32_WINDOW_HI);
	emu_guest32_report_host_mappings(&g_default_space);
}

struct emu_guest_space32* emu_guest32_default(void)
{
	pthread_once(&g_default_once, init_default_space);
	return &g_default_space;
}

void emu_guest32_fork_lock(void)
{
	pthread_mutex_lock(&emu_guest32_default()->lock);
}

void emu_guest32_fork_unlock(int is_child)
{
	struct emu_guest_space32* space = emu_guest32_default();
	if (is_child)
		pthread_mutex_init(&space->lock, NULL);
	else
		pthread_mutex_unlock(&space->lock);
}

static long range_reserve_slot(struct emu_guest_space32* space)
{
	if (space->count < space->cap)
		return 0;
	size_t cap = space->cap ? space->cap * 2 : 16;
	// The table comes from the C library: this runs under space->lock, which the low heap takes (while it holds its
	// own lock) to map memory, so an allocation from the low heap here could deadlock against another thread's.
	emu_lowheap32_host_alloc_begin();
	struct emu_guest_range* ranges = realloc(space->ranges, cap * sizeof(*ranges));
	emu_lowheap32_host_alloc_end();
	if (!ranges)
		return -ENOMEM;
	space->ranges = ranges;
	space->cap = cap;
	return 0;
}

// Records [start, end) as ours, merging with the ranges it touches.
static long range_add(struct emu_guest_space32* space, uint64_t start, uint64_t end)
{
	size_t first = 0;
	while (first < space->count && space->ranges[first].end < start)
		first++;
	size_t last = first;
	while (last < space->count && space->ranges[last].start <= end) {
		if (space->ranges[last].start < start)
			start = space->ranges[last].start;
		if (space->ranges[last].end > end)
			end = space->ranges[last].end;
		last++;
	}
	if (last == first) {
		long rc = range_reserve_slot(space);
		if (rc != 0)
			return rc;
		memmove(&space->ranges[first + 1], &space->ranges[first], (space->count - first) * sizeof(*space->ranges));
		space->count++;
	} else {
		memmove(&space->ranges[first + 1], &space->ranges[last], (space->count - last) * sizeof(*space->ranges));
		space->count -= last - first - 1;
	}
	space->ranges[first].start = start;
	space->ranges[first].end = end;
	return 0;
}

// Forgets [start, end). A range split in two whose upper half cannot be recorded stays unrecorded: that only
// makes the search try it and be refused by the kernel (placements never replace a mapping).
static void range_remove(struct emu_guest_space32* space, uint64_t start, uint64_t end)
{
	for (size_t i = 0; i < space->count;) {
		struct emu_guest_range* r = &space->ranges[i];
		if (r->end <= start || r->start >= end) {
			i++;
		} else if (r->start < start && r->end > end) {
			if (range_reserve_slot(space) == 0) {
				r = &space->ranges[i];
				memmove(&space->ranges[i + 2], &space->ranges[i + 1], (space->count - i - 1) * sizeof(*space->ranges));
				space->count++;
				space->ranges[i + 1].start = end;
				space->ranges[i + 1].end = r->end;
			}
			space->ranges[i].end = start;
			i += 2;
		} else if (r->start < start) {
			r->end = start;
			i++;
		} else if (r->end > end) {
			r->start = end;
			i++;
		} else {
			memmove(r, r + 1, (space->count - i - 1) * sizeof(*r));
			space->count--;
		}
	}
}

// Whether [start, end) lies in one range of ours (the ranges are merged, so no gap hides between two).
static int range_covered(const struct emu_guest_space32* space, uint64_t start, uint64_t end)
{
	for (size_t i = 0; i < space->count; i++) {
		if (space->ranges[i].start <= start && space->ranges[i].end >= end)
			return 1;
	}
	return 0;
}

// The number of host mappings (as the maps file lists them) that intersect [start, end) where the range is not ours,
// or -1 when the maps file cannot be read (the caller must not take that for "none"). With `print` each is named
// on stderr: the guest never gets those addresses.
static int host_mappings_in(const struct emu_guest_space32* space, uint64_t start, uint64_t end, int print)
{
	// The stream's buffers come from the C library, for the reason given at range_reserve_slot().
	emu_lowheap32_host_alloc_begin();
	FILE* maps = fopen(space->maps_path, "re");
	if (!maps) {
		emu_lowheap32_host_alloc_end();
		return -1;
	}
	int count = 0;
	char line[512];
	while (fgets(line, sizeof(line), maps)) {
		unsigned long long lo, hi;
		if (sscanf(line, "%llx-%llx", &lo, &hi) != 2 || lo >= end || hi <= start)
			continue;
		const uint64_t from = lo > start ? lo : start, to = hi < end ? hi : end;
		if (range_covered(space, from, to))
			continue;
		count++;
		if (print)
			dprintf(2, "[mldr/emu32] host mapping below 4 GiB, never given to the guest: %s", line);
	}
	fclose(maps);
	emu_lowheap32_host_alloc_end();
	return count;
}

int emu_guest32_report_host_mappings(struct emu_guest_space32* space)
{
	pthread_mutex_lock(&space->lock);
	int count = host_mappings_in(space, 0, EMU_GUEST32_TOP, 1);
	pthread_mutex_unlock(&space->lock);
	return count;
}

// A request that would replace, unmap or change a mapping the guest does not own is refused with `error`.
static long refuse_host_range(const struct emu_guest_space32* space, const char* call, uint64_t start, uint64_t end,
	long error)
{
	if (range_covered(space, start, end))
		return 0;
	const int hits = host_mappings_in(space, start, end, 0);
	if (hits == 0)
		return 0;
	if (hits < 0) { // fail closed, and say so once
		static int logged;
		if (!logged) {
			logged = 1;
			dprintf(2, "[mldr/emu32] the host's mappings cannot be read (%s): guest requests outside its own memory are refused\n",
				space->maps_path);
		}
		return error;
	}
	dprintf(2, "[mldr/emu32] guest %s of 0x%llx-0x%llx refused: it covers a host mapping\n", call,
		(unsigned long long)start, (unsigned long long)end);
	return error;
}

long emu_guest32_check_range(struct emu_guest_space32* space, uint32_t addr, uint32_t len)
{
	if ((uint64_t)addr + len > EMU_GUEST32_TOP)
		return -ENOMEM;
	pthread_mutex_lock(&space->lock);
	long ret = refuse_host_range(space, "mprotect", addr, (uint64_t)addr + len, -ENOMEM);
	pthread_mutex_unlock(&space->lock);
	return ret;
}

// The start of the highest gap of `size` bytes that lies in the window below `ceiling`, or 0.
static uint64_t find_gap(const struct emu_guest_space32* space, uint64_t size, uint64_t ceiling)
{
	uint64_t limit = space->window_hi < ceiling ? space->window_hi : ceiling;
	uint64_t floor = space->window_lo;
	for (size_t i = space->count; i-- > 0 && floor < limit;) {
		const struct emu_guest_range* r = &space->ranges[i];
		if (r->start >= limit)
			continue;
		if (r->end < limit && limit - r->end >= size) {
			floor = r->end; // the gap above this range is the one
			break;
		}
		limit = r->start;
	}
	uint64_t at = limit >= size ? (limit - size) & ~(unit() - 1) : 0;
	return at >= floor && at >= space->window_lo ? at : 0;
}

// Maps at exactly `at`; `flags` carries MAP_FIXED or MAP_FIXED_NOREPLACE. Returns 0, or -errno (-EEXIST when
// MAP_FIXED_NOREPLACE finds something else in the range).
static long map_at(uint64_t at, uint64_t size, int prot, int flags, int fd, uint64_t offset)
{
	void* p = mmap((void*)(uintptr_t)at, size, prot, flags, fd, (off_t)offset);
	if (p == MAP_FAILED)
		return -errno;
	if ((uint64_t)(uintptr_t)p == at)
		return 0;
	// A kernel that does not know MAP_FIXED_NOREPLACE took the address as a hint and put the mapping elsewhere.
	munmap(p, size);
	return -EEXIST;
}

long emu_guest32_mmap(struct emu_guest_space32* space, uint32_t addr, uint32_t len, int prot, int flags,
	int fd, uint64_t offset)
{
	flags &= ~GUEST_MAP_32BIT;
	if (len == 0)
		return -EINVAL;
	const uint64_t size = align_up(len, unit());
	if (size >= EMU_GUEST32_TOP)
		return -ENOMEM;

	long ret;
	pthread_mutex_lock(&space->lock);
	if (flags & (MAP_FIXED | MAP_FIXED_NOREPLACE)) {
		if ((uint64_t)addr + size > EMU_GUEST32_TOP) {
			ret = -ENOMEM;
		} else {
			// MAP_FIXED replaces what is there; MAP_FIXED_NOREPLACE cannot, the kernel refuses it.
			ret = (flags & MAP_FIXED_NOREPLACE) ? 0 : refuse_host_range(space, "mmap", addr, addr + size, -ENOMEM);
			if (ret == 0)
				ret = map_at(addr, size, prot, flags, fd, offset);
			if (ret == 0)
				ret = range_add(space, addr, addr + size) ?: (long)addr;
		}
		pthread_mutex_unlock(&space->lock);
		return ret;
	}

	flags &= ~MAP_FIXED_NOREPLACE;
	// A hint is honoured when its range is free, as Linux does; otherwise the highest gap in the window.
	uint64_t ceiling = EMU_GUEST32_TOP;
	uint64_t at = align_up(addr, unit());
	int hinted = addr && at + size <= EMU_GUEST32_TOP;
	for (;;) {
		if (!hinted)
			at = find_gap(space, size, ceiling);
		if (!at) {
			ret = -ENOMEM;
			break;
		}
		ret = map_at(at, size, prot, flags | MAP_FIXED_NOREPLACE, fd, offset);
		if (ret == 0) {
			ret = range_add(space, at, at + size) ?: (long)at;
			break;
		}
		if (hinted) {
			hinted = 0; // Linux ignores a hint it cannot use (taken, below mmap_min_addr, ...) and places elsewhere
			continue;
		}
		if (ret != -EEXIST)
			break;
		ceiling = at;
	}
	pthread_mutex_unlock(&space->lock);
	return ret;
}

long emu_guest32_munmap(struct emu_guest_space32* space, uint32_t addr, uint32_t len)
{
	if ((addr & (GUEST_PAGE - 1)) || len == 0)
		return -EINVAL;
	const uint64_t size = align_up(len, unit());
	if ((uint64_t)addr + size > EMU_GUEST32_TOP)
		return -EINVAL;
	pthread_mutex_lock(&space->lock);
	long ret = space->guest_maps_directly ? 0 : refuse_host_range(space, "munmap", addr, (uint64_t)addr + size, -EINVAL);
	if (ret == 0)
		ret = munmap((void*)(uintptr_t)addr, size) == 0 ? 0 : -errno;
	if (ret == 0)
		range_remove(space, addr, (uint64_t)addr + size);
	pthread_mutex_unlock(&space->lock);
	return ret;
}

void emu_guest32_set_guest_maps_directly(struct emu_guest_space32* space, bool directly)
{
	pthread_mutex_lock(&space->lock);
	space->guest_maps_directly = directly;
	pthread_mutex_unlock(&space->lock);
}

long emu_guest32_mremap(struct emu_guest_space32* space, uint32_t old_addr, uint32_t old_len, uint32_t new_len,
	int flags, uint32_t new_addr)
{
	if ((flags & ~(MREMAP_MAYMOVE | MREMAP_FIXED)) || ((flags & MREMAP_FIXED) && !(flags & MREMAP_MAYMOVE)) ||
	    (old_addr & (GUEST_PAGE - 1)))
		return -EINVAL;
	const uint64_t old_size = align_up(old_len, unit());
	const uint64_t new_size = align_up(new_len, unit());
	if ((uint64_t)old_addr + old_size > EMU_GUEST32_TOP || new_size >= EMU_GUEST32_TOP)
		return -EINVAL;

	pthread_mutex_lock(&space->lock);
	uint64_t at = old_addr;
	long ret = refuse_host_range(space, "mremap", old_addr, (uint64_t)old_addr + old_size, -EINVAL);
	if (ret != 0) {
		pthread_mutex_unlock(&space->lock);
		return ret;
	}
	if (flags & MREMAP_FIXED) {
		at = new_addr;
		if ((new_addr & (GUEST_PAGE - 1)) || at + new_size > EMU_GUEST32_TOP)
			ret = -EINVAL;
		else
			ret = refuse_host_range(space, "mremap", at, at + new_size, -EINVAL);
		if (ret == 0 && mremap((void*)(uintptr_t)old_addr, old_size, new_size, MREMAP_MAYMOVE | MREMAP_FIXED,
			    (void*)(uintptr_t)at) == MAP_FAILED)
			ret = -errno;
	} else if (mremap((void*)(uintptr_t)old_addr, old_size, new_size, 0) == MAP_FAILED) {
		ret = -errno;
		// No room to grow in place: move to a free gap, which has to be held first because MREMAP_FIXED
		// replaces whatever is at its target.
		if (ret == -ENOMEM && (flags & MREMAP_MAYMOVE)) {
			uint64_t ceiling = EMU_GUEST32_TOP;
			ret = -ENOMEM;
			while ((at = find_gap(space, new_size, ceiling)) != 0) {
				ret = map_at(at, new_size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
				if (ret == -EEXIST) {
					ceiling = at;
					continue;
				}
				if (ret == 0 && mremap((void*)(uintptr_t)old_addr, old_size, new_size,
					MREMAP_MAYMOVE | MREMAP_FIXED, (void*)(uintptr_t)at) == MAP_FAILED) {
					ret = -errno;
					munmap((void*)(uintptr_t)at, new_size);
				}
				break;
			}
		}
	}
	if (ret == 0) {
		range_remove(space, old_addr, (uint64_t)old_addr + old_size);
		ret = range_add(space, at, at + new_size) ?: (long)at;
	}
	pthread_mutex_unlock(&space->lock);
	return ret;
}

void emu_guest32_set_brk(struct emu_guest_space32* space, uint32_t start)
{
	pthread_mutex_lock(&space->lock);
	space->brk_start = start;
	space->brk_cur = start;
	space->brk_mapped_end = align_up(start, unit());
	pthread_mutex_unlock(&space->lock);
}

uint32_t emu_guest32_brk(struct emu_guest_space32* space, uint32_t addr)
{
	pthread_mutex_lock(&space->lock);
	if (space->brk_start && addr >= space->brk_start) {
		const uint64_t end = align_up(addr, unit());
		if (end > space->brk_mapped_end) {
			if (map_at(space->brk_mapped_end, end - space->brk_mapped_end, PROT_READ | PROT_WRITE,
				    MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == 0 &&
			    range_add(space, space->brk_mapped_end, end) == 0) {
				space->brk_mapped_end = end;
				space->brk_cur = addr;
			}
		} else {
			if (end < space->brk_mapped_end &&
			    munmap((void*)(uintptr_t)end, space->brk_mapped_end - end) == 0) {
				range_remove(space, end, space->brk_mapped_end);
				space->brk_mapped_end = end;
			}
			if (end == space->brk_mapped_end)
				space->brk_cur = addr;
		}
	}
	uint32_t cur = (uint32_t)space->brk_cur;
	pthread_mutex_unlock(&space->lock);
	return cur;
}

void* emu_guest32_host_mmap(void* addr, size_t len, int prot, int flags, int fd, off_t offset)
{
	if ((uintptr_t)addr >= EMU_GUEST32_TOP || len >= EMU_GUEST32_TOP) {
		errno = EINVAL;
		return MAP_FAILED;
	}
	const long r = emu_guest32_mmap(emu_guest32_default(), (uint32_t)(uintptr_t)addr, (uint32_t)len, prot, flags, fd,
		(uint64_t)offset);
	if (r < 0) {
		errno = (int)-r;
		return MAP_FAILED;
	}
	return (void*)(uintptr_t)r;
}

int emu_guest32_host_munmap(void* addr, size_t len)
{
	if ((uintptr_t)addr >= EMU_GUEST32_TOP || len >= EMU_GUEST32_TOP) {
		errno = EINVAL;
		return -1;
	}
	const long r = emu_guest32_munmap(emu_guest32_default(), (uint32_t)(uintptr_t)addr, (uint32_t)len);
	if (r < 0) {
		errno = (int)-r;
		return -1;
	}
	return 0;
}

// The low heap's own definitions replace these in the programs that link it.
__attribute__((weak)) void emu_lowheap32_host_alloc_begin(void)
{
}

__attribute__((weak)) void emu_lowheap32_host_alloc_end(void)
{
}

__attribute__((weak)) void emu_protect_code_range(uint64_t start, uint64_t length, int prot)
{
	(void)start;
	(void)length;
	(void)prot;
}
