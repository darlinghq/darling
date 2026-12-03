#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "fex_guest_alloc32.h"
#include <errno.h>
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

static uint64_t unit(void)
{
	long page = sysconf(_SC_PAGESIZE);
	return page > (long)GUEST_PAGE ? (uint64_t)page : GUEST_PAGE;
}

static uint64_t align_up(uint64_t v, uint64_t a)
{
	return (v + a - 1) & ~(a - 1);
}

void fex_guest32_init(struct fex_guest_space32* space, uint64_t window_lo, uint64_t window_hi)
{
	memset(space, 0, sizeof(*space));
	pthread_mutex_init(&space->lock, NULL);
	space->window_lo = window_lo;
	space->window_hi = window_hi;
}

static struct fex_guest_space32 g_default_space;
static pthread_once_t g_default_once = PTHREAD_ONCE_INIT;

static void init_default_space(void)
{
	fex_guest32_init(&g_default_space, FEX_GUEST32_WINDOW_LO, FEX_GUEST32_WINDOW_HI);
}

struct fex_guest_space32* fex_guest32_default(void)
{
	pthread_once(&g_default_once, init_default_space);
	return &g_default_space;
}

static long range_reserve_slot(struct fex_guest_space32* space)
{
	if (space->count < space->cap)
		return 0;
	size_t cap = space->cap ? space->cap * 2 : 16;
	struct fex_guest_range* ranges = realloc(space->ranges, cap * sizeof(*ranges));
	if (!ranges)
		return -ENOMEM;
	space->ranges = ranges;
	space->cap = cap;
	return 0;
}

// Records [start, end) as ours, merging with the ranges it touches.
static long range_add(struct fex_guest_space32* space, uint64_t start, uint64_t end)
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
static void range_remove(struct fex_guest_space32* space, uint64_t start, uint64_t end)
{
	for (size_t i = 0; i < space->count;) {
		struct fex_guest_range* r = &space->ranges[i];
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

// The start of the highest gap of `size` bytes that lies in the window below `ceiling`, or 0.
static uint64_t find_gap(const struct fex_guest_space32* space, uint64_t size, uint64_t ceiling)
{
	uint64_t limit = space->window_hi < ceiling ? space->window_hi : ceiling;
	uint64_t floor = space->window_lo;
	for (size_t i = space->count; i-- > 0 && floor < limit;) {
		const struct fex_guest_range* r = &space->ranges[i];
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

long fex_guest32_mmap(struct fex_guest_space32* space, uint32_t addr, uint32_t len, int prot, int flags,
	int fd, uint64_t offset)
{
	flags &= ~GUEST_MAP_32BIT;
	if (len == 0)
		return -EINVAL;
	const uint64_t size = align_up(len, unit());
	if (size >= FEX_GUEST32_TOP)
		return -ENOMEM;

	long ret;
	pthread_mutex_lock(&space->lock);
	if (flags & (MAP_FIXED | MAP_FIXED_NOREPLACE)) {
		if ((uint64_t)addr + size > FEX_GUEST32_TOP) {
			ret = -ENOMEM;
		} else {
			ret = map_at(addr, size, prot, flags, fd, offset);
			if (ret == 0)
				ret = range_add(space, addr, addr + size) ?: (long)addr;
		}
		pthread_mutex_unlock(&space->lock);
		return ret;
	}

	flags &= ~MAP_FIXED_NOREPLACE;
	// A hint is honoured when its range is free, as Linux does; otherwise the highest gap in the window.
	uint64_t ceiling = FEX_GUEST32_TOP;
	uint64_t at = align_up(addr, unit());
	int hinted = addr && at + size <= FEX_GUEST32_TOP;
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
		if (ret != -EEXIST)
			break;
		if (hinted)
			hinted = 0;
		else
			ceiling = at;
	}
	pthread_mutex_unlock(&space->lock);
	return ret;
}

long fex_guest32_munmap(struct fex_guest_space32* space, uint32_t addr, uint32_t len)
{
	if ((addr & (GUEST_PAGE - 1)) || len == 0)
		return -EINVAL;
	const uint64_t size = align_up(len, unit());
	if ((uint64_t)addr + size > FEX_GUEST32_TOP)
		return -EINVAL;
	pthread_mutex_lock(&space->lock);
	long ret = munmap((void*)(uintptr_t)addr, size) == 0 ? 0 : -errno;
	if (ret == 0)
		range_remove(space, addr, (uint64_t)addr + size);
	pthread_mutex_unlock(&space->lock);
	return ret;
}

long fex_guest32_mremap(struct fex_guest_space32* space, uint32_t old_addr, uint32_t old_len, uint32_t new_len,
	int flags, uint32_t new_addr)
{
	if ((flags & ~(MREMAP_MAYMOVE | MREMAP_FIXED)) || ((flags & MREMAP_FIXED) && !(flags & MREMAP_MAYMOVE)) ||
	    (old_addr & (GUEST_PAGE - 1)))
		return -EINVAL;
	const uint64_t old_size = align_up(old_len, unit());
	const uint64_t new_size = align_up(new_len, unit());
	if ((uint64_t)old_addr + old_size > FEX_GUEST32_TOP || new_size >= FEX_GUEST32_TOP)
		return -EINVAL;

	pthread_mutex_lock(&space->lock);
	uint64_t at = old_addr;
	long ret = 0;
	if (flags & MREMAP_FIXED) {
		at = new_addr;
		if ((new_addr & (GUEST_PAGE - 1)) || at + new_size > FEX_GUEST32_TOP)
			ret = -EINVAL;
		else
			ret = mremap((void*)(uintptr_t)old_addr, old_size, new_size, MREMAP_MAYMOVE | MREMAP_FIXED,
				(void*)(uintptr_t)at) == MAP_FAILED ? -errno : 0;
	} else if (mremap((void*)(uintptr_t)old_addr, old_size, new_size, 0) == MAP_FAILED) {
		ret = -errno;
		// No room to grow in place: move to a free gap, which has to be held first because MREMAP_FIXED
		// replaces whatever is at its target.
		if (ret == -ENOMEM && (flags & MREMAP_MAYMOVE)) {
			uint64_t ceiling = FEX_GUEST32_TOP;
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

void fex_guest32_set_brk(struct fex_guest_space32* space, uint32_t start)
{
	pthread_mutex_lock(&space->lock);
	space->brk_start = start;
	space->brk_cur = start;
	space->brk_mapped_end = align_up(start, unit());
	pthread_mutex_unlock(&space->lock);
}

uint32_t fex_guest32_brk(struct fex_guest_space32* space, uint32_t addr)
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
