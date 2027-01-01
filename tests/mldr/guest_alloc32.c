#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/shm.h>
#include <sys/wait.h>
#include <unistd.h>
#include "emu/emu_guest_alloc32.h"

#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif

static int failures = 0;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

#define PROT_RW (PROT_READ | PROT_WRITE)
#define ANON    (MAP_PRIVATE | MAP_ANONYMOUS)

static uint64_t unit;
#define U ((uint32_t)unit)

static int is_error(long r)
{
	return r < 0 && r > -4096;
}

// A window of `pages` units that nothing else in the process uses, away from the top of the 4 GiB range. Each
// call gets a window of its own, so what one test leaves mapped cannot disturb the next.
static void window(struct emu_guest_space32* sp, uint64_t pages)
{
	static uint64_t next = 0x20000000ULL;
	emu_guest32_init(sp, next, next + pages * unit);
	next += 0x1000000ULL;
}

static void test_top_of_space(void)
{
	struct emu_guest_space32 sp;
	window(&sp, 16);
	// The point of the allocator: nothing is reserved at the top, so the page Darwin's i386 commpage uses maps.
	long r = emu_guest32_mmap(&sp, 0xffff0000u, U, PROT_READ, ANON | MAP_FIXED_NOREPLACE, -1, 0);
	check(r == 0xffff0000L, "a fixed mapping at 0xffff0000 succeeds");
	r = emu_guest32_mmap(&sp, 0xffff0000u, U, PROT_READ, ANON | MAP_FIXED_NOREPLACE, -1, 0);
	check(r == -EEXIST, "a no-replace mapping over it fails with EEXIST");
	check(emu_guest32_munmap(&sp, 0xffff0000u, U) == 0, "the top page unmaps");
	r = emu_guest32_mmap(&sp, (uint32_t)(0x100000000ULL - unit), U, PROT_RW, ANON | MAP_FIXED, -1, 0);
	check(r == (long)(0x100000000ULL - unit), "the last page of the 32-bit space maps");
	emu_guest32_munmap(&sp, (uint32_t)(0x100000000ULL - unit), U);
	r = emu_guest32_mmap(&sp, (uint32_t)(0x100000000ULL - unit), 2 * U, PROT_RW, ANON | MAP_FIXED, -1, 0);
	check(r == -ENOMEM, "a fixed mapping that ends beyond 4 GiB is refused");
}

static void test_placement(void)
{
	struct emu_guest_space32 sp;
	window(&sp, 16);
	long a = emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	long b = emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	check(!is_error(a) && !is_error(b), "hint-less mappings succeed");
	check(a >= (long)sp.window_lo && a + (long)unit <= (long)sp.window_hi && (a % 4096) == 0, "the first one lies in the window");
	check(b + (long)unit == a, "the second one is placed below the first, adjacent");
	check(sp.count == 1, "adjacent mappings are one tracked range");

	check(emu_guest32_munmap(&sp, a, U) == 0, "munmap succeeds");
	long c = emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	check(c == a, "the freed gap is reused");

	long hint = emu_guest32_mmap(&sp, (uint32_t)(sp.window_lo + 8 * unit), U, PROT_RW, ANON, -1, 0);
	check(hint == (long)(sp.window_lo + 8 * unit), "a free hint is honoured");
	long taken = emu_guest32_mmap(&sp, (uint32_t)(sp.window_lo + 8 * unit), U, PROT_RW, ANON, -1, 0);
	check(!is_error(taken) && taken != hint, "a hint that is taken is replaced by another address");
	long low = emu_guest32_mmap(&sp, 0x1000, U, PROT_RW, ANON, -1, 0);
	check(!is_error(low) && low >= (long)sp.window_lo, "a hint below 64 KiB is not taken");
	check(emu_guest32_mmap(&sp, 0, 0, PROT_RW, ANON, -1, 0) == -EINVAL, "a zero length is EINVAL");
}

// QUIRK test: a 32-bit process of macOS has its memory below 2 GiB (see find_gap).
static void test_quirk_placement_below_2g(void)
{
	struct emu_guest_space32 sp;
	emu_guest32_init(&sp, 0x80000000ULL - 4 * unit, 0x80000000ULL + 4 * unit);
	long low = emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	check(low == (long)sp.window_lo, "a mapping is placed from the bottom, below 2 GiB");
	long across = emu_guest32_mmap(&sp, 0, 6 * U, PROT_RW, ANON, -1, 0);
	check(across == (long)(sp.window_hi - 6 * unit), "a request that only fits across 2 GiB is placed, not refused");
	emu_guest32_munmap(&sp, (uint32_t)across, 6 * U);
	long rest = emu_guest32_mmap(&sp, 0, 3 * U, PROT_RW, ANON, -1, 0);
	check(rest == low + (long)unit, "all the room below 2 GiB is used");
	long above = emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	check(above == (long)(sp.window_hi - unit), "and then the window above, when the part below is full");
	emu_guest32_munmap(&sp, (uint32_t)rest, 3 * U);
	emu_guest32_munmap(&sp, (uint32_t)low, U);
	emu_guest32_munmap(&sp, (uint32_t)above, U);
}

// How much the default window gives: in pieces of 64 MiB until it is full, and in one large piece after a small one.
static void test_capacity(void)
{
	struct emu_guest_space32 sp;
	emu_guest32_init(&sp, EMU_GUEST32_WINDOW_LO, EMU_GUEST32_WINDOW_HI);
	static long at[64];
	int n = 0;
	const uint32_t piece = 64u << 20;
	while (n < 64 && !is_error(at[n] = emu_guest32_mmap(&sp, 0, piece, PROT_NONE, ANON | MAP_NORESERVE, -1, 0)))
		n++;
	printf("capacity: %d pieces of 64 MiB\n", n);
	check(n >= 40, "more than 2.5 GiB can be mapped");
	for (int i = 0; i < n; i++)
		emu_guest32_munmap(&sp, (uint32_t)at[i], piece);
	long small = emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	long large = emu_guest32_mmap(&sp, 0, 0x90000000u, PROT_NONE, ANON | MAP_NORESERVE, -1, 0);
	printf("capacity: one piece of 2.25 GiB %s\n", is_error(large) ? "refused" : "mapped");
	check(!is_error(small) && !is_error(large), "one mapping of 2.25 GiB fits beside a small one");
	if (!is_error(large))
		emu_guest32_munmap(&sp, (uint32_t)large, 0x90000000u);
	emu_guest32_munmap(&sp, (uint32_t)small, U);
}

static void test_window_exhaustion_and_foreign(void)
{
	struct emu_guest_space32 sp;
	window(&sp, 3);
	// A mapping above the window does not let hint-less ones out of it.
	emu_guest32_mmap(&sp, (uint32_t)(sp.window_hi + 2 * unit), U, PROT_RW, ANON | MAP_FIXED_NOREPLACE, -1, 0);
	long a = emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	long b = emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	long c = emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	check(!is_error(a) && !is_error(b) && !is_error(c), "the window can be filled");
	check(emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0) == -ENOMEM, "a full window gives ENOMEM");
	emu_guest32_munmap(&sp, b, U);
	check(sp.count == 3, "unmapping the middle splits the tracked range");
	check(emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0) == b, "the hole in the middle is filled");
	emu_guest32_munmap(&sp, a, U);
	emu_guest32_munmap(&sp, b, U);
	emu_guest32_munmap(&sp, c, U);
	check(sp.count == 1, "everything unmapped leaves only the mapping above the window tracked");

	// A mapping the allocator does not know of, where it would place the next one, is skipped.
	void* foreign = mmap((void*)(uintptr_t)(sp.window_hi - unit), unit, PROT_RW, ANON | MAP_FIXED_NOREPLACE, -1, 0);
	check(foreign != MAP_FAILED, "a foreign mapping is placed at the top of the window");
	long d = emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	check(d == (long)(sp.window_hi - 2 * unit), "the search steps over a mapping it does not own");
	munmap(foreign, unit);
	emu_guest32_munmap(&sp, d, U);
}

// Mappings the allocator does not own at the top of the window, as a guest that makes its own syscalls
// (compatibility mode) puts there: a place found taken is remembered, so that later searches step over it at once,
// and forgotten when the window has no other room left.
static void test_taken_places(void)
{
	struct emu_guest_space32 sp;
	window(&sp, 8);
	void* foreign = mmap((void*)(uintptr_t)(sp.window_hi - 4 * unit), 4 * unit, PROT_RW, ANON | MAP_FIXED_NOREPLACE, -1, 0);
	check(foreign != MAP_FAILED, "foreign mappings fill the top half of the window");
	long a = emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	check(a == (long)(sp.window_hi - 5 * unit), "the first mapping is placed below them");
	check(sp.taken_count == 1 && sp.taken[0].start == sp.window_hi - 4 * unit && sp.taken[0].end == sp.window_hi,
		"the places found taken are remembered as one range");
	long b = emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	check(b == a - (long)unit && sp.taken_count == 1, "the next search steps over them without trying them again");
	long c = emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	long d = emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	check(d == (long)sp.window_lo && c == d + (long)unit, "the rest of the window fills");

	munmap(foreign, 4 * unit);
	long e = emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	check(e == (long)(sp.window_hi - unit) && sp.taken_count == 0,
		"with no other room, places that were taken are searched again");
	check(emu_guest32_munmap(&sp, (uint32_t)e, U) == 0 && emu_guest32_mmap(&sp, 0, 2 * U, PROT_RW, ANON, -1, 0) ==
		(long)(sp.window_hi - 2 * unit), "and used once free");
	emu_guest32_munmap(&sp, (uint32_t)(sp.window_hi - 2 * unit), 2 * U);
	for (long m = d; m <= a; m += (long)unit)
		emu_guest32_munmap(&sp, (uint32_t)m, U);
}

static void test_mremap(void)
{
	struct emu_guest_space32 sp;
	window(&sp, 16);
	long a = emu_guest32_mmap(&sp, 0, (uint32_t)unit, PROT_RW, ANON, -1, 0);
	long b = emu_guest32_mmap(&sp, 0, (uint32_t)unit, PROT_RW, ANON, -1, 0);
	*(volatile uint8_t*)b = 42;
	// b lies directly below a: it cannot grow upwards in place, so it has to move, and it moves below 4 GiB.
	long moved = emu_guest32_mremap(&sp, (uint32_t)b, (uint32_t)unit, (uint32_t)(2 * unit), 0, 0);
	check(moved == -ENOMEM, "growing without MAYMOVE into a neighbour fails");
	moved = emu_guest32_mremap(&sp, (uint32_t)b, (uint32_t)unit, (uint32_t)(2 * unit), MREMAP_MAYMOVE, 0);
	check(!is_error(moved) && moved < (1L << 32) && moved != b, "MAYMOVE moves the mapping to another low address");
	check(!is_error(moved) && *(volatile uint8_t*)moved == 42, "the contents moved with it");
	check(!is_error(moved) && emu_guest32_mmap(&sp, 0, (uint32_t)unit, PROT_RW, ANON, -1, 0) == b,
		"the old range is free again and found by the search");
	long shrunk = emu_guest32_mremap(&sp, (uint32_t)moved, (uint32_t)(2 * unit), (uint32_t)unit, 0, 0);
	check(shrunk == moved, "shrinking stays in place");
	long grown = emu_guest32_mremap(&sp, (uint32_t)moved, (uint32_t)unit, (uint32_t)(2 * unit), 0, 0);
	check(grown == moved, "the shrunk mapping grows back in place");
	long fixed = emu_guest32_mremap(&sp, (uint32_t)moved, (uint32_t)(2 * unit), (uint32_t)unit,
		MREMAP_MAYMOVE | MREMAP_FIXED, 0xffff0000u);
	check(fixed == 0xffff0000L, "MREMAP_FIXED moves it to a fixed address near the top");
	check(emu_guest32_mremap(&sp, (uint32_t)fixed, (uint32_t)unit, (uint32_t)unit, MREMAP_FIXED, 0) == -EINVAL,
		"MREMAP_FIXED without MAYMOVE is EINVAL");
	emu_guest32_munmap(&sp, 0xffff0000u, (uint32_t)unit);
	emu_guest32_munmap(&sp, (uint32_t)a, (uint32_t)unit);
	emu_guest32_munmap(&sp, (uint32_t)b, (uint32_t)unit);
}

static void test_brk(void)
{
	struct emu_guest_space32 sp;
	window(&sp, 16);
	check(emu_guest32_brk(&sp, 0) == 0, "no break is set before the image is loaded");
	// The image ends one unit below the window top; the break grows upwards from there.
	uint32_t start = (uint32_t)(sp.window_lo + 4 * unit) + 100;
	emu_guest32_set_brk(&sp, start);
	check(emu_guest32_brk(&sp, 0) == start, "brk(0) gives the initial break");
	check(emu_guest32_brk(&sp, start - 1) == start, "a break below the start is refused");
	uint32_t grown = start + (uint32_t)(2 * unit);
	check(emu_guest32_brk(&sp, grown) == grown, "the break grows");
	*(volatile uint8_t*)(uintptr_t)(grown - 1) = 5;
	check(*(volatile uint8_t*)(uintptr_t)(grown - 1) == 5, "the new heap is writable up to the break");
	check(emu_guest32_brk(&sp, start + 10) == start + 10, "the break shrinks");
	// Something of ours above the heap stops it growing: the request fails and the break stays.
	long blocker = emu_guest32_mmap(&sp, (uint32_t)(sp.window_lo + 8 * unit), (uint32_t)unit, PROT_RW,
		ANON | MAP_FIXED_NOREPLACE, -1, 0);
	check(blocker > 0, "a blocker is mapped above the heap");
	check(emu_guest32_brk(&sp, (uint32_t)(sp.window_lo + 9 * unit)) == start + 10, "a break that would run into a mapping fails");
	emu_guest32_brk(&sp, start);
	emu_guest32_munmap(&sp, (uint32_t)blocker, (uint32_t)unit);
}

// The host's mappings as the maps file of a fixture lists them: one the guest must not touch.
static void test_host_mappings(void)
{
	struct emu_guest_space32 sp;
	window(&sp, 16);
	char name[] = "t32maps.XXXXXX"; // in the working directory: /tmp may be small
	int fixture_fd = mkstemp(name);
	unlink(name);
	FILE* fixture = fdopen(fixture_fd, "w+");
	char path[64];
	snprintf(path, sizeof(path), "/proc/self/fd/%d", fileno(fixture));
	const uint64_t host_lo = sp.window_hi + 4 * unit, host_hi = host_lo + 2 * unit;
	fprintf(fixture, "%08llx-%08llx r-xp 00000000 00:00 0 /fake/host.so\n%012llx-%012llx rw-p 00000000 00:00 0 [heap]\n",
		(unsigned long long)host_lo, (unsigned long long)host_hi, 0xaaaa00000000ULL, 0xaaaa00010000ULL);
	fflush(fixture);
	sp.maps_path = path;
	check(emu_guest32_report_host_mappings(&sp) == 1, "the maps file names one host mapping below 4 GiB");
	check(emu_guest32_mmap(&sp, (uint32_t)host_lo, (uint32_t)unit, PROT_RW, ANON | MAP_FIXED, -1, 0) == -ENOMEM, "a MAP_FIXED over it is refused");
	check(emu_guest32_mmap(&sp, (uint32_t)(host_lo - unit), (uint32_t)(2 * unit), PROT_RW, ANON | MAP_FIXED, -1, 0) == -ENOMEM, "so is one that overlaps its start");
	check(emu_guest32_munmap(&sp, (uint32_t)host_lo, (uint32_t)unit) == -EINVAL, "munmap of it is refused");
	check(emu_guest32_check_range(&sp, (uint32_t)host_lo, (uint32_t)unit) == -ENOMEM, "so is mprotect");
	long m = emu_guest32_mmap(&sp, 0, (uint32_t)unit, PROT_RW, ANON, -1, 0);
	check(emu_guest32_mremap(&sp, (uint32_t)host_lo, (uint32_t)unit, (uint32_t)unit, MREMAP_MAYMOVE, 0) == -EINVAL, "mremap of it is refused");
	check(emu_guest32_mremap(&sp, (uint32_t)m, (uint32_t)unit, (uint32_t)unit, MREMAP_MAYMOVE | MREMAP_FIXED, (uint32_t)host_lo) == -EINVAL, "and mremap onto it");
	long again = emu_guest32_mmap(&sp, (uint32_t)m, (uint32_t)unit, PROT_RW, ANON | MAP_FIXED, -1, 0);
	check(again == m && emu_guest32_check_range(&sp, (uint32_t)m, (uint32_t)unit) == 0, "the guest's own mapping can be replaced and changed");
	check(emu_guest32_munmap(&sp, (uint32_t)(host_lo + 8 * unit), (uint32_t)unit) == 0, "a range that holds no host mapping is the guest's to unmap");
	check(emu_guest32_munmap(&sp, (uint32_t)host_hi, (uint32_t)unit) == 0 && emu_guest32_munmap(&sp, (uint32_t)(host_lo - unit), (uint32_t)unit) == 0,
		"and so is one right next to a host mapping");
	check(emu_guest32_check_range(&sp, 0xfffff000u, 0x2000) == -ENOMEM && emu_guest32_check_range(&sp, 0xfffff000u, 0x1000) == 0, "a range that crosses 4 GiB is refused");
	fclose(fixture);
}

// A guest with its own syscalls (compatibility mode) maps memory the allocator never sees: freeing it on the guest's
// behalf works once the space knows that.
static void test_guest_maps_directly(void)
{
#ifdef MAP_32BIT
	struct emu_guest_space32 sp;
	window(&sp, 16);
	void* direct = mmap(NULL, unit, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	if (direct == MAP_FAILED || (uintptr_t)direct >= 0x100000000ULL) {
		printf("SKIP: no mapping below 4 GiB for the direct-mapping check\n");
		return;
	}
	check(emu_guest32_munmap(&sp, (uint32_t)(uintptr_t)direct, (uint32_t)unit) == -EINVAL,
		"memory mapped past the allocator is refused by default");
	emu_guest32_set_guest_maps_directly(&sp, true);
	check(emu_guest32_munmap(&sp, (uint32_t)(uintptr_t)direct, (uint32_t)unit) == 0,
		"with a guest that maps directly, its memory unmaps");
	check(msync(direct, unit, MS_ASYNC) == -1 && errno == ENOMEM, "and is gone");
#endif
}

// Fail closed: when the maps file cannot be read nothing outside the guest's own memory may be touched.
static void test_unreadable_maps(void)
{
	struct emu_guest_space32 sp;
	window(&sp, 16);
	long m = emu_guest32_mmap(&sp, 0, (uint32_t)unit, PROT_RW, ANON, -1, 0);
	sp.maps_path = "/nonexistent/maps";
	check(emu_guest32_report_host_mappings(&sp) == -1, "an unreadable maps file is reported as such");
	// The refusal says why on stderr, once (the first one of this process: the message is not repeated).
	int err[2];
	pipe(err);
	pid_t pid = fork();
	if (pid == 0) {
		dup2(err[1], 2);
		for (int i = 0; i < 3; i++)
			emu_guest32_munmap(&sp, (uint32_t)(sp.window_hi + 8 * unit), (uint32_t)unit);
		_exit(0);
	}
	close(err[1]);
	char text[512] = "";
	for (size_t len = 0, n; len < sizeof(text) - 1 && (n = (size_t)read(err[0], text + len, sizeof(text) - 1 - len)) > 0;)
		len += n;
	close(err[0]);
	waitpid(pid, NULL, 0);
	const char* said = strstr(text, "cannot be read");
	check(said && !strstr(said + 1, "cannot be read"), "the unreadable maps file is logged once");
	check(emu_guest32_mmap(&sp, (uint32_t)(sp.window_hi + 8 * unit), (uint32_t)unit, PROT_RW, ANON | MAP_FIXED, -1, 0) == -ENOMEM, "a MAP_FIXED outside the guest's own memory is refused");
	check(emu_guest32_munmap(&sp, (uint32_t)(sp.window_hi + 8 * unit), (uint32_t)unit) == -EINVAL && emu_guest32_check_range(&sp, (uint32_t)(sp.window_hi + 8 * unit), (uint32_t)unit) == -ENOMEM, "so are munmap and mprotect");
	check(emu_guest32_check_range(&sp, (uint32_t)m, (uint32_t)unit) == 0 && emu_guest32_munmap(&sp, (uint32_t)m, (uint32_t)unit) == 0, "the guest's own memory is still its own");
}

// With the real maps file: a range that is partly the guest's own mapping and partly empty is not a host mapping.
static void test_partly_own_range(void)
{
	struct emu_guest_space32 sp;
	window(&sp, 16);
	long m = emu_guest32_mmap(&sp, 0, (uint32_t)unit, PROT_RW, ANON, -1, 0);
	check(m > 0 && emu_guest32_munmap(&sp, (uint32_t)(m - unit), (uint32_t)(2 * unit)) == 0, "munmap over an own mapping and an empty neighbour succeeds");
}

static int is_mapped(long at)
{
	return msync((void*)((uintptr_t)at & ~(uintptr_t)(unit - 1)), unit, MS_ASYNC) == 0;
}

static int holds(long at, uint32_t len, uint8_t value)
{
	for (uint32_t i = 0; i < len; i++) {
		// a page that is gone is a failed check, not a crash
		if ((i == 0 || (at + i) % unit == 0) && !is_mapped(at + i))
			return 0;
		if (((volatile uint8_t*)at)[i] != value)
			return 0;
	}
	return 1;
}

// The guest maps and unmaps in 4 KiB pages; on a host with larger ones, what it still uses must survive.
static void test_guest_pieces(void)
{
	const uint32_t K = 4096;
	if (unit == K) {
		printf("SKIP: the host's page is the guest's, there are no pieces to keep\n");
		return;
	}
	struct emu_guest_space32 sp;
	window(&sp, 32);
	long a = emu_guest32_mmap(&sp, 0, 4 * U, PROT_RW, ANON, -1, 0);
	memset((void*)a, 0x11, 4 * unit);
	check(emu_guest32_munmap(&sp, a, K) == 0 && is_mapped(a + K) && holds(a + K, 4 * U - K, 0x11),
		"giving back the first 4 KiB keeps the rest and its contents");
	long b = emu_guest32_mmap(&sp, 0, K, PROT_RW, ANON, -1, 0);
	check(!is_error(b) && (b + (long)unit <= a || b >= a + 4 * (long)unit), "the next mapping does not land there");
	check(emu_guest32_munmap(&sp, b, K) == 0 && !is_mapped(b) && sp.count == 1,
		"4 KiB mapped and given back free the host page");
	emu_guest32_munmap(&sp, a + K, 4 * U - K);
	check(sp.count == 0 && sp.released_count == 0, "giving back the rest leaves nothing tracked");

	long p = emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	memset((void*)p, 0x22, unit);
	const uint32_t pieces = U / K;
	int kept = 1;
	// the odd pieces from the top, then the even ones from the top
	for (uint32_t n = 0; n < pieces; n++) {
		const uint32_t i = n < pieces / 2 ? pieces - 1 - 2 * n : 2 * (pieces - 1 - n);
		kept &= is_mapped(p) && holds(p + i * K, K, 0x22);
		kept &= emu_guest32_munmap(&sp, p + i * K, K) == 0;
	}
	check(kept && !is_mapped(p) && sp.count == 0 && sp.released_count == 0,
		"pieces given back in mixed order: the page goes with the last one");
	long again = emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	check(again == p && holds(again, U, 0), "and is handed out again, reading as zero");
	emu_guest32_munmap(&sp, again, U);

	long m = emu_guest32_mmap(&sp, 0, 3 * U, PROT_RW, ANON, -1, 0);
	memset((void*)m, 0x33, 3 * unit);
	check(emu_guest32_munmap(&sp, m + U - K, U + 2 * K) == 0 && is_mapped(m) && !is_mapped(m + U) &&
		is_mapped(m + 2 * U) && holds(m, U - K, 0x33) && holds(m + 2 * U + K, U - K, 0x33),
		"an munmap from inside one host page to inside another frees only the pages between");
	emu_guest32_munmap(&sp, m, U - K);
	emu_guest32_munmap(&sp, m + 2 * U + K, U - K);
	check(sp.count == 0 && sp.released_count == 0, "and the edge pages go with their last pieces");

	long r = emu_guest32_mmap(&sp, 0, 3 * U, PROT_RW, ANON, -1, 0);
	memset((void*)r, 0x44, 3 * unit);
	check(emu_guest32_mremap(&sp, r, 2 * U + K, K, 0, 0) == r && is_mapped(r) && !is_mapped(r + U) &&
		holds(r, K, 0x44) && holds(r + 2 * U + K, U - K, 0x44),
		"an mremap shrink releases only what it names");
	check(emu_guest32_mremap(&sp, r, K, K, 0, 0) == r && emu_guest32_munmap(&sp, r, K) == 0 && !is_mapped(r),
		"and the page goes once its last piece does");
	emu_guest32_munmap(&sp, r + 2 * U + K, U - K);
	check(sp.count == 0 && sp.released_count == 0, "so does the page with the other end");

	check(emu_guest32_munmap(&sp, (uint32_t)(sp.window_lo + K), K) == 0 && sp.released_count == 0,
		"munmap of a piece of a hole succeeds");
	void* host = mmap((void*)(uintptr_t)(sp.window_lo + 4 * unit), unit, PROT_RW, ANON | MAP_FIXED_NOREPLACE, -1, 0);
	long below = emu_guest32_mmap(&sp, (uint32_t)(sp.window_lo + 3 * unit), U, PROT_RW, ANON | MAP_FIXED_NOREPLACE, -1, 0);
	check(host != MAP_FAILED && emu_guest32_munmap(&sp, below + K, U) == -EINVAL && sp.released_count == 0 &&
		is_mapped(below) && is_mapped((long)(uintptr_t)host), "an munmap that reaches a host mapping changes nothing");
	emu_guest32_munmap(&sp, below, U);
	munmap(host, unit);
}

static int nothing_tracked(const struct emu_guest_space32* sp)
{
	return sp->count == 0 && sp->released_count == 0;
}

// The same for mappings that are replaced, grown or moved while their host page holds other pieces.
static void test_guest_pieces_remapped(void)
{
	const uint32_t K = 4096;
	if (unit == K) {
		printf("SKIP: the host's page is the guest's, there are no pieces to remap\n");
		return;
	}
	struct emu_guest_space32 sp;
	window(&sp, 16);
	const int fixed = ANON | MAP_FIXED;
	long p = emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	emu_guest32_munmap(&sp, p, 2 * K);
	check(emu_guest32_mmap(&sp, p, K, PROT_RW, fixed, -1, 0) == p && emu_guest32_munmap(&sp, p, K) == 0 && is_mapped(p),
		"MAP_FIXED into a partly released page keeps the pieces after it in use");
	emu_guest32_mmap(&sp, p, K, PROT_RW, fixed, -1, 0);
	check(emu_guest32_munmap(&sp, p + 2 * K, U - 2 * K) == 0 && is_mapped(p), "and what it maps is in use again");
	check(emu_guest32_munmap(&sp, p, K) == 0 && !is_mapped(p) && nothing_tracked(&sp), "until it is given back");

	p = (long)(sp.window_lo + 4 * unit);
	check(emu_guest32_mmap(&sp, p, K, PROT_RW, fixed, -1, 0) == p && emu_guest32_munmap(&sp, p, K) == 0 &&
		!is_mapped(p) && nothing_tracked(&sp), "a MAP_FIXED on free ground is given back whole by what was asked");

	p = emu_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	check(emu_guest32_mremap(&sp, p, K, 2 * K, 0, 0) == p && emu_guest32_munmap(&sp, p, 2 * K) == 0 && is_mapped(p),
		"an mremap inside a host page keeps the other pieces in use");
	check(emu_guest32_munmap(&sp, p + 2 * K, U - 2 * K) == 0 && !is_mapped(p) && nothing_tracked(&sp), "to the last one");

	p = emu_guest32_mmap(&sp, 0, K, PROT_RW, ANON, -1, 0);
	check(emu_guest32_mremap(&sp, p, K, 2 * K, 0, 0) == p && emu_guest32_munmap(&sp, p, K) == 0 && is_mapped(p),
		"a piece gained by mremap is in use");
	check(emu_guest32_munmap(&sp, p + K, K) == 0 && !is_mapped(p) && nothing_tracked(&sp), "and goes like any other");

	p = (long)(sp.window_lo + 4 * unit);
	emu_guest32_mmap(&sp, p, K, PROT_RW, fixed, -1, 0);
	check(emu_guest32_mremap(&sp, p, K, U + K, 0, 0) == p && emu_guest32_munmap(&sp, p, U + K) == 0 && !is_mapped(p) &&
		!is_mapped(p + U) && nothing_tracked(&sp), "a mapping grown in place is given back whole");

	emu_guest32_mmap(&sp, p, K, PROT_RW, fixed, -1, 0);
	const long blocker = emu_guest32_mmap(&sp, p + U, K, PROT_RW, fixed, -1, 0);
	const long moved = emu_guest32_mremap(&sp, p, K, U + K, MREMAP_MAYMOVE, 0);
	check(!is_error(moved) && moved != p && emu_guest32_munmap(&sp, moved, U + K) == 0 && !is_mapped(moved) &&
		!is_mapped(moved + U), "so is one that grew by moving");
	check(emu_guest32_munmap(&sp, blocker, K) == 0 && nothing_tracked(&sp), "and nothing of either stays tracked");

	p = emu_guest32_mmap(&sp, 0, 2 * U, PROT_RW, ANON, -1, 0);
	check(emu_guest32_mremap(&sp, p + K, 2 * K, K, 0, 0) == -EINVAL && sp.released_count == 0,
		"a shrink at an address inside a host page is EINVAL and releases nothing");
	check(emu_guest32_mremap(&sp, p, 2 * U, 0, 0, 0) == -EINVAL && is_mapped(p), "an mremap to nothing is EINVAL");
	emu_guest32_munmap(&sp, p, 2 * U);
	check(emu_guest32_mremap(&sp, p, 2 * U, K, 0, 0) == -EFAULT && nothing_tracked(&sp), "a shrink of a hole is EFAULT");
}

// Linux ignores a hint it cannot use: below vm.mmap_min_addr the host says EPERM (to a process without CAP_SYS_RAWIO).
static void test_unusable_hint(void)
{
	// a whole unit below the limit, which this host must have
	unsigned long min_addr = 0;
	FILE* f = fopen("/proc/sys/vm/mmap_min_addr", "r");
	if (f) {
		if (fscanf(f, "%lu", &min_addr) != 1)
			min_addr = 0;
		fclose(f);
	}
	const uint64_t hint = (min_addr / unit) * unit - (min_addr % unit == 0 ? unit : 0);
	if (min_addr < unit || hint == 0) {
		printf("SKIP: vm.mmap_min_addr (%lu) leaves no page below it to hint at\n", min_addr);
		return;
	}
	struct emu_guest_space32 sp;
	window(&sp, 16);
	long r = emu_guest32_mmap(&sp, (uint32_t)hint, (uint32_t)unit, PROT_RW, ANON, -1, 0);
	check(r > 0 && (uint64_t)r != hint, "a hint the host refuses is ignored, not an error");
}

// The host-convention wrappers the loader uses, on the process-wide space.
static void test_host_convention(void)
{
	const uintptr_t at = 0x61000000u;
	void* p = emu_guest32_host_mmap((void*)at, U, PROT_RW, ANON | MAP_FIXED_NOREPLACE, -1, 0);
	check(p == (void*)at, "host_mmap maps at the fixed address it was given");
	*(volatile uint8_t*)at = 7;
	errno = 0;
	check(emu_guest32_host_mmap((void*)at, U, PROT_RW, ANON | MAP_FIXED_NOREPLACE, -1, 0) == MAP_FAILED && errno == EEXIST,
		"a no-replace mapping over it is MAP_FAILED with errno EEXIST");
	errno = 0;
	check(emu_guest32_host_mmap((void*)0x100000000ULL, U, PROT_RW, ANON | MAP_FIXED_NOREPLACE, -1, 0) == MAP_FAILED && errno == EINVAL,
		"an address of 4 GiB or more is EINVAL, not truncated");
	// 4 GiB plus a page would be a page long as the allocator's uint32_t length: it must be refused, not mapped short
	errno = 0;
	check(emu_guest32_host_mmap(NULL, (1ULL << 32) | 4096, PROT_RW, ANON, -1, 0) == MAP_FAILED && errno == EINVAL,
		"a length of 4 GiB or more is EINVAL, not truncated to its low 32 bits");
	errno = 0;
	check(emu_guest32_host_munmap((void*)at, (1ULL << 32) | 4096) == -1 && errno == EINVAL, "and so is the length of an munmap");
	void* hint = emu_guest32_host_mmap((void*)0, U, PROT_RW, ANON, -1, 0);
	check(hint != MAP_FAILED && (uintptr_t)hint < EMU_GUEST32_TOP && (uintptr_t)hint >= EMU_GUEST32_WINDOW_LO, "a mapping without an address lands in the window");
	check(hint != MAP_FAILED && emu_guest32_host_munmap(hint, U) == 0, "host_munmap releases it");
	check(emu_guest32_host_munmap((void*)at, U) == 0, "host_munmap releases the fixed one");
	errno = 0;
	check(emu_guest32_host_munmap((void*)0x100000000ULL, U) == -1 && errno == EINVAL, "munmap of an address of 4 GiB or more is EINVAL");
	void* high = mmap(NULL, 4096, PROT_RW, ANON, -1, 0);
	errno = 0;
	check(high != MAP_FAILED && (uintptr_t)high >= EMU_GUEST32_TOP && emu_guest32_host_munmap(high, 4096) == -1 && errno == EINVAL,
		"a host mapping above 4 GiB (where an aarch64 host puts them) is never the guest's to unmap");
	if (high != MAP_FAILED)
		munmap(high, 4096);
}

// System V shared memory: attached in the window, given back by shmdt, and only as far as the segment still reaches.
static void test_shared_memory(void)
{
	struct emu_guest_space32 sp;
	uint32_t size = 0;
	window(&sp, 16);
	const int id = shmget(IPC_PRIVATE, 2 * unit, IPC_CREAT | 0600);
	check(id >= 0, "a segment is created");
	if (id < 0)
		return;
	long a = emu_guest32_shmat(&sp, id, 0, 0, &size);
	check(a == (long)(sp.window_hi - 2 * unit) && size == 2 * U, "a segment is attached where a mapping would go");
	long b = emu_guest32_shmat(&sp, id, (uint32_t)sp.window_lo + 5, SHM_RND, &size);
	check(b == (long)sp.window_lo, "SHM_RND rounds the address down");
	check(emu_guest32_shmat(&sp, id, (uint32_t)sp.window_lo + 5, 0, &size) == -EINVAL, "without it the address is EINVAL");
	check(emu_guest32_shmat(&sp, id, (uint32_t)a, 0, &size) == -EINVAL, "an address in use is EINVAL");
	check(emu_guest32_shmat(&sp, id, (uint32_t)a, SHM_REMAP, &size) == -EINVAL, "SHM_REMAP is not supported");
	check(sp.attached_count == 2, "both are known");
	if (is_error(a) || is_error(b)) {
		shmctl(id, IPC_RMID, NULL);
		return;
	}
	*(volatile int*)a = 5;
	check(*(volatile int*)b == 5, "they show the same memory");
	check(emu_guest32_shmdt(&sp, (uint32_t)b, &size) == 0 && size == 2 * U, "shmdt gives the segment back");
	check(emu_guest32_shmdt(&sp, (uint32_t)b, &size) == -EINVAL, "only once");
	check(emu_guest32_mmap(&sp, (uint32_t)b, U, PROT_RW, ANON | MAP_FIXED_NOREPLACE, -1, 0) == b, "its place is free");
	check(emu_guest32_shmdt(&sp, (uint32_t)b, &size) == -EINVAL, "a mapping is not a segment");

	const uint32_t second = (uint32_t)a + U;
	emu_guest32_mmap(&sp, second, U, PROT_RW, ANON | MAP_FIXED, -1, 0);
	*(volatile int*)(uintptr_t)second = 7;
	check(emu_guest32_shmdt(&sp, (uint32_t)a, &size) == 0 && size == U && *(volatile int*)(uintptr_t)second == 7 &&
		emu_guest32_munmap(&sp, second, U) == 0, "shmdt leaves what was mapped over the end of the segment");
	a = emu_guest32_shmat(&sp, id, 0, 0, &size);
	check(!is_error(a) && emu_guest32_munmap(&sp, (uint32_t)a, 2 * U) == 0 && sp.attached_count == 0,
		"munmap of a whole segment forgets it");
	shmctl(id, IPC_RMID, NULL);
	check(emu_guest32_shmat(&sp, id, 0, 0, &size) == -EINVAL, "a removed segment is EINVAL");
	free(sp.attached);
}

int main(void)
{
	long page = sysconf(_SC_PAGESIZE);
	unit = page > 4096 ? (uint64_t)page : 4096;
	test_top_of_space();
	test_placement();
	test_quirk_placement_below_2g();
	test_capacity();
	test_window_exhaustion_and_foreign();
	test_taken_places();
	test_mremap();
	test_brk();
	test_host_mappings();
	test_guest_maps_directly();
	test_unreadable_maps();
	test_partly_own_range();
	test_guest_pieces();
	test_guest_pieces_remapped();
	test_unusable_hint();
	test_host_convention();
	test_shared_memory();
	if (failures) {
		printf("%d check(s) failed\n", failures);
		return 1;
	}
	printf("all checks passed\n");
	return 0;
}
