// Copyright (C) 2026 Lubos Dolezel
//
// mincore() with an address that is not page aligned. Observed on macOS
// 26.7.3 (x86_64 and arm64): the call succeeds and reports one entry per page
// from the page that holds the address to the page that holds the last byte
// of the range; a zero length succeeds and writes nothing. Linux fails an
// unaligned address with EINVAL. This covers a QUIRK in libsystem_kernel's
// mincore (darling-xnu, mman.c).
//
// The same program runs on macOS. Prints PASS and exits 0 on success.
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>

static int failures;

// Calls mincore() and checks the result and how many vec entries were written.
static void check(const char* what, void* addr, size_t len, int entries)
{
	unsigned char vec[4];
	int r, i;

	memset(vec, 0xEE, sizeof(vec));
	errno = 0;
	r = mincore(addr, len, (char*) vec);
	if (r != 0)
	{
		printf("FAIL %s: mincore returned %d, errno %d\n", what, r, errno);
		failures++;
		return;
	}
	for (i = 0; i < (int) sizeof(vec); i++)
	{
		int written = vec[i] != 0xEE;
		if (written != (i < entries))
		{
			printf("FAIL %s: vec[%d] = 0x%02x, expected %d entries\n", what, i, vec[i], entries);
			failures++;
			return;
		}
	}
	// the pages were written to, so they are resident
	for (i = 0; i < entries; i++)
	{
		if (!(vec[i] & MINCORE_INCORE))
		{
			printf("FAIL %s: vec[%d] = 0x%02x is not resident\n", what, i, vec[i]);
			failures++;
			return;
		}
	}
	printf("ok   %s\n", what);
}

int main(void)
{
	long ps = getpagesize();
	volatile uint64_t on_stack = 1;
	char* m = mmap(NULL, 2 * ps, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);

	if (m == MAP_FAILED)
	{
		perror("mmap");
		return 1;
	}
	m[0] = 1;
	m[ps] = 1;

	check("aligned, 8 bytes", m, 8, 1);
	check("unaligned, 8 bytes", m + 0x10, 8, 1);
	check("unaligned word on the stack", (void*) &on_stack, sizeof(on_stack), 1);
	check("unaligned, crossing a page", m + ps - 4, 8, 2);
	check("unaligned, to the end of the next page", m + 1, 2 * ps - 1, 2);
	check("unaligned, zero length", m + 0x10, 0, 0);
	check("aligned, zero length", m, 0, 0);

	munmap(m, 2 * ps);
	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
