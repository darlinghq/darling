#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include "fex/fex_guest_alloc32.h"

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
static void window(struct fex_guest_space32* sp, uint64_t pages)
{
	static uint64_t next = 0x20000000ULL;
	fex_guest32_init(sp, next, next + pages * unit);
	next += 0x1000000ULL;
}

static void test_top_of_space(void)
{
	struct fex_guest_space32 sp;
	window(&sp, 16);
	// The point of the allocator: nothing is reserved at the top, so the page Darwin's i386 commpage uses maps.
	long r = fex_guest32_mmap(&sp, 0xffff0000u, U, PROT_READ, ANON | MAP_FIXED_NOREPLACE, -1, 0);
	check(r == 0xffff0000L, "a fixed mapping at 0xffff0000 succeeds");
	r = fex_guest32_mmap(&sp, 0xffff0000u, U, PROT_READ, ANON | MAP_FIXED_NOREPLACE, -1, 0);
	check(r == -EEXIST, "a no-replace mapping over it fails with EEXIST");
	check(fex_guest32_munmap(&sp, 0xffff0000u, U) == 0, "the top page unmaps");
	r = fex_guest32_mmap(&sp, (uint32_t)(0x100000000ULL - unit), U, PROT_RW, ANON | MAP_FIXED, -1, 0);
	check(r == (long)(0x100000000ULL - unit), "the last page of the 32-bit space maps");
	fex_guest32_munmap(&sp, (uint32_t)(0x100000000ULL - unit), U);
	r = fex_guest32_mmap(&sp, (uint32_t)(0x100000000ULL - unit), 2 * U, PROT_RW, ANON | MAP_FIXED, -1, 0);
	check(r == -ENOMEM, "a fixed mapping that ends beyond 4 GiB is refused");
}

static void test_placement(void)
{
	struct fex_guest_space32 sp;
	window(&sp, 16);
	long a = fex_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	long b = fex_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	check(!is_error(a) && !is_error(b), "hint-less mappings succeed");
	check(a >= (long)sp.window_lo && a + (long)unit <= (long)sp.window_hi && (a % 4096) == 0, "the first one lies in the window");
	check(b + (long)unit == a, "the second one is placed below the first, adjacent");
	check(sp.count == 1, "adjacent mappings are one tracked range");

	check(fex_guest32_munmap(&sp, a, U) == 0, "munmap succeeds");
	long c = fex_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	check(c == a, "the freed gap is reused");

	long hint = fex_guest32_mmap(&sp, (uint32_t)(sp.window_lo + 8 * unit), U, PROT_RW, ANON, -1, 0);
	check(hint == (long)(sp.window_lo + 8 * unit), "a free hint is honoured");
	long taken = fex_guest32_mmap(&sp, (uint32_t)(sp.window_lo + 8 * unit), U, PROT_RW, ANON, -1, 0);
	check(!is_error(taken) && taken != hint, "a hint that is taken is replaced by another address");
	check(fex_guest32_mmap(&sp, 0, 0, PROT_RW, ANON, -1, 0) == -EINVAL, "a zero length is EINVAL");
}

static void test_window_exhaustion_and_foreign(void)
{
	struct fex_guest_space32 sp;
	window(&sp, 3);
	// A mapping above the window does not let hint-less ones out of it.
	fex_guest32_mmap(&sp, (uint32_t)(sp.window_hi + 2 * unit), U, PROT_RW, ANON | MAP_FIXED_NOREPLACE, -1, 0);
	long a = fex_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	long b = fex_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	long c = fex_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	check(!is_error(a) && !is_error(b) && !is_error(c), "the window can be filled");
	check(fex_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0) == -ENOMEM, "a full window gives ENOMEM");
	fex_guest32_munmap(&sp, b, U);
	check(sp.count == 3, "unmapping the middle splits the tracked range");
	check(fex_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0) == b, "the hole in the middle is filled");
	fex_guest32_munmap(&sp, a, U);
	fex_guest32_munmap(&sp, b, U);
	fex_guest32_munmap(&sp, c, U);
	check(sp.count == 1, "everything unmapped leaves only the mapping above the window tracked");

	// A mapping the allocator does not know of, where it would place the next one, is skipped.
	void* foreign = mmap((void*)(uintptr_t)(sp.window_hi - unit), unit, PROT_RW, ANON | MAP_FIXED_NOREPLACE, -1, 0);
	check(foreign != MAP_FAILED, "a foreign mapping is placed at the top of the window");
	long d = fex_guest32_mmap(&sp, 0, U, PROT_RW, ANON, -1, 0);
	check(d == (long)(sp.window_hi - 2 * unit), "the search steps over a mapping it does not own");
	munmap(foreign, unit);
	fex_guest32_munmap(&sp, d, U);
}

int main(void)
{
	long page = sysconf(_SC_PAGESIZE);
	unit = page > 4096 ? (uint64_t)page : 4096;
	test_top_of_space();
	test_placement();
	test_window_exhaustion_and_foreign();
	if (failures) {
		printf("%d check(s) failed\n", failures);
		return 1;
	}
	printf("all checks passed\n");
	return 0;
}
