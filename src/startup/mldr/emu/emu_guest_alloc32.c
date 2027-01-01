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
#include <sys/shm.h>
#include <unistd.h>

#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif
// x86-only flag that the i386 kernel ignores.
#define GUEST_MAP_32BIT 0x40
#define GUEST_PAGE      4096ULL
// A hint below this is not taken: a host whose vm.mmap_min_addr is 65536 refuses it anyway, and the addresses there are the
// system's globals of a classic process (ppc/emu_ppc_lowmem.c), which a mapping of the program's own would hide
#define LOWEST_HINT     0x10000u

// On a host with 16 KiB pages the kernel answers EINVAL to a 4 KiB-aligned fixed mapping. FEX refuses such hosts, so an
// i386 guest needs a 4 KiB-page kernel (a muvm guest); a PowerPC guest runs on them, see `released`.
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

// A sorted list of disjoint, non-adjacent ranges: the allocator's own, or the ones known to be taken.
struct range_list {
	struct emu_guest_range** ranges;
	size_t* count;
	size_t* cap;
};

static struct range_list own_ranges(struct emu_guest_space32* space)
{
	return (struct range_list){ &space->ranges, &space->count, &space->cap };
}

static struct range_list taken_ranges(struct emu_guest_space32* space)
{
	return (struct range_list){ &space->taken, &space->taken_count, &space->taken_cap };
}

static struct range_list released_pieces(struct emu_guest_space32* space)
{
	return (struct range_list){ &space->released, &space->released_count, &space->released_cap };
}

static struct range_list attached_segments(struct emu_guest_space32* space)
{
	return (struct range_list){ &space->attached, &space->attached_count, &space->attached_cap };
}

static long range_reserve_slot(struct range_list list)
{
	if (*list.count < *list.cap)
		return 0;
	size_t cap = *list.cap ? *list.cap * 2 : 16;
	// The table comes from the C library: this runs under space->lock, which the low heap takes (while it holds its
	// own lock) to map memory, so an allocation from the low heap here could deadlock against another thread's.
	emu_lowheap32_host_alloc_begin();
	struct emu_guest_range* ranges = realloc(*list.ranges, cap * sizeof(*ranges));
	emu_lowheap32_host_alloc_end();
	if (!ranges)
		return -ENOMEM;
	*list.ranges = ranges;
	*list.cap = cap;
	return 0;
}

// Records [start, end), merging with the ranges it touches.
static long list_add(struct range_list list, uint64_t start, uint64_t end)
{
	size_t count = *list.count;
	size_t first = 0;
	while (first < count && (*list.ranges)[first].end < start)
		first++;
	size_t last = first;
	while (last < count && (*list.ranges)[last].start <= end) {
		if ((*list.ranges)[last].start < start)
			start = (*list.ranges)[last].start;
		if ((*list.ranges)[last].end > end)
			end = (*list.ranges)[last].end;
		last++;
	}
	if (last == first) {
		long rc = range_reserve_slot(list);
		if (rc != 0)
			return rc;
		struct emu_guest_range* ranges = *list.ranges;
		memmove(&ranges[first + 1], &ranges[first], (count - first) * sizeof(*ranges));
		(*list.count)++;
	} else {
		struct emu_guest_range* ranges = *list.ranges;
		memmove(&ranges[first + 1], &ranges[last], (count - last) * sizeof(*ranges));
		*list.count -= last - first - 1;
	}
	(*list.ranges)[first].start = start;
	(*list.ranges)[first].end = end;
	return 0;
}

// Forgets [start, end). A range split in two whose upper half cannot be recorded stays unrecorded: for `taken` that
// only makes the search try it and be refused by the kernel (placements never replace a mapping), and for `released`
// it leaks the host page, never loses it.
static void list_remove(struct range_list list, uint64_t start, uint64_t end)
{
	for (size_t i = 0; i < *list.count;) {
		struct emu_guest_range* r = &(*list.ranges)[i];
		if (r->end <= start || r->start >= end) {
			i++;
		} else if (r->start < start && r->end > end) {
			if (range_reserve_slot(list) == 0) {
				struct emu_guest_range* ranges = *list.ranges;
				r = &ranges[i];
				memmove(&ranges[i + 2], &ranges[i + 1], (*list.count - i - 1) * sizeof(*ranges));
				(*list.count)++;
				ranges[i + 1].start = end;
				ranges[i + 1].end = r->end;
			}
			(*list.ranges)[i].end = start;
			i += 2;
		} else if (r->start < start) {
			r->end = start;
			i++;
		} else if (r->end > end) {
			r->start = end;
			i++;
		} else {
			memmove(r, r + 1, (*list.count - i - 1) * sizeof(*r));
			(*list.count)--;
		}
	}
}

// Records [start, end) as ours, merging with the ranges it touches; it is no longer taken by anyone else.
static long range_add(struct emu_guest_space32* space, uint64_t start, uint64_t end)
{
	list_remove(taken_ranges(space), start, end);
	return list_add(own_ranges(space), start, end);
}

// [start, end) no longer belongs to the segments attached there.
static void cut_attached(struct emu_guest_space32* space, uint64_t start, uint64_t end)
{
	for (size_t i = 0; i < space->attached_count;) {
		struct emu_guest_range* segment = &space->attached[i];
		if (segment->start >= end || segment->end <= start) {
			i++;
		} else if (segment->start < start) {
			segment->end = start;
			i++;
		} else {
			*segment = space->attached[--space->attached_count];
		}
	}
}

// Forgets [start, end), which is free now.
static void range_remove(struct emu_guest_space32* space, uint64_t start, uint64_t end)
{
	list_remove(own_ranges(space), start, end);
	list_remove(taken_ranges(space), start, end);
	list_remove(released_pieces(space), start, end);
	cut_attached(space, start, end);
}

// A placement at [start, end) was refused because something the allocator does not own is there. Without this,
// a search would try every place again each time, one size further down, and a guest whose own mappings fill
// the top of the window (compatibility mode, see emu_guest32_set_guest_maps_directly()) made each thread's
// allocation walk past all of them. If it cannot be recorded, the caller's lowered ceiling still steps over it.
static long note_taken(struct emu_guest_space32* space, uint64_t start, uint64_t end)
{
	return list_add(taken_ranges(space), start, end);
}

// Whether [start, end) lies in one range of a list (the ranges are merged, so no gap hides between two).
static int list_covers(const struct emu_guest_range* ranges, size_t count, uint64_t start, uint64_t end)
{
	for (size_t i = 0; i < count; i++) {
		if (ranges[i].start <= start && ranges[i].end >= end)
			return 1;
	}
	return 0;
}

static int range_covered(const struct emu_guest_space32* space, uint64_t start, uint64_t end)
{
	return list_covers(space->ranges, space->count, start, end);
}

// Bookkeeping for a mapping of host pages [start, end) of which the guest asked for [start, used): it will only
// give that much back. A last page that was mapped before keeps what is known of its other pieces, as the guest may
// still count them as its own.
static void note_pieces(struct emu_guest_space32* space, uint64_t start, uint64_t used, uint64_t end,
	int last_was_mapped)
{
	list_remove(released_pieces(space), start, used);
	if (used < end && !last_was_mapped)
		list_add(released_pieces(space), used, end);
}

// Whether the guest uses nothing of the host page at `page` outside [start, end), which covers only part of it: never
// so for a page that is not ours, as nothing of it is in `released`.
static int page_unused_outside(const struct emu_guest_space32* space, uint64_t page, uint64_t start, uint64_t end)
{
	return (start <= page || list_covers(space->released, space->released_count, page, start)) &&
		(end >= page + unit() || list_covers(space->released, space->released_count, end, page + unit()));
}

// Records pieces of a host page that stays. If that fails the page is never unmapped, which only leaks it.
static void release_pieces(struct emu_guest_space32* space, uint64_t start, uint64_t end)
{
	if (range_covered(space, start, end))
		list_add(released_pieces(space), start, end);
}

// The guest gives back [start, end), in its own 4 KiB pages: the host pages that nothing uses any more are
// unmapped, the pieces in the others are remembered. Returns 0 or -errno.
static long unmap_pieces(struct emu_guest_space32* space, uint64_t start, uint64_t end)
{
	uint64_t lo = start & ~(unit() - 1), hi = align_up(end, unit());
	if (start > lo && !page_unused_outside(space, lo, start, end))
		lo += unit();
	if (end < hi && lo < hi && !page_unused_outside(space, hi - unit(), start, end))
		hi -= unit();
	if (lo < hi) {
		if (munmap((void*)(uintptr_t)lo, hi - lo) != 0)
			return -errno;
		range_remove(space, lo, hi);
	}
	if (start < lo)
		release_pieces(space, start, end < lo ? end : lo);
	if (end > hi)
		release_pieces(space, hi, end);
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

// The start of the highest gap of `size` bytes that lies in the window below `ceiling`, or 0. Neither the ranges
// of the allocator nor the ones known to be taken are a gap.
static uint64_t highest_gap(const struct emu_guest_space32* space, uint64_t size, uint64_t ceiling)
{
	uint64_t limit = space->window_hi < ceiling ? space->window_hi : ceiling;
	size_t own = space->count, taken = space->taken_count;
	while (limit > space->window_lo) {
		while (own > 0 && space->ranges[own - 1].start >= limit)
			own--;
		while (taken > 0 && space->taken[taken - 1].start >= limit)
			taken--;
		// of the ranges that start below the limit, the one that reaches highest
		const struct emu_guest_range* below = own > 0 ? &space->ranges[own - 1] : NULL;
		if (taken > 0 && (below == NULL || space->taken[taken - 1].end > below->end))
			below = &space->taken[taken - 1];
		uint64_t floor = below != NULL && below->end > space->window_lo ? below->end : space->window_lo;
		if (floor < limit && limit - floor >= size) {
			uint64_t at = (limit - size) & ~(unit() - 1);
			if (at >= floor)
				return at;
		}
		if (below == NULL)
			break;
		limit = below->start;
	}
	return 0;
}

// The start of the lowest gap of `size` bytes in the window below `ceiling`, or 0.
static uint64_t lowest_gap(const struct emu_guest_space32* space, uint64_t size, uint64_t ceiling)
{
	uint64_t at = align_up(space->window_lo, unit());
	size_t own = 0, taken = 0;
	for (;;) {
		// of the two lists, the range that starts first
		const struct emu_guest_range* next = own < space->count ? &space->ranges[own] : NULL;
		int from_taken = taken < space->taken_count && (next == NULL || space->taken[taken].start < next->start);
		if (from_taken)
			next = &space->taken[taken];
		uint64_t limit = next != NULL && next->start < ceiling ? next->start : ceiling;
		if (at + size <= limit)
			return at;
		if (next == NULL || next->start >= ceiling)
			return 0;
		if (next->end > at)
			at = align_up(next->end, unit());
		if (from_taken)
			taken++;
		else
			own++;
	}
}

// Where to place a mapping. A window that reaches above 2 GiB is filled from the bottom while there is room below
// 2 GiB, so that the rest of it stays in one piece for a large request; else the highest gap.
//
// QUIRK: the memory of a 32-bit process lies below 0x80000000. Not documented. Evidence: black-box observation on
// macOS 10.14.4 (tier 2): malloc, NewPtr and mmap of an i386 process returned addresses from 0xfa000 to 0x7c302800,
// also with 768 MiB allocated. Programs compare pointers as signed numbers and take a higher one for an error.
// Test: test_quirk_placement_below_2g (tests/mldr/guest_alloc32.c).
static uint64_t find_gap(const struct emu_guest_space32* space, uint64_t size, uint64_t ceiling)
{
	const uint64_t signed_top = 0x80000000ULL;
	uint64_t at = 0;
	if (space->window_hi > signed_top)
		at = lowest_gap(space, size, ceiling < signed_top ? ceiling : signed_top);
	return at ? at : highest_gap(space, size, ceiling);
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

	const uint64_t asked = align_up(len, GUEST_PAGE);
	long ret;
	pthread_mutex_lock(&space->lock);
	if (flags & (MAP_FIXED | MAP_FIXED_NOREPLACE)) {
		if ((uint64_t)addr + size > EMU_GUEST32_TOP) {
			ret = -ENOMEM;
		} else {
			// MAP_FIXED replaces what is there; MAP_FIXED_NOREPLACE cannot, the kernel refuses it.
			// Known limits on a host with larger pages: MAP_FIXED over part of a host page replaces the other pieces,
			// and MAP_FIXED_NOREPLACE at a piece given back while its host page stays gets -EEXIST (the page's
			// protection and sharing are not known here, so it cannot be handed out again in place).
			ret = (flags & MAP_FIXED_NOREPLACE) ? 0 : refuse_host_range(space, "mmap", addr, addr + size, -ENOMEM);
			const int last_was_mapped = range_covered(space, addr + size - unit(), addr + size);
			if (ret == 0)
				ret = map_at(addr, size, prot, flags, fd, offset);
			if (ret == 0) {
				cut_attached(space, addr, addr + size);
				ret = range_add(space, addr, addr + size);
			}
			if (ret == 0) {
				note_pieces(space, addr, addr + asked, addr + size, last_was_mapped);
				ret = addr;
			}
		}
		pthread_mutex_unlock(&space->lock);
		return ret;
	}

	flags &= ~MAP_FIXED_NOREPLACE;
	// A hint is honoured when its range is free, as Linux does; otherwise the highest gap in the window.
	uint64_t ceiling = EMU_GUEST32_TOP;
	uint64_t at = align_up(addr, unit());
	int hinted = addr >= LOWEST_HINT && at + size <= EMU_GUEST32_TOP;
	int forgot_taken = 0;
	for (;;) {
		if (!hinted)
			at = find_gap(space, size, ceiling);
		if (!at && !forgot_taken && space->taken_count != 0) {
			// what was taken may have been freed since: search the whole window once more
			forgot_taken = 1;
			space->taken_count = 0;
			ceiling = EMU_GUEST32_TOP;
			continue;
		}
		if (!at) {
			ret = -ENOMEM;
			break;
		}
		ret = map_at(at, size, prot, flags | MAP_FIXED_NOREPLACE, fd, offset);
		if (ret == 0) {
			ret = range_add(space, at, at + size);
			if (ret == 0) {
				note_pieces(space, at, at + asked, at + size, 0);
				ret = (long)at;
			}
			break;
		}
		if (hinted) {
			hinted = 0; // Linux ignores a hint it cannot use (taken, below mmap_min_addr, ...) and places elsewhere
			continue;
		}
		if (ret != -EEXIST)
			break;
		// the gap search steps over a recorded range; without the record the ceiling has to
		if (note_taken(space, at, at + size) != 0)
			ceiling = at;
	}
	pthread_mutex_unlock(&space->lock);
	return ret;
}

long emu_guest32_munmap(struct emu_guest_space32* space, uint32_t addr, uint32_t len)
{
	if ((addr & (GUEST_PAGE - 1)) || len == 0)
		return -EINVAL;
	const uint64_t size = align_up(len, GUEST_PAGE);
	if ((uint64_t)addr + size > EMU_GUEST32_TOP)
		return -EINVAL;
	pthread_mutex_lock(&space->lock);
	long ret = space->guest_maps_directly ? 0 : refuse_host_range(space, "munmap", addr, (uint64_t)addr + size, -EINVAL);
	if (ret == 0)
		ret = unmap_pieces(space, addr, (uint64_t)addr + size);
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
	const uint64_t old_asked = align_up(old_len, GUEST_PAGE);
	const uint64_t new_asked = align_up(new_len, GUEST_PAGE);

	pthread_mutex_lock(&space->lock);
	uint64_t at = old_addr;
	long ret = refuse_host_range(space, "mremap", old_addr, (uint64_t)old_addr + old_size, -EINVAL);
	if (ret != 0) {
		pthread_mutex_unlock(&space->lock);
		return ret;
	}
	// Known limits on a host with larger pages: growing or moving a piece of a host page shared with other pieces takes
	// the whole host page or overlaps them, and grown bytes may hold old data, also after a shrink of the same mapping.
	// A shrink is an munmap of the tail; the kernel's own would drop whole host pages.
	if (unit() > GUEST_PAGE && !(flags & MREMAP_FIXED) && new_asked != 0 && new_asked < old_asked &&
	    !(old_addr & (unit() - 1))) {
		if (msync((void*)(uintptr_t)old_addr, unit(), MS_ASYNC) != 0)
			ret = -EFAULT;
		else
			ret = unmap_pieces(space, old_addr + new_asked, old_addr + old_asked) ?: (long)old_addr;
		pthread_mutex_unlock(&space->lock);
		return ret;
	}
	if (flags & MREMAP_FIXED)
		at = new_addr;
	int last_was_mapped = new_size != 0 && range_covered(space, at + new_size - unit(), at + new_size);
	if (flags & MREMAP_FIXED) {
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
			last_was_mapped = 0; // the target is a gap
			while ((at = find_gap(space, new_size, ceiling)) != 0) {
				ret = map_at(at, new_size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
				if (ret == -EEXIST) {
					if (note_taken(space, at, at + new_size) != 0)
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
		// A mapping that stays in place and does not shrink keeps its released pieces.
		if (at != old_addr || new_size < old_size)
			range_remove(space, old_addr, (uint64_t)old_addr + old_size);
		if (at != old_addr)
			cut_attached(space, at, at + new_size);
		ret = range_add(space, at, at + new_size);
	}
	if (ret == 0) {
		note_pieces(space, at, at + new_asked, at + new_size, last_was_mapped);
		ret = (long)at;
	}
	pthread_mutex_unlock(&space->lock);
	return ret;
}

long emu_guest32_shmat(struct emu_guest_space32* space, int shmid, uint32_t addr, int flags, uint32_t* size)
{
	struct shmid_ds info;
	if (flags & SHM_REMAP)
		return -EINVAL;
	if (shmctl(shmid, IPC_STAT, &info) != 0)
		return -errno;
	const uint64_t len = align_up(info.shm_segsz, unit());
	if (len >= EMU_GUEST32_TOP)
		return -ENOMEM;
	int place = MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE;
	if (addr != 0) {
		if (flags & SHM_RND)
			addr &= ~(uint32_t)(unit() - 1);
		if (addr == 0 || (addr & (unit() - 1)))
			return -EINVAL;
		place |= MAP_FIXED_NOREPLACE;
	}

	// Hold the place first: the segment then replaces only that.
	const long at = emu_guest32_mmap(space, addr, (uint32_t)len, PROT_NONE, place, -1, 0);
	if (at < 0)
		return addr != 0 ? -EINVAL : at;
	pthread_mutex_lock(&space->lock);
	long ret = range_reserve_slot(attached_segments(space));
	if (ret == 0 && shmat(shmid, (void*)(uintptr_t)at, (flags & (SHM_RDONLY | SHM_EXEC)) | SHM_REMAP) == (void*)-1)
		ret = -errno;
	if (ret == 0)
		space->attached[space->attached_count++] = (struct emu_guest_range){ (uint64_t)at, (uint64_t)at + len };
	pthread_mutex_unlock(&space->lock);
	if (ret != 0) {
		emu_guest32_munmap(space, (uint32_t)at, (uint32_t)len);
		return ret;
	}
	*size = (uint32_t)len;
	return at;
}

long emu_guest32_shmdt(struct emu_guest_space32* space, uint32_t addr, uint32_t* size)
{
	long ret = -EINVAL;
	pthread_mutex_lock(&space->lock);
	for (size_t i = 0; i < space->attached_count; i++) {
		const struct emu_guest_range segment = space->attached[i];
		if (segment.start != addr)
			continue;
		ret = shmdt((void*)(uintptr_t)addr) != 0 ? -errno : 0;
		if (ret == 0) {
			range_remove(space, segment.start, segment.end);
			*size = (uint32_t)(segment.end - segment.start);
		}
		break;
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
