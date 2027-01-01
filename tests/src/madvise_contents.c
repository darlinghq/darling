/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// What madvise(2) may do to the contents of memory: nothing, except for memory given up with MADV_FREE or
// MADV_FREE_REUSABLE. That may read as zero until it is written to, and only within the range. MADV_DONTNEED in
// particular keeps the contents on macOS, unlike on Linux. Also passes on macOS.

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define PAGES 8

static int failures;
static size_t page;

#define CHECK(condition) do { \
	if (!(condition)) { \
		printf("line %d: %s (errno %d)\n", __LINE__, #condition, errno); \
		failures++; \
	} \
} while (0)

static int filled(const char* memory, size_t size, char value)
{
	for (size_t i = 0; i < size; i++)
		if (memory[i] != value)
			return 0;
	return 1;
}

// each page all old or all zero
static int kept_or_zero(const char* memory, size_t size, char value)
{
	for (size_t i = 0; i < size; i += page)
		if (!filled(memory + i, page, value) && !filled(memory + i, page, 0))
			return 0;
	return 1;
}

static void hints_that_keep(const char* what, char* memory)
{
	static const int advices[] = { MADV_NORMAL, MADV_RANDOM, MADV_SEQUENTIAL, MADV_WILLNEED, MADV_DONTNEED };
	const int before = failures;

	memset(memory, 7, PAGES * page);
	for (size_t i = 0; i < sizeof(advices) / sizeof(advices[0]); i++) {
		CHECK(madvise(memory, PAGES * page, advices[i]) == 0);
		CHECK(filled(memory, PAGES * page, 7));
		CHECK(madvise(memory + page, 100, advices[i]) == 0);
		CHECK(filled(memory, PAGES * page, 7));
	}
	if (failures != before)
		printf("  with %s\n", what);
}

static void given_up(void)
{
	static const int advices[] = { MADV_FREE, MADV_FREE_REUSABLE };

	for (size_t i = 0; i < 2; i++) {
		char* memory = mmap(NULL, PAGES * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
		CHECK(memory != MAP_FAILED);
		memset(memory, 5, PAGES * page);
		CHECK(madvise(memory + 2 * page, 4 * page, advices[i]) == 0);
		CHECK(filled(memory, 2 * page, 5) && filled(memory + 6 * page, 2 * page, 5));
		CHECK(kept_or_zero(memory + 2 * page, 4 * page, 5));
		if (advices[i] == MADV_FREE_REUSABLE)
			CHECK(madvise(memory + 2 * page, 4 * page, MADV_FREE_REUSE) == 0);

		// from here on it is ordinary memory again
		memset(memory + 2 * page, 6, 4 * page);
		CHECK(madvise(memory, PAGES * page, MADV_DONTNEED) == 0);
		CHECK(filled(memory, 2 * page, 5) && filled(memory + 2 * page, 4 * page, 6) && filled(memory + 6 * page, 2 * page, 5));
		CHECK(munmap(memory, PAGES * page) == 0);
	}
}

static void code(void)
{
#if defined(__arm64__)
	static const unsigned int instructions[] = { 0x52800540, 0xd65f03c0 }; // mov w0, #42; ret
#else
	static const unsigned char instructions[] = { 0xb8, 42, 0, 0, 0, 0xc3 }; // mov eax, 42; ret
#endif
	char* memory = mmap(NULL, page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	CHECK(memory != MAP_FAILED);
	memcpy(memory, instructions, sizeof(instructions));
	__builtin___clear_cache(memory, memory + sizeof(instructions));
	if (mprotect(memory, page, PROT_READ | PROT_EXEC) != 0) {
		puts("memory for code: not allowed, skipped");
		return;
	}
	int (*function)(void) = (int (*)(void))memory;
	for (int i = 0; i < 100; i++) // enough for a translated program to translate it
		CHECK(function() == 42);
	CHECK(madvise(memory, page, MADV_DONTNEED) == 0);
	CHECK(function() == 42);
	munmap(memory, page);
}

int main(void)
{
	char path[] = "/tmp/madvise_contents.XXXXXX";
	const int file = mkstemp(path);
	page = (size_t)getpagesize();
	const size_t size = PAGES * page;

	CHECK(file >= 0 && ftruncate(file, (off_t)size) == 0);
	unlink(path);

	char* memory = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	hints_that_keep("private memory", memory);
	munmap(memory, size);
	memory = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
	hints_that_keep("shared memory", memory);
	munmap(memory, size);
	// written pages of a private file mapping: the file has other contents
	memory = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE, file, 0);
	hints_that_keep("a private file mapping", memory);
	munmap(memory, size);
	memory = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, file, 0);
	hints_that_keep("a shared file mapping", memory);
	char byte = 0;
	CHECK(pread(file, &byte, 1, (off_t)(size - 1)) == 1 && byte == 7);
	munmap(memory, size);

	given_up();
	code();

	puts(failures ? "FAIL" : "PASS");
	return failures != 0;
}
